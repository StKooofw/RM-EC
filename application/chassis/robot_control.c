#include "robot_control.h"
#include "rmec_dbus.h"
#include "rmec_motor_dji.h"
#include <math.h>

enum { REMOTE = 0, REFEREE_STATUS = 9, REFEREE_POWER = 10, MOTOR_TIMEOUT = 50 };

bool rmec_robot_init(rmec_robot_control_t *robot, const rmec_robot_config_t *config)
{
    *robot = (rmec_robot_control_t){0};
    robot->config = config;
    robot->topic = (rmec_topic_t){.storage = &robot->storage, .size = sizeof robot->storage};
    if (!(isfinite(config->radius) && config->radius > 0.0f &&
          isfinite(config->reduction) && config->reduction > 0.0f &&
          isfinite(config->half_length) && config->half_length > 0.0f &&
          isfinite(config->half_width) && config->half_width > 0.0f &&
          isfinite(config->forward_scale) && isfinite(config->left_scale) && isfinite(config->yaw_scale))) {
        return false;
    }
    rmec_dji_group_device_t devices[4];
    for (unsigned int i = 0; i < 4; ++i) {
        const rmec_wheel_config_t *wheel = &config->wheels[i];
        if (wheel->direction != 1 && wheel->direction != -1) {
            return false;
        }
        devices[i] = (rmec_dji_group_device_t){
            .logical_key = (uint8_t)(i + 1U),
            .motor_id = wheel->id,
            .model = wheel->model,
        };
    }
    if (rmec_dji_group_set_init(&robot->motors.group_set, devices, 4U) != RMEC_OK) {
        return false;
    }
    const int16_t zero_requests[4] = {0};
    for (unsigned int group = 0; group < RMEC_DJI_GROUP_COUNT; ++group) {
        if (rmec_dji_group_set_encode(&robot->motors.group_set, (uint8_t)group, zero_requests, 4U,
                                      false, &robot->safe_motor_frames[group]) != RMEC_OK) {
            return false;
        }
    }
    for (unsigned int i = 0; i < 4; ++i) {
        const rmec_wheel_config_t *wheel = &config->wheels[i];
        const rmec_motor_capabilities_t capabilities = rmec_motor_dji_capabilities(false, wheel->model);
        if (rmec_motor_init(&robot->wheel_motor[i], capabilities, wheel->gains, MOTOR_TIMEOUT, 2U) != RMEC_OK) {
            return false;
        }
    }
    return true;
}

void rmec_robot_poll_inputs(rmec_robot_control_t *robot, uint32_t now, bool gap)
{
    rmec_daemon_poll(&robot->remote, now, RMEC_REMOTE_TIMEOUT_MS, gap, REMOTE, &robot->log);
    rmec_daemon_poll(&robot->referee_status, now, RMEC_ROBOT_REFEREE_TIMEOUT_MS, gap, REFEREE_STATUS, &robot->log);
    rmec_daemon_poll(&robot->referee_power, now, RMEC_ROBOT_REFEREE_TIMEOUT_MS, gap, REFEREE_POWER, &robot->log);
    robot->inhibit = robot->remote.state != RMEC_LINK_ONLINE || robot->referee_status.state != RMEC_LINK_ONLINE ||
                     robot->referee_power.state != RMEC_LINK_ONLINE;
}

void rmec_robot_motor_observe(rmec_robot_control_t *robot, unsigned int wheel,
                              rmec_dji_feedback_t feedback, uint32_t stamp)
{
    const uint8_t id = robot->config->wheels[wheel].id;
    robot->motors.feedback[wheel] = feedback;
    rmec_daemon_t *view = &robot->motors.watchdogs[wheel];
    if (view->state != RMEC_LINK_ONLINE) {
        rmec_log_append(&robot->log, (rmec_event_t){stamp, id, RMEC_LINK_ONLINE});
    }
    *view = (rmec_daemon_t){stamp, RMEC_LINK_ONLINE};
}

void rmec_robot_motor_offline(rmec_robot_control_t *robot, unsigned int wheel, uint32_t now)
{
    const uint8_t id = robot->config->wheels[wheel].id;
    rmec_motor_check_feedback(&robot->wheel_motor[wheel], now, true);
    rmec_daemon_t *view = &robot->motors.watchdogs[wheel];
    if (view->state == RMEC_LINK_ONLINE) {
        view->state = RMEC_LINK_OFFLINE;
        rmec_log_append(&robot->log, (rmec_event_t){now, id, RMEC_LINK_OFFLINE});
    }
    robot->motors.requests[wheel] = 0;
}

