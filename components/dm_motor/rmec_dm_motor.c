/* Frame layout adapted from HNUYueLuRM/basic_framework at
 * c1394f37123a36f58a02cf3ddc60db69725bbd35, modules/motor/DMmotor.
 * Copyright (c) 2022 NeoZng. See LICENSE.yuelu.txt. */
#include "rmec_dm_motor.h"
#include <math.h>

static bool valid_limit(float limit)
{
    return isfinite(limit) && limit > 0.0f;
}

rmec_status_t rmec_dm_init(rmec_dm_motor_t *motor, const rmec_dm_config_t *config)
{
    if (!config || config->command_id > 0x7ffU || config->feedback_id > 0x7ffU ||
        !valid_limit(config->position_max_rad) || !valid_limit(config->velocity_max_rad_s) ||
        !valid_limit(config->torque_max_nm) || !config->feedback_timeout_ms ||
        config->feedback_timeout_ms > INT32_MAX) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    *motor = (rmec_dm_motor_t){.config = *config, .initialized = true};
    return RMEC_OK;
}

static void expire(rmec_dm_motor_t *motor, uint32_t now)
{
    if (motor->online && now - motor->feedback.time_ms >= motor->config.feedback_timeout_ms) {
        motor->online = false;
        motor->disable_pending |= motor->enabled;
        motor->enabled = false;
    }
}

static float decode(unsigned int code, unsigned int top, float limit)
{
    return ((float)code * 2.0f / (float)top - 1.0f) * limit;
}

rmec_status_t rmec_dm_receive(rmec_dm_motor_t *motor, const rmec_can_frame_t *frame, uint32_t now)
{
    if (!motor->initialized) { return RMEC_ERROR_NOT_INITIALIZED; }
    expire(motor, now);
    if (!frame || frame->id != motor->config.feedback_id || frame->length != 8U) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    const uint8_t *data = frame->data;
    motor->feedback = (rmec_dm_feedback_t){
        .position_rad = decode(((unsigned int)data[1] << 8) | data[2], 65535U, motor->config.position_max_rad),
        .velocity_rad_s = decode(((unsigned int)data[3] << 4) | (data[4] >> 4), 4095U, motor->config.velocity_max_rad_s),
        .torque_nm = decode(((unsigned int)(data[4] & 15U) << 8) | data[5], 4095U, motor->config.torque_max_nm),
        .header_raw = data[0], .mos_temperature_raw = data[6], .rotor_temperature_raw = data[7], .time_ms = now,
    };
    motor->online = true;
    return RMEC_OK;
}

static rmec_status_t mode(const rmec_dm_motor_t *motor, const rmec_can_port_t *can, uint8_t code)
{
    const rmec_can_frame_t frame = {.id = motor->config.command_id, .length = 8,
        .data = {255, 255, 255, 255, 255, 255, 255, code}};
    return can->send(&frame);
}

rmec_status_t rmec_dm_poll(rmec_dm_motor_t *motor, const rmec_can_port_t *can, uint32_t now)
{
    if (!motor->initialized) { return RMEC_ERROR_NOT_INITIALIZED; }
    expire(motor, now);
    if (!motor->disable_pending) { return RMEC_OK; }
    const rmec_status_t status = mode(motor, can, 0xfd);
    if (status == RMEC_OK) { motor->disable_pending = false; }
    return status;
}

rmec_status_t rmec_dm_enable(rmec_dm_motor_t *motor, const rmec_can_port_t *can, uint32_t now)
{
    if (!motor->initialized) { return RMEC_ERROR_NOT_INITIALIZED; }
    expire(motor, now);
    if (motor->disable_pending) { return RMEC_ERROR_BUSY; }
    if (!motor->online) { return RMEC_ERROR_TIMEOUT; }
    if (motor->enabled) { return RMEC_OK; }
    const rmec_status_t status = mode(motor, can, 0xfc);
    motor->enabled = status == RMEC_OK;
    return status;
}

rmec_status_t rmec_dm_disable(rmec_dm_motor_t *motor, const rmec_can_port_t *can)
{
    if (!motor->initialized) { return RMEC_ERROR_NOT_INITIALIZED; }
    motor->enabled = false;
    motor->disable_pending = true;
    const rmec_status_t status = mode(motor, can, 0xfd);
    if (status == RMEC_OK) { motor->disable_pending = false; }
    return status;
}

rmec_status_t rmec_dm_torque(rmec_dm_motor_t *motor, const rmec_can_port_t *can, uint32_t now, float torque_nm)
{
    if (!motor->initialized) { return RMEC_ERROR_NOT_INITIALIZED; }
    expire(motor, now);
    if (!motor->online) { return RMEC_ERROR_TIMEOUT; }
    if (!motor->enabled) { return RMEC_ERROR_NOT_INITIALIZED; }
    const float limit = motor->config.torque_max_nm;
    if (!isfinite(torque_nm) || torque_nm < -limit || torque_nm > limit) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    const uint16_t torque = (uint16_t)((torque_nm / limit + 1.0f) * 2047.5f);
    /* Zero symmetric P/V and zero Kp/Kd, matching the upstream torque path. */
    const rmec_can_frame_t frame = {.id = motor->config.command_id, .length = 8,
        .data = {0x7f, 0xff, 0x7f, 0xf0, 0, 0, (uint8_t)(torque >> 8), (uint8_t)torque}};
    return can->send(&frame);
}
