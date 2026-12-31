#include "robot_control.h"
#include "rmec_power_limit.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)
static const uint8_t status[] = {0xa5,13,0,1,0x8d,1,2,0,0,0,0,0,0,0,0,0,0,80,0,2,0x75,0xfa};
static const uint8_t power[] = {0xa5,16,0,1,0xd7,2,2,0,0,0,0,0,0,0xb4,0x42,10,0,0,0,0,0,0,0,0x8a,0xdc};
static const uint8_t dbus[18] = {0,0xa4,0x34,0,1,0x58};
static int verify_power_limits(void);
static unsigned int queued, before_error;
static bool can_error;
static rmec_status_t receive(rmec_can_frame_t *frame)
{
    if (can_error && before_error == 0U) { return RMEC_ERROR_HARDWARE; }
    if (!queued) { return RMEC_ERROR_BUSY; }
    --queued;
    if (before_error) { --before_error; }
    *frame = (rmec_can_frame_t){.id = (uint16_t)(0x201U + queued % 4U), .length = 8};
    return RMEC_OK;
}
static bool motors(rmec_robot_control_t *robot, uint32_t now)
{
    for (uint16_t id = 0x201; id <= 0x204; ++id) {
        const rmec_can_frame_t frame = {.id = id, .length = 8};
        if (!rmec_robot_motor_receive(robot, &frame, now)) { return false; }
    }
    return true;
}
static void referee(rmec_robot_control_t *robot, uint32_t now)
{
    rmec_referee_t parser = {0};
    unsigned int accepted = 0;
    for (size_t i = 0; i < sizeof status; ++i) { accepted |= rmec_referee_feed(&parser, status[i], now); }
    for (size_t i = 0; i < sizeof power; ++i) { accepted |= rmec_referee_feed(&parser, power[i], now); }
    rmec_robot_publish_referee(robot, &parser, accepted, now);
}

static int verify_command_readers(void)
{
    rmec_robot_control_t robot;
    CHECK(rmec_robot_init(&robot, &rmec_robot_bench_config));
    rmec_subscription_t observer = {0};
    rmec_robot_command_t observed = {.enabled = true};
    const uint32_t stamp = UINT32_MAX - 20U;
    CHECK(rmec_robot_read_command(&robot, &observer, &observed, stamp) == RMEC_TOPIC_EMPTY);
    CHECK(!observed.enabled && !observer.seen);
    CHECK(rmec_robot_remote(&robot, dbus, stamp));
    CHECK(motors(&robot, stamp));
    referee(&robot, stamp);
    rmec_robot_poll(&robot, stamp, false);
    CHECK(rmec_robot_read_command(&robot, &observer, &observed, stamp) == RMEC_TOPIC_NEW);
    CHECK(observed.enabled && observed.received_ms == stamp && observed.forward_m_s > 0.0f);
    CHECK(!robot.cursor.seen);
    rmec_can_frame_t command[2];
    CHECK(rmec_robot_step(&robot, stamp, 3, true, command));
    CHECK(robot.cursor.sequence == observer.sequence && robot.command.enabled);
    CHECK(rmec_robot_read_command(&robot, &observer, &observed, stamp + 99U) == RMEC_TOPIC_SAME);
    CHECK(observed.enabled && observed.received_ms == stamp);
    CHECK(rmec_robot_read_command(&robot, &observer, &observed, stamp + 100U) == RMEC_TOPIC_STALE);
    CHECK(!observed.enabled && observed.forward_m_s == 0.0f);

    CHECK(rmec_robot_remote(&robot, dbus, stamp + 101U));
    const uint32_t previous_sequence = observer.sequence;
    rmec_robot_invalidate_remote(&robot, stamp + 102U);
    CHECK(rmec_robot_read_command(&robot, &observer, &observed, stamp + 102U) == RMEC_TOPIC_STALE);
    CHECK(!observed.enabled && observer.sequence == previous_sequence);
    CHECK(motors(&robot, stamp + 102U));
    rmec_robot_poll(&robot, stamp + 102U, false);
    CHECK(!rmec_robot_step(&robot, stamp + 102U, 3, true, command));
    CHECK(!robot.command.enabled && robot.cursor.sequence == previous_sequence);
    for (unsigned int i = 0; i < 8; ++i) { CHECK(command[0].data[i] == 0); }

    CHECK(rmec_robot_remote(&robot, dbus, stamp + 103U));
    rmec_robot_poll(&robot, stamp + 103U, false);
    CHECK(rmec_robot_step(&robot, stamp + 103U, 3, true, command));
    CHECK(observer.sequence == previous_sequence);
    CHECK(rmec_robot_read_command(&robot, &observer, &observed, stamp + 103U) == RMEC_TOPIC_NEW);
    CHECK(observed.enabled && observed.received_ms == stamp + 103U);
    CHECK(observer.sequence == robot.cursor.sequence && observer.sequence == previous_sequence + 2U);
    return 0;
}

