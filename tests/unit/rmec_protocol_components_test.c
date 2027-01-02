#include "rmec_dbus.h"
#include "rmec_referee.h"
#include "rmec_dji_motor.h"
#include "rmec_filter.h"
#include "rmec_crc.h"
#include <stdio.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)
static int referee_headers(void)
{
    rmec_referee_t rx = {0};
    for (unsigned int length = 0; length <= sizeof rx.frame - 9U; ++length) {
        for (unsigned int seq = 0; seq <= UINT8_MAX; ++seq) {
            const uint8_t header[] = {0xa5, (uint8_t)length, 0, (uint8_t)seq};
            const uint8_t crc = (uint8_t)rmec_crc_reflected(header, sizeof header, 0xffU, 0x8cU);
            for (unsigned int bad = 0; bad <= 1U; ++bad) {
                rx = (rmec_referee_t){0};
                for (size_t i = 0; i < sizeof header; ++i) { rmec_referee_feed(&rx, header[i], 1U); }
                rmec_referee_feed(&rx, (uint8_t)(crc ^ bad), 1U);
                CHECK(rx.rejected == bad && (rx.used == 5U) == !bad);
            }
        }
    }
    return 0;
}

static int referee_frame_crc(void)
{
    /* A fixed prefix and every last payload byte cover all CRC16 table indices. */
    uint8_t frame[22] = {0xa5, 13, 0, 1, 0x8d, 1, 2};
    for (unsigned int value = 0; value <= UINT8_MAX; ++value) {
        frame[19] = (uint8_t)value;
        const uint16_t crc = rmec_crc_reflected(frame, 20, 0xffffU, 0x8408U);
        frame[20] = (uint8_t)crc;
        frame[21] = (uint8_t)(crc >> 8);
        for (unsigned int bad = 0; bad <= 1U; ++bad) {
            rmec_referee_t rx = {0};
            for (size_t i = 0; i < sizeof frame - 1U; ++i) { rmec_referee_feed(&rx, frame[i], 1U); }
            const unsigned int fields = rmec_referee_feed(&rx, (uint8_t)(frame[21] ^ bad), 1U);
            CHECK(fields == (bad ? 0U : RMEC_REFEREE_STATE));
            CHECK(rx.state_seen == !bad && rx.rejected == bad);
        }
    }
    return 0;
}

