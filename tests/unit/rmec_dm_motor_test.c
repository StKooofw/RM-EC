#include "rmec_dm_motor.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } } while (0)
static rmec_status_t response;
static rmec_can_frame_t sent;
static unsigned int sends;
static rmec_status_t send(const rmec_can_frame_t *frame)
{
    sent = *frame;
    ++sends;
    return response;
}

int main(void)
{
    const rmec_can_port_t can = {.send = send};
    const rmec_dm_config_t config = {0x31, 0x19, 12.5f, 45.0f, 18.0f, 20};
    rmec_dm_motor_t motor = {0}, other = {0};
    CHECK(rmec_dm_init(&motor, &(rmec_dm_config_t){0}) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_dm_init(&motor, &config) == RMEC_OK);
    CHECK(rmec_dm_init(&other, &config) == RMEC_OK);
    CHECK(rmec_dm_poll(&motor, &can, 0) == RMEC_OK && sends == 0);
    CHECK(rmec_dm_enable(&motor, &can, 0) == RMEC_ERROR_TIMEOUT && sends == 0);
    const uint32_t start = UINT32_MAX - 10U;
    rmec_can_frame_t feedback = {.id = 0x19, .length = 8, .data = {0x91, 0xff, 0xff, 0, 0x0f, 0xff, 28, 29}};
    CHECK(rmec_dm_receive(&motor, &feedback, start) == RMEC_OK && motor.online && !other.online);
    CHECK(motor.feedback.position_rad == 12.5f && motor.feedback.velocity_rad_s == -45.0f);
    CHECK(motor.feedback.torque_nm == 18.0f && motor.feedback.header_raw == 0x91);
    CHECK(motor.feedback.mos_temperature_raw == 28 && motor.feedback.rotor_temperature_raw == 29);
    CHECK(rmec_dm_torque(&motor, &can, start, 0) == RMEC_ERROR_NOT_INITIALIZED && sends == 0);
    response = RMEC_ERROR_BUSY;
    CHECK(rmec_dm_enable(&motor, &can, start) == RMEC_ERROR_BUSY && !motor.enabled);
    response = RMEC_OK;
    CHECK(rmec_dm_enable(&motor, &can, start) == RMEC_OK && motor.enabled);
    CHECK(sent.id == 0x31 && sent.length == 8 && memcmp(sent.data, "\xff\xff\xff\xff\xff\xff\xff\xfc", 8) == 0);
    CHECK(rmec_dm_torque(&motor, &can, start, -18) == RMEC_OK);
    CHECK(memcmp(sent.data, "\x7f\xff\x7f\xf0\x00\x00\x00\x00", 8) == 0);
    CHECK(rmec_dm_torque(&motor, &can, start, 0) == RMEC_OK);
    CHECK(memcmp(sent.data, "\x7f\xff\x7f\xf0\x00\x00\x07\xff", 8) == 0);
    CHECK(rmec_dm_torque(&motor, &can, start, 18) == RMEC_OK);
    CHECK(memcmp(sent.data, "\x7f\xff\x7f\xf0\x00\x00\x0f\xff", 8) == 0);
    const unsigned int before = sends;
    CHECK(rmec_dm_torque(&motor, &can, start, 19) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_dm_torque(&motor, &can, start, NAN) == RMEC_ERROR_INVALID_PARAM && sends == before);
    feedback.length = 7;
    CHECK(rmec_dm_receive(&motor, &feedback, start + 19) == RMEC_ERROR_INVALID_PARAM);
    feedback.length = 8;
    feedback.id = 0x18;
    CHECK(rmec_dm_receive(&motor, &feedback, start + 19) == RMEC_ERROR_INVALID_PARAM);
    CHECK(motor.feedback.time_ms == start && motor.enabled);
    feedback.id = 0x19;
    CHECK(rmec_dm_receive(&motor, &feedback, start + 20) == RMEC_OK);
    CHECK(motor.online && !motor.enabled && motor.disable_pending);
    CHECK(rmec_dm_enable(&motor, &can, start + 20) == RMEC_ERROR_BUSY && sends == before);
    response = RMEC_ERROR_BUSY;
    CHECK(rmec_dm_poll(&motor, &can, start + 20) == RMEC_ERROR_BUSY && motor.disable_pending);
    CHECK(memcmp(sent.data, "\xff\xff\xff\xff\xff\xff\xff\xfd", 8) == 0);
    response = RMEC_OK;
    CHECK(rmec_dm_poll(&motor, &can, start + 21) == RMEC_OK && !motor.disable_pending);
    CHECK(rmec_dm_torque(&motor, &can, start + 21, 1) == RMEC_ERROR_NOT_INITIALIZED && sent.data[7] == 0xfd);
    CHECK(rmec_dm_enable(&motor, &can, start + 21) == RMEC_OK && sent.data[7] == 0xfc);
    CHECK(rmec_dm_poll(&motor, &can, start + 40) == RMEC_OK && !motor.online && !motor.enabled && sent.data[7] == 0xfd);
    CHECK(rmec_dm_disable(&motor, &can) == RMEC_OK && sent.data[7] == 0xfd);
    return 0;
}
