#include "robot_control.h"
#include "rmec_dbus.h"
#include "rmec_motor_dji.h"

enum { REMOTE = 0, REFEREE_STATUS = 9, REFEREE_POWER = 10, MOTOR_TIMEOUT = 50 };

bool rmec_robot_init(rmec_robot_control_t *robot, const rmec_robot_config_t *config)
{
    *robot = (rmec_robot_control_t){0};
    robot->config = config;
    robot->topic = (rmec_topic_t){.storage = &robot->storage, .size = sizeof robot->storage};
    if (!(config->radius > 0 && config->reduction > 0 && config->half_length > 0 && config->half_width > 0)) {
        return false;
    }
    for (unsigned int i = 0; i < 4; ++i) {
        const rmec_wheel_config_t *wheel = &config->wheels[i];
        if (wheel->id < 1 || wheel->id > 8 || (wheel->direction != 1 && wheel->direction != -1)) {
            return false;
        }
        const unsigned int mask = 1U << (wheel->id - 1U);
        if ((robot->motors.configured & mask) != 0U) { return false; }
        robot->motors.configured |= (uint8_t)mask;
        robot->motors.models[wheel->id - 1U] = wheel->model;
        const rmec_motor_capabilities_t capabilities = rmec_motor_dji_capabilities(false, wheel->model);
        if (rmec_motor_init(&robot->wheel_motor[i], capabilities, wheel->gains, MOTOR_TIMEOUT, 2U) != RMEC_OK) {
            return false;
        }
    }
    return true;
}

void rmec_robot_poll(rmec_robot_control_t *robot, uint32_t now, bool gap)
{
    rmec_daemon_poll(&robot->remote, now, RMEC_REMOTE_TIMEOUT_MS, gap, REMOTE, &robot->log);
    rmec_daemon_poll(&robot->referee_status, now, RMEC_ROBOT_REFEREE_TIMEOUT_MS, gap, REFEREE_STATUS, &robot->log);
    rmec_daemon_poll(&robot->referee_power, now, RMEC_ROBOT_REFEREE_TIMEOUT_MS, gap, REFEREE_POWER, &robot->log);
    rmec_motor_poll(&robot->motors, now, MOTOR_TIMEOUT, gap, &robot->log);
    robot->inhibit = robot->remote.state != RMEC_LINK_ONLINE || robot->referee_status.state != RMEC_LINK_ONLINE ||
                     robot->referee_power.state != RMEC_LINK_ONLINE;
    for (unsigned int i = 0; i < 4; ++i) {
        rmec_motor_check_feedback(&robot->wheel_motor[i], now, gap);
        robot->inhibit |= !robot->wheel_motor[i].online;
    }
}

bool rmec_robot_motor_receive(rmec_robot_control_t *robot, const rmec_can_frame_t *frame, uint32_t now)
{
    if (!rmec_motor_receive(&robot->motors, frame, now, &robot->log)) { return false; }
    const unsigned int id = frame->id - 0x200U;
    for (unsigned int i = 0; i < 4; ++i) {
        if (robot->config->wheels[i].id == id) {
            const rmec_dji_feedback_t *sample = &robot->motors.feedback[id - 1U];
            return rmec_motor_feedback(&robot->wheel_motor[i], sample->angle, sample->rpm, now) == RMEC_OK;
        }
    }
    return false;
}

rmec_status_t rmec_robot_read_can(rmec_robot_control_t *robot, const rmec_can_port_t *can,
                                  rmec_can_rx_t *rx, uint32_t now)
{
    rmec_can_rx_batch_t batch;
    const rmec_status_t status = rmec_can_rx_collect(rx, can, now, MOTOR_TIMEOUT, &batch);
    if (status == RMEC_ERROR_NOT_INITIALIZED) {
        rmec_motor_poll(&robot->motors, now, MOTOR_TIMEOUT, true, &robot->log);
        for (unsigned int i = 0; i < 4U; ++i) {
            rmec_motor_check_feedback(&robot->wheel_motor[i], now, true);
        }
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

bool rmec_robot_step(rmec_robot_control_t *robot, uint32_t now, uint32_t elapsed,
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
        rmec_motor_check_feedback(motor, now, false);
        armed &= motor->online;
    }
    for (unsigned int i = 0; i < 4; ++i) { robot->target_rpm[i] = 0; }
    if (command_valid) { rmec_chassis_mix_geometry(&robot->command, robot->config->radius, robot->config->half_length,
                                  robot->config->half_width, robot->config->reduction, robot->target_rpm); }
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
        (void)rmec_motor_request(&robot->motors, wheel->id, command);
    }
    if (command_failed) {
        armed = false;
        for (unsigned int i = 0; i < 4; ++i) {
            (void)rmec_motor_enable(&robot->wheel_motor[i], false);
            (void)rmec_motor_request(&robot->motors, robot->config->wheels[i].id, 0);
        }
    }
    (void)rmec_motor_group(&robot->motors, 1, armed, &frames[0]);
    (void)rmec_motor_group(&robot->motors, 5, armed, &frames[1]);
    return armed;
}