int main(void)
{
    CHECK(referee_headers() == 0);
    CHECK(referee_frame_crc() == 0);
    const uint8_t check[] = "123456789";
    CHECK(rmec_crc_reflected(check, 9, 0xff, 0x8c) == 0x0b);
    CHECK(rmec_crc_reflected(check, 9, 0xffff, 0x8408) == 0x6f91);
    uint8_t dbus[18] = {0, 0xa4, 0x34, 0, 1, 0x58, 0, 0x80, 0xff, 0x7f,
                        0xff, 0xff, 1, 0, 0x42, 0x81, 0x23, 0xfc};
    rmec_dbus_t remote = {0};
    CHECK(rmec_dbus_decode(dbus, sizeof dbus, &remote));
    CHECK(remote.channel[1] == 660 && remote.channel[0] == 0 && remote.switch_right == 1);
    CHECK(!rmec_dbus_decode(dbus, 17, &remote) && remote.channel[1] == 660);
    CHECK(remote.mouse_x == INT16_MIN && remote.mouse_y == INT16_MAX && remote.mouse_z == -1);
    CHECK(remote.mouse_left && !remote.mouse_right && remote.keyboard == 0x8142);
    CHECK(remote.tail_raw == 0xfc23 && remote.yuelu_dial == 35);
    dbus[12] = 2;
    dbus[14] = 0;
    CHECK(!rmec_dbus_decode(dbus, sizeof dbus, &remote) && remote.mouse_left && remote.keyboard == 0x8142);
    const uint8_t state[] = {0xa5,13,0,1,0x8d,1,2,0,0,0,0,0,0,0,0,0,0,80,0,2,0x75,0xfa};
    rmec_referee_t referee = {0};
    rmec_referee_feed(&referee, 0xa5, 0);
    for (size_t i = 0; i < sizeof state; ++i) { rmec_referee_feed(&referee, state[i], 30); }
    CHECK(referee.rejected == 1 && referee.state_seen && referee.limit_w == 80 && referee.enabled);
    for (size_t i = 0; i < sizeof state; ++i) { rmec_referee_feed(&referee, state[i] ^ (i == 21), 31); }
    CHECK(referee.rejected == 2 && referee.state_ms == 30);
    const uint8_t power[] = {0xa5,16,0,1,0xd7,2,2,0,0,0,0,0,0,0xb4,0x42,10,0,0,0,0,0,0,0,0x8a,0xdc};
    for (size_t i = 0; i < sizeof power; ++i) { rmec_referee_feed(&referee, power[i], 32); }
    CHECK(referee.power_seen && referee.power_w == 90.0f && referee.buffer_j == 10);
    /* Noise and a false SOF must not consume the real header. */
    rmec_referee_feed(&referee, 0x42, 33);
    rmec_referee_feed(&referee, 0xa5, 33);
    for (size_t i = 0; i < sizeof state; ++i) { rmec_referee_feed(&referee, state[i], 33); }
    CHECK(referee.state_ms == 33);
    /* Missing CRC byte immediately followed by a valid frame, with no idle gap. */
    for (size_t i = 0; i + 1 < sizeof state; ++i) { rmec_referee_feed(&referee, state[i], 34); }
    CHECK(referee.state_ms == 33);
    for (size_t i = 0; i < sizeof power; ++i) { rmec_referee_feed(&referee, power[i], 34); }
    CHECK(referee.state_ms == 33 && referee.power_ms == 34 && referee.used == 0);
    /* A valid header with a missing payload can delay resynchronization. */
    const uint8_t incomplete[] = {0xa5, 20, 0, 0, 0x17};
    for (size_t i = 0; i < sizeof incomplete; ++i) { rmec_referee_feed(&referee, incomplete[i], 40); }
    for (size_t i = 0; i < sizeof state; ++i) { rmec_referee_feed(&referee, state[i], 41); }
    CHECK(referee.state_ms == 33);
    rmec_referee_feed(&referee, 0, 42);
    CHECK(rmec_referee_feed(&referee, 0, 43) == RMEC_REFEREE_STATE && referee.state_ms == 41);
    const int16_t voltage[] = {30000, -30000, -1, 123};
    rmec_can_frame_t frame;
    CHECK(rmec_gm6020_voltage(5, voltage, &frame) && frame.id == 0x2ff && frame.data[0] == 0x61 &&
          frame.data[1] == 0xa8 && frame.data[2] == 0x9e && frame.data[3] == 0x58 && frame.data[6] == 0 && frame.data[7] == 0);
    frame.id = 0x20b;
    frame.data[0] = 0;
    rmec_dji_feedback_t feedback;
    CHECK(rmec_gm6020_feedback(&frame, 7, &feedback) && !rmec_gm6020_feedback(&frame, 8, &feedback));
    const rmec_dji_group_device_t invalid_devices[] = {
        {.logical_key = 1, .motor_id = 2, .model = RMEC_DJI_C620},
        {.logical_key = 2, .motor_id = 2, .model = RMEC_DJI_C610},
    };
    rmec_dji_group_set_t group_set = {0};
    const int16_t requests[] = {INT16_MAX, INT16_MIN, 150, -200};
    frame = (rmec_can_frame_t){.id = 0x321, .length = 1, .data = {0x5a}};
    CHECK(rmec_dji_group_set_encode(&group_set, 0, requests, 4, true, &frame) ==
          RMEC_ERROR_NOT_INITIALIZED);
    CHECK(frame.id == 0x321 && frame.length == 1 && frame.data[0] == 0x5a);
    CHECK(rmec_dji_group_set_encode(NULL, 0, requests, 4, true, &frame) ==
          RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_dji_group_set_encode(&group_set, 0, requests, 4, true, NULL) ==
          RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_dji_group_set_init(NULL, invalid_devices, 2) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_dji_group_set_init(&group_set, invalid_devices, 2) == RMEC_ERROR_INVALID_PARAM);
    CHECK(group_set.count == 0 && group_set.group_mask == 0);
    CHECK(rmec_dji_group_set_init(&group_set, invalid_devices, RMEC_DJI_MOTOR_COUNT + 1U) ==
          RMEC_ERROR_INVALID_PARAM);
    CHECK(group_set.count == 0 && group_set.group_mask == 0);
    const rmec_dji_group_device_t duplicate_keys[] = {
        {.logical_key = 1, .motor_id = 2, .model = RMEC_DJI_C620},
        {.logical_key = 1, .motor_id = 3, .model = RMEC_DJI_C610},
    };
    CHECK(rmec_dji_group_set_init(&group_set, duplicate_keys, 2) == RMEC_ERROR_INVALID_PARAM);
    CHECK(group_set.count == 0 && group_set.group_mask == 0);
    const rmec_dji_group_device_t devices[] = {
        {.logical_key = 1, .motor_id = 7, .model = RMEC_DJI_C610},
        {.logical_key = 2, .motor_id = 2, .model = RMEC_DJI_C620},
        {.logical_key = 3, .motor_id = 5, .model = RMEC_DJI_C620},
        {.logical_key = 4, .motor_id = 4, .model = RMEC_DJI_C610},
    };
    CHECK(rmec_dji_group_set_init(&group_set, devices, 4) == RMEC_OK);
    CHECK(rmec_dji_group_set_init(&group_set, devices, 4) == RMEC_ERROR_BUSY);
    CHECK(rmec_dji_group_set_mask(&group_set) == 3U);
    CHECK(rmec_dji_group_set_mask(NULL) == 0U);
    frame = (rmec_can_frame_t){.id = 0x207, .length = 8, .data = {0x12, 0x34, 0, 9, 0, 8, 55}};
    uint8_t logical_key = 0;
    CHECK(rmec_dji_group_set_decode(&group_set, &frame, &logical_key, &feedback));
    CHECK(logical_key == 1 && feedback.angle == 0x1234 && feedback.rpm == 9 &&
          feedback.current == 8 && feedback.temperature == 0);
    logical_key = 77;
    feedback = (rmec_dji_feedback_t){.angle = 99, .temperature = 44};
    frame.id = 0x208;
    CHECK(!rmec_dji_group_set_decode(&group_set, &frame, &logical_key, &feedback));
    CHECK(logical_key == 77 && feedback.angle == 99 && feedback.temperature == 44);
    frame = (rmec_can_frame_t){.id = 0x207, .length = 8, .data = {0x20, 0, 0, 1}};
    CHECK(!rmec_dji_group_set_decode(&group_set, &frame, &logical_key, &feedback));
    CHECK(logical_key == 77 && feedback.angle == 99 && feedback.temperature == 44);
    CHECK(rmec_dji_group_set_encode(&group_set, 0, requests, 4, true, &frame) == RMEC_OK);
    const uint8_t first_group[] = {0, 0, 0xc0, 0, 0, 0, 0xff, 0x38};
    CHECK(frame.id == 0x200 && frame.length == 8 &&
          memcmp(frame.data, first_group, sizeof first_group) == 0);
    const rmec_can_frame_t encoded_group = frame;
    CHECK(rmec_dji_group_set_encode(&group_set, 0, requests, 3, true, &frame) ==
          RMEC_ERROR_INVALID_PARAM);
    CHECK(frame.id == encoded_group.id && frame.length == encoded_group.length &&
          memcmp(frame.data, encoded_group.data, sizeof frame.data) == 0);
    CHECK(rmec_dji_group_set_encode(&group_set, 1, requests, 4, true, &frame) == RMEC_OK);
    const uint8_t second_group[] = {0, 150, 0, 0, 0x27, 0x10, 0, 0};
    CHECK(frame.id == 0x1ff && frame.length == 8 &&
          memcmp(frame.data, second_group, sizeof second_group) == 0);
    CHECK(rmec_dji_group_set_encode(&group_set, 1, requests, 4, false, &frame) == RMEC_OK);
    CHECK(frame.id == 0x1ff);
    for (size_t i = 0; i < sizeof frame.data; ++i) {
        CHECK(frame.data[i] == 0);
    }
    CHECK(rmec_dji_group_set_encode(&group_set, RMEC_DJI_GROUP_COUNT, requests, 4, true, &frame) ==
          RMEC_ERROR_INVALID_PARAM);
    rmec_pid_t pid = {.kp = 2};
    CHECK(rmec_pid_step(&pid, 2, .01f, 3, true) == 3);
    CHECK(rmec_pid_step(&pid, 2, .01f, 3, false) == 0 && !pid.running);
    CHECK(rmec_pid_step(&pid, 1, .1f, 3, true) == 2);
    rmec_lowpass_t filter = {0};
    CHECK(rmec_lowpass_step(&filter, 4, .5f) == 4 && rmec_lowpass_step(&filter, 8, .5f) == 6);
    return 0;
}