static bool poll_direct_feedback(rmec_robot_control_t *robot, uint32_t now, bool gap)
{
    bool ready = true;
    for (unsigned int i = 0; i < 4U; ++i) {
        rmec_motor_check_feedback(&robot->wheel_motor[i], now, gap);
        if (!robot->wheel_motor[i].online) {
            rmec_robot_motor_offline(robot, i, now);
            ready = false;
        }
    }
    return ready;
}

void rmec_robot_poll(rmec_robot_control_t *robot, uint32_t now, bool gap)
{
    rmec_robot_poll_inputs(robot, now, gap);
    robot->inhibit |= !poll_direct_feedback(robot, now, gap);
}

bool rmec_robot_motor_receive(rmec_robot_control_t *robot, const rmec_can_frame_t *frame, uint32_t now)
{
    uint8_t logical_key;
    rmec_dji_feedback_t feedback;
    if (!rmec_dji_group_set_decode(&robot->motors.group_set, frame, &logical_key, &feedback) ||
        logical_key > 4U) {
        return false;
    }
    const unsigned int wheel = logical_key - 1U;
    if (rmec_motor_feedback(&robot->wheel_motor[wheel], feedback.angle, feedback.rpm, now) !=
        RMEC_OK) {
        return false;
    }
    rmec_robot_motor_observe(robot, wheel, feedback, now);
    return true;
}

rmec_status_t rmec_robot_read_can(rmec_robot_control_t *robot, const rmec_can_port_t *can,
                                  rmec_can_rx_t *rx, uint32_t now)
{
    rmec_can_rx_batch_t batch;
    const rmec_status_t status = rmec_can_rx_collect(rx, can, now, MOTOR_TIMEOUT, &batch);
    if (status == RMEC_ERROR_NOT_INITIALIZED) {
        (void)poll_direct_feedback(robot, now, true);
        robot->inhibit = true;
    } else if (status != RMEC_OK) {
        rmec_robot_poll(robot, now, true);
    } else {
        for (unsigned int i = 0; i < batch.count; ++i) {
            (void)rmec_robot_motor_receive(robot, &batch.frames[i], batch.stamp);
        }
    }
    return status;
}

bool rmec_robot_remote(rmec_robot_control_t *robot, const uint8_t packet[18], uint32_t stamp)
{
    rmec_dbus_t input;
    if (!rmec_dbus_decode(packet, 18, &input)) { return false; }
    const rmec_robot_command_t cmd = {
        .forward_m_s = input.channel[1] * (robot->config->forward_scale / 660.0f), .left_m_s = -input.channel[0] * (robot->config->left_scale / 660.0f),
        .yaw_rad_s = -input.channel[2] * (robot->config->yaw_scale / 660.0f), .received_ms = stamp, .enabled = input.switch_right == 1,
    };
    rmec_topic_publish(&robot->topic, &cmd, stamp);
    rmec_daemon_feed(&robot->remote, stamp, REMOTE, &robot->log);
    return true;
}

void rmec_robot_publish_referee(rmec_robot_control_t *robot, const rmec_referee_t *sample,
                                unsigned int accepted, uint32_t now)
{
    if ((accepted & RMEC_REFEREE_STATE) && now - sample->state_ms < RMEC_ROBOT_REFEREE_TIMEOUT_MS) {
        robot->referee.enabled = sample->enabled;
        robot->referee.limit_w = sample->limit_w;
        rmec_daemon_feed(&robot->referee_status, sample->state_ms, REFEREE_STATUS, &robot->log);
        robot->inhibit |= !sample->enabled || sample->limit_w == 0U;
    }
    if ((accepted & RMEC_REFEREE_POWER) && now - sample->power_ms < RMEC_ROBOT_REFEREE_TIMEOUT_MS) {
        robot->referee.power_w = sample->power_w;
        robot->referee.buffer_j = sample->buffer_j;
        rmec_daemon_feed(&robot->referee_power, sample->power_ms, REFEREE_POWER, &robot->log);
        robot->inhibit |= sample->buffer_j == 0U;
    }
}

void rmec_robot_invalidate_remote(rmec_robot_control_t *robot, uint32_t now)
{
    rmec_daemon_poll(&robot->remote, now, RMEC_REMOTE_TIMEOUT_MS, true, REMOTE, &robot->log);
    robot->inhibit = true;
}

void rmec_robot_invalidate_referee(rmec_robot_control_t *robot, uint32_t now)
{
    rmec_daemon_poll(&robot->referee_status, now, RMEC_ROBOT_REFEREE_TIMEOUT_MS, true, REFEREE_STATUS, &robot->log);
    rmec_daemon_poll(&robot->referee_power, now, RMEC_ROBOT_REFEREE_TIMEOUT_MS, true, REFEREE_POWER, &robot->log);
    robot->inhibit = true;
}