static int verify_invalid_geometry(void)
{
    rmec_robot_control_t robot;
    rmec_robot_config_t config = rmec_robot_bench_config;
    config.radius = INFINITY;
    CHECK(!rmec_robot_init(&robot, &config));
    config = rmec_robot_bench_config;
    config.forward_scale = NAN;
    CHECK(!rmec_robot_init(&robot, &config));

    config = rmec_robot_bench_config;
    config.forward_scale = FLT_MAX;
    CHECK(rmec_robot_init(&robot, &config));
    CHECK(rmec_robot_remote(&robot, dbus, 1U) && motors(&robot, 1U));
    referee(&robot, 1U);
    rmec_robot_poll(&robot, 1U, false);
    rmec_can_frame_t frames[2];
    CHECK(!rmec_robot_step(&robot, 1U, 3U, true, frames) && robot.inhibit);
    for (unsigned int wheel = 0; wheel < 4U; ++wheel) {
        CHECK(robot.target_rpm[wheel] == 0 && !robot.wheel_motor[wheel].enabled);
        CHECK(robot.motors.requests[wheel] == 0);
    }
    const uint8_t zeros[8] = {0};
    CHECK(memcmp(frames[0].data, zeros, sizeof zeros) == 0);
    CHECK(memcmp(frames[1].data, zeros, sizeof zeros) == 0);
    return 0;
}

