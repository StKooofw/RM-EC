#include "rmec_dbus.h"
#include "rmec_referee.h"
#include "rmec_dji_motor.h"
#include "rmec_filter.h"
#include "rmec_crc.h"
#include <stdio.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)
int main(void)
{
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
    rmec_pid_t pid = {.kp = 2};
    CHECK(rmec_pid_step(&pid, 2, .01f, 3, true) == 3);
    CHECK(rmec_pid_step(&pid, 2, .01f, 3, false) == 0 && !pid.running);
    CHECK(rmec_pid_step(&pid, 1, .1f, 3, true) == 2);
    rmec_lowpass_t filter = {0};
    CHECK(rmec_lowpass_step(&filter, 4, .5f) == 4 && rmec_lowpass_step(&filter, 8, .5f) == 6);
    return 0;
}