bool rmec_robot_motor_frames(const rmec_robot_control_t *robot, bool enabled,
                             rmec_can_frame_t frames[2])
{
    if (robot == NULL || frames == NULL) {
        return false;
    }
    if (!enabled) {
        for (unsigned int group = 0; group < RMEC_DJI_GROUP_COUNT; ++group) {
            frames[group] = robot->safe_motor_frames[group];
        }
        return true;
    }
    for (unsigned int group = 0; group < RMEC_DJI_GROUP_COUNT; ++group) {
        if (rmec_dji_group_set_encode(&robot->motors.group_set, (uint8_t)group,
                                      robot->motors.requests, 4U, true,
                                      &frames[group]) != RMEC_OK) {
            for (unsigned int safe_group = 0; safe_group < RMEC_DJI_GROUP_COUNT; ++safe_group) {
                frames[safe_group] = robot->safe_motor_frames[safe_group];
            }
            return false;
        }
    }
    return true;
}

bool rmec_robot_control_step(rmec_robot_control_t *robot, uint32_t now, uint32_t elapsed,
                     bool armed, rmec_can_frame_t frames[2])
{
    const rmec_topic_result_t result = rmec_topic_read(&robot->topic, &robot->cursor, &robot->command,
                                                       now, RMEC_REMOTE_TIMEOUT_MS);
    const bool command_valid = robot->remote.state == RMEC_LINK_ONLINE &&
        (result == RMEC_TOPIC_NEW || result == RMEC_TOPIC_SAME) && robot->command.enabled;
    robot->scale = 0;
    if (robot->referee_status.state == RMEC_LINK_ONLINE && robot->referee_power.state == RMEC_LINK_ONLINE &&
        now - robot->referee_status.last_ms < RMEC_ROBOT_REFEREE_TIMEOUT_MS &&
        now - robot->referee_power.last_ms < RMEC_ROBOT_REFEREE_TIMEOUT_MS &&
        robot->referee.enabled && robot->referee.limit_w != 0U) {
        const float budget = 0.9f * robot->referee.limit_w;
        robot->scale = robot->referee.power_w > budget ? budget / robot->referee.power_w : 1.0f;
        if (robot->referee.buffer_j < 20U) { robot->scale *= robot->referee.buffer_j / 20.0f; }
    }
    armed = armed && !robot->inhibit && command_valid && robot->scale > 0 && elapsed > 0 && elapsed < MOTOR_TIMEOUT;
    for (unsigned int i = 0; i < 4; ++i) {
        rmec_motor_t *motor = &robot->wheel_motor[i];
        armed &= motor->online;
    }
    for (unsigned int i = 0; i < 4; ++i) { robot->target_rpm[i] = 0; }
    if (command_valid &&
        !rmec_chassis_mix_geometry_checked(&robot->command, robot->config->radius, robot->config->half_length,
                                          robot->config->half_width, robot->config->reduction, robot->target_rpm)) {
        robot->inhibit = true;
        armed = false;
    }
    bool command_failed = false;
    for (unsigned int i = 0; i < 4; ++i) {
        const rmec_wheel_config_t *wheel = &robot->config->wheels[i];
        robot->target_rpm[i] *= wheel->direction;
        const bool enabled = armed && robot->target_rpm[i] != 0;
        rmec_motor_t *motor = &robot->wheel_motor[i];
        int16_t command = 0;
        const rmec_status_t enable_status = rmec_motor_enable(motor, enabled);
        if (enabled) {
            command_failed |= enable_status != RMEC_OK ||
                rmec_motor_command(motor, RMEC_MOTOR_SPEED, robot->target_rpm[i], elapsed * 0.001f,
                                   2000.0f * robot->scale, &command) != RMEC_OK;
        }
        robot->motors.requests[i] = command;
    }
    if (command_failed) {
        armed = false;
        for (unsigned int i = 0; i < 4; ++i) {
            (void)rmec_motor_enable(&robot->wheel_motor[i], false);
            robot->motors.requests[i] = 0;
        }
    }
    if (!rmec_robot_motor_frames(robot, armed, frames)) {
        robot->inhibit = true;
        return false;
    }
    return armed;
}

bool rmec_robot_step(rmec_robot_control_t *robot, uint32_t now, uint32_t elapsed,
                     bool armed, rmec_can_frame_t frames[2])
{
    const bool feedback_ready = poll_direct_feedback(robot, now, false);
    return rmec_robot_control_step(robot, now, elapsed, armed && feedback_ready, frames);
}