int main(void)
{
    if (verify_invalid_geometry() != 0) { return 1; }
    CHECK(verify_command_readers() == 0);
    rmec_robot_control_t robot;
    CHECK(rmec_robot_init(&robot, &rmec_robot_bench_config));
    rmec_can_frame_t tx[2];
    const uint32_t initial = UINT32_MAX - 20U;
    rmec_robot_poll(&robot, initial, false);
    CHECK(!rmec_robot_step(&robot, initial, 3, true, tx));
    CHECK(rmec_robot_remote(&robot, dbus, initial) && motors(&robot, initial));
    uint8_t invalid_remote[18] = {0, 0xa4, 0x34, 0, 1, 0x58, [12] = 2};
    CHECK(!rmec_robot_remote(&robot, invalid_remote, initial + 1U));
    CHECK(robot.remote.last_ms == initial && robot.topic.sequence == 1U);
    referee(&robot, initial);
    rmec_robot_poll(&robot, 1, false);
    CHECK(rmec_robot_step(&robot, 1, 3, true, tx) && tx[0].id == 0x200 && tx[0].data[0] != 0);
    printf("normal rpm=%d scale=%.3f can=%03x\n", robot.target_rpm[0], robot.scale, (unsigned int)tx[0].id);
    CHECK(robot.scale > .39f && robot.scale < .41f && robot.log.count == 7);
    rmec_robot_poll(&robot, 29, false);
    CHECK(motors(&robot, 29) && !rmec_robot_step(&robot, 29, 3, true, tx));
    for (size_t i = 0; i < 8; ++i) { CHECK(tx[0].data[i] == 0); }
    puts("feedback timeout: group 0x200 zero");
    rmec_robot_poll(&robot, 30, false);
    CHECK(!rmec_robot_step(&robot, 30, 3, false, tx));
    CHECK(rmec_robot_step(&robot, 30, 3, true, tx));
    rmec_robot_poll(&robot, 79, false);
    CHECK(rmec_robot_remote(&robot, dbus, 79) && motors(&robot, 79));
    CHECK(!rmec_robot_step(&robot, 79, 3, true, tx));
    CHECK(motors(&robot, 479) && rmec_robot_remote(&robot, dbus, 479));
    rmec_robot_poll(&robot, 479, false);
    CHECK(!rmec_robot_step(&robot, 479, 3, true, tx) && robot.scale == 0);
    CHECK(rmec_robot_init(&robot, &rmec_robot_fixture_config));
    CHECK(rmec_dji_group_set_mask(&robot.motors.group_set) == 3U &&
          robot.wheel_motor[0].speed_pid.kp == 3);
    CHECK(robot.wheel_motor[0].capabilities.effort_limit == 10000);
    CHECK(robot.wheel_motor[1].capabilities.effort_limit == 16384);
    robot.motors.requests[0] = INT16_MAX;
    robot.motors.requests[1] = INT16_MIN;
    robot.motors.requests[2] = 1000;
    robot.motors.requests[3] = 2000;
    CHECK(rmec_robot_motor_frames(&robot, true, tx));
    const uint8_t group_one[] = {0, 0, 0xc0, 0, 0, 0, 0x07, 0xd0};
    const uint8_t group_two[] = {0x03, 0xe8, 0, 0, 0x27, 0x10, 0, 0};
    CHECK(tx[0].id == 0x200U && tx[0].length == sizeof group_one &&
          memcmp(tx[0].data, group_one, sizeof group_one) == 0);
    CHECK(tx[1].id == 0x1ffU && tx[1].length == sizeof group_two &&
          memcmp(tx[1].data, group_two, sizeof group_two) == 0);
    CHECK(rmec_robot_remote(&robot, dbus, 10));
    referee(&robot, 10);
    const uint8_t ids[] = {7, 2, 5, 4};
    for (size_t i = 0; i < 4; ++i) {
        const rmec_can_frame_t feedback = {.id = (uint16_t)(0x200U + ids[i]), .length = 8,
                                           .data = {0, 0, 0, (uint8_t)(10U + i), 0, 0, 42}};
        CHECK(rmec_robot_motor_receive(&robot, &feedback, 10));
    }
    rmec_robot_poll(&robot, 11, false);
    CHECK(rmec_robot_step(&robot, 11, 3, true, tx));
    CHECK(robot.target_rpm[0] == -57 && robot.target_rpm[1] == 57);
    CHECK(tx[0].id == 0x200 && tx[0].data[2] == 0 && tx[0].data[3] == 92);
    CHECK(tx[1].id == 0x1ff && tx[1].data[1] == 180 && tx[1].data[4] == 0xff && tx[1].data[5] == 55);
    CHECK(robot.motors.feedback[0].temperature == 0 && robot.motors.feedback[1].temperature == 42);
    const rmec_can_frame_t high_rpm = {.id = 0x207, .length = 8, .data = {0, 0, 0x7f, 0xff}};
    CHECK(rmec_robot_motor_receive(&robot, &high_rpm, 12));
    rmec_can_frame_t low_rpm = {.id = 0x202, .length = 8, .data = {0, 0, 0x80, 0}};
    CHECK(rmec_robot_motor_receive(&robot, &low_rpm, 12));
    rmec_robot_poll(&robot, 12, false);
    CHECK(rmec_robot_step(&robot, 12, 3, true, tx));
    CHECK(tx[0].data[2] == 0x03 && tx[0].data[3] == 0x20); /* ID 2: +800. */
    CHECK(tx[1].data[4] == 0xfc && tx[1].data[5] == 0xe0); /* ID 7: -800. */
    /* Lose the group mapping after both command frames carried nonzero effort. */
    const rmec_dji_group_set_t saved_groups = robot.motors.group_set;
    robot.motors.group_set = (rmec_dji_group_set_t){0};
    CHECK(!rmec_robot_control_step(&robot, 13, 3, true, tx) && robot.inhibit);
    CHECK(tx[0].id == 0x200 && tx[1].id == 0x1ff);
    for (size_t i = 0; i < 8; ++i) {
        CHECK(tx[0].data[i] == 0 && tx[1].data[i] == 0);
    }
    for (size_t i = 0; i < 4; ++i) {
        CHECK(robot.motors.requests[i] == 0 && !robot.wheel_motor[i].enabled);
        CHECK(!robot.wheel_motor[i].mode_active && !robot.wheel_motor[i].speed_pid.running);
    }
    robot.motors.group_set = saved_groups;
    CHECK(!rmec_robot_control_step(&robot, 14, 3, true, tx));
    rmec_robot_poll(&robot, 15, false);
    CHECK(rmec_robot_step(&robot, 15, 3, true, tx));

    robot.wheel_motor[0].speed_pid.kp = NAN;
    CHECK(!rmec_robot_step(&robot, 16, 3, true, tx));
    for (size_t i = 0; i < 8; ++i) {
        CHECK(tx[0].data[i] == 0 && tx[1].data[i] == 0);
    }
    printf("fixture rpm=%d groups=%03x,%03x\n", robot.target_rpm[0], (unsigned int)tx[0].id, (unsigned int)tx[1].id);

    const rmec_can_port_t can = {.receive = receive};
    rmec_can_rx_t rx = {0};
    CHECK(rmec_robot_init(&robot, &rmec_robot_bench_config));
    queued = 3;
    CHECK(rmec_robot_read_can(&robot, &can, &rx, initial) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(queued == 0 && !robot.wheel_motor[0].online);
    queued = 4;
    CHECK(rmec_robot_read_can(&robot, &can, &rx, initial + 3) == RMEC_OK);
    CHECK(robot.wheel_motor[0].feedback_ms == initial && robot.wheel_motor[0].online);
    queued = 4;
    CHECK(rmec_robot_read_can(&robot, &can, &rx, initial + 53) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(queued == 0 && !robot.wheel_motor[0].online && robot.wheel_motor[0].feedback_ms == initial);
    CHECK(rmec_robot_read_can(&robot, &can, &rx, initial + 54) == RMEC_OK && !robot.wheel_motor[0].online);
    queued = 4;
    CHECK(rmec_robot_read_can(&robot, &can, &rx, initial + 55) == RMEC_OK);
    CHECK(robot.wheel_motor[0].feedback_ms == initial + 54 && robot.wheel_motor[0].online);
    queued = 4;
    before_error = 1;
    can_error = true;
    CHECK(rmec_robot_read_can(&robot, &can, &rx, initial + 56) == RMEC_ERROR_HARDWARE);
    CHECK(!robot.wheel_motor[3].online && robot.wheel_motor[3].feedback_ms == initial + 54);
    can_error = false;
    CHECK(rmec_robot_read_can(&robot, &can, &rx, initial + 57) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(queued == 0 && !robot.wheel_motor[0].online);
    queued = 16;
    CHECK(rmec_robot_read_can(&robot, &can, &rx, initial + 58) == RMEC_ERROR_TIMEOUT && queued == 7);
    CHECK(rmec_robot_read_can(&robot, &can, &rx, initial + 59) == RMEC_ERROR_NOT_INITIALIZED && queued == 0);
    queued = 8;
    CHECK(rmec_robot_read_can(&robot, &can, &rx, initial + 60) == RMEC_OK && queued == 0);
    CHECK(robot.wheel_motor[0].online && !robot.wheel_motor[0].enabled);
    CHECK(!rmec_robot_step(&robot, initial + 60, 3, false, tx));
    return verify_power_limits();
}

static int verify_power_limits(void)
{
    CHECK(rmec_power_effort_scale(72.0f, 0.0f, 20.0f, 20.0f) == 1.0f);
    CHECK(rmec_power_effort_scale(72.0f, 72.0f, 20.0f, 20.0f) == 1.0f);
    CHECK(rmec_power_effort_scale(72.0f, 144.0f, 10.0f, 20.0f) == 0.25f);
    CHECK(rmec_power_effort_scale(72.0f, 36.0f, 30.0f, 20.0f) == 1.0f);
    CHECK(rmec_power_effort_scale(0.0f, 0.0f, 20.0f, 20.0f) == 0.0f);
    CHECK(rmec_power_effort_scale(72.0f, 36.0f, 0.0f, 20.0f) == 0.0f);
    CHECK(rmec_power_effort_scale(72.0f, 36.0f, 1.0f, 0.0f) == 0.0f);
    CHECK(rmec_power_effort_scale(INFINITY, 36.0f, 20.0f, 20.0f) == 0.0f);
    CHECK(rmec_power_effort_scale(72.0f, INFINITY, 20.0f, 20.0f) == 0.0f);
    CHECK(rmec_power_effort_scale(72.0f, -1.0f, 20.0f, 20.0f) == 0.0f);
    CHECK(rmec_power_effort_scale(72.0f, 36.0f, 20.0f, NAN) == 0.0f);

    rmec_robot_control_t robot;
    rmec_can_frame_t tx[2];
    CHECK(rmec_robot_init(&robot, &rmec_robot_bench_config));
    CHECK(rmec_robot_remote(&robot, dbus, 1U) && motors(&robot, 1U));
    referee(&robot, 1U);
    rmec_robot_poll(&robot, 1U, false);
    CHECK(rmec_robot_step(&robot, 1U, 3U, true, tx));
    CHECK(robot.scale > 0.39f && robot.scale < 0.41f);

    /* Exercise an invalid sample from an in-process producer. The serial
     * Referee decoder separately rejects these samples before publication. */
    const rmec_referee_t invalid = {.power_w = NAN, .buffer_j = 10U, .power_ms = 2U};
    rmec_robot_publish_referee(&robot, &invalid, RMEC_REFEREE_POWER, 2U);
    rmec_robot_poll(&robot, 2U, false);
    CHECK(!rmec_robot_step(&robot, 2U, 3U, true, tx) && robot.scale == 0.0f);
    for (unsigned int i = 0; i < 8U; ++i) { CHECK(tx[0].data[i] == 0U && tx[1].data[i] == 0U); }
    referee(&robot, 3U);
    rmec_robot_poll(&robot, 3U, false);
    CHECK(!rmec_robot_step(&robot, 3U, 3U, false, tx));
    CHECK(rmec_robot_step(&robot, 3U, 3U, true, tx));
    return 0;
}
