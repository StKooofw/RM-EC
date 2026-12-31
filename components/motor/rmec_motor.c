#include "rmec_motor.h"

rmec_status_t rmec_motor_init(rmec_motor_t *motor, rmec_motor_capabilities_t capabilities,
                              rmec_pid_t gains, uint32_t timeout_ms, uint32_t max_encoder_gap_ms)
{
    if (!timeout_ms || !max_encoder_gap_ms || max_encoder_gap_ms >= timeout_ms ||
        capabilities.counts_per_turn < 2U || capabilities.counts_per_turn % 2U ||
        !capabilities.effort_limit || capabilities.effort_limit > INT16_MAX ||
        !capabilities.modes || (capabilities.modes & ~3U) ||
        !isfinite(gains.kp) || !isfinite(gains.ki) || !isfinite(gains.kd) ||
        (unsigned int)capabilities.effort_unit > RMEC_MOTOR_VOLTAGE_COUNTS) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    *motor = (rmec_motor_t){.capabilities = capabilities, .timeout_ms = timeout_ms,
        .max_encoder_gap_ms = max_encoder_gap_ms,
        .speed_pid = {.kp = gains.kp, .ki = gains.ki, .kd = gains.kd}};
    return RMEC_OK;
}

rmec_status_t rmec_motor_enable(rmec_motor_t *motor, bool enabled)
{
    if (enabled && !motor->online) { return RMEC_ERROR_NOT_INITIALIZED; }
    motor->enabled = enabled;
    if (!enabled) {
        motor->mode_active = false;
        (void)rmec_pid_step(&motor->speed_pid, 0, 0, 1, false);
    }
    return RMEC_OK;
}

void rmec_motor_check_feedback(rmec_motor_t *motor, uint32_t now, bool transport_lost)
{
    if (motor->online && (transport_lost || now - motor->feedback_ms >= motor->timeout_ms)) {
        motor->online = false;
        motor->position_valid = false;
        motor->position_zeroed = false;
        (void)rmec_motor_enable(motor, false);
    }
}

rmec_status_t rmec_motor_feedback(rmec_motor_t *motor, uint16_t angle, int16_t rpm, uint32_t now)
{
    const int32_t turn = motor->capabilities.counts_per_turn;
    rmec_motor_check_feedback(motor, now, false);
    if (angle >= turn) { return RMEC_ERROR_INVALID_PARAM; }
    if (motor->position_valid) {
        int32_t delta = (int32_t)angle - motor->angle;
        const int32_t half = turn / 2;
        if (delta > half) { delta -= turn; }
        if (delta < -half) { delta += turn; }
        if (delta == half || delta == -half || now - motor->feedback_ms > motor->max_encoder_gap_ms ||
            (delta > 0 && motor->position_counts > INT64_MAX - delta) ||
            (delta < 0 && motor->position_counts < INT64_MIN - delta)) {
            motor->position_valid = false;
            motor->position_zeroed = false;
            if (motor->mode_active && motor->last_mode == RMEC_MOTOR_POSITION) {
                (void)rmec_motor_enable(motor, false);
            }
        } else {
            motor->position_counts += delta;
        }
    }
    if (!motor->has_feedback) {
        motor->position_valid = true;
        motor->has_feedback = true;
    }
    motor->angle = angle;
    motor->speed_rpm = rpm;
    motor->feedback_ms = now;
    motor->online = true;
    return RMEC_OK;
}

rmec_status_t rmec_motor_zero_position(rmec_motor_t *motor)
{
    if (!motor->online) { return RMEC_ERROR_NOT_INITIALIZED; }
    motor->position_counts = 0;
    motor->position_valid = true;
    motor->position_zeroed = true;
    motor->mode_active = false;
    (void)rmec_pid_step(&motor->speed_pid, 0, 0, 1, false);
    return RMEC_OK;
}

static rmec_status_t command(rmec_motor_t *motor, rmec_motor_mode_t mode, float target,
                                 float dt_s, float effort_limit, int16_t *output)
{
    *output = 0;
    if ((unsigned int)mode > RMEC_MOTOR_POSITION || !(motor->capabilities.modes & (1U << mode))) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    if (!motor->enabled || !motor->online) { return RMEC_ERROR_NOT_INITIALIZED; }
    if (!(target >= -32768.0f && target <= 32767.0f) || !isfinite(effort_limit) || !(effort_limit > 0) ||
        (mode != RMEC_MOTOR_EFFORT && !(dt_s > 0 && dt_s <= 0.05f))) {
        (void)rmec_motor_enable(motor, false);
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (!motor->mode_active || motor->last_mode != mode) {
        (void)rmec_pid_step(&motor->speed_pid, 0, 0, 1, false);
        motor->last_mode = mode;
        motor->mode_active = true;
    }
    if (effort_limit > motor->capabilities.effort_limit) { effort_limit = motor->capabilities.effort_limit; }
    const float command = mode == RMEC_MOTOR_EFFORT ? rmec_pid_clamp(target, effort_limit) :
        rmec_pid_step(&motor->speed_pid, target - motor->speed_rpm, dt_s, effort_limit, true);
    if (!(command >= -effort_limit && command <= effort_limit) ||
        (mode != RMEC_MOTOR_EFFORT && !motor->speed_pid.running)) {
        (void)rmec_motor_enable(motor, false);
        return RMEC_ERROR_INTERNAL;
    }
    *output = (int16_t)command;
    return RMEC_OK;
}

rmec_status_t rmec_motor_command(rmec_motor_t *motor, rmec_motor_mode_t mode, float target,
                                 float dt_s, float effort_limit, int16_t *output)
{
    if (mode == RMEC_MOTOR_POSITION) {
        *output = 0;
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    return command(motor, mode, target, dt_s, effort_limit, output);
}

rmec_status_t rmec_motor_configure_position(rmec_motor_t *motor, float kp, float max_rpm, float effort_limit)
{
    if (motor->enabled) { return RMEC_ERROR_BUSY; }
    if (!(motor->capabilities.modes & (1U << RMEC_MOTOR_SPEED))) { return RMEC_ERROR_NOT_SUPPORTED; }
    if (!isfinite(kp) || !(kp > 0) || !(max_rpm > 0 && max_rpm <= INT16_MAX) ||
        !(effort_limit >= 1 && effort_limit <= motor->capabilities.effort_limit)) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    motor->position_kp = kp;
    motor->position_max_rpm = max_rpm;
    motor->position_effort_limit = effort_limit;
    motor->position_zeroed = false;
    motor->capabilities.modes |= 1U << RMEC_MOTOR_POSITION;
    return RMEC_OK;
}

rmec_status_t rmec_motor_command_position(rmec_motor_t *motor, int64_t target_counts,
                                          float dt_s, float effort_limit, int16_t *output)
{
    *output = 0;
    if (!(motor->capabilities.modes & (1U << RMEC_MOTOR_POSITION))) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    if (!motor->enabled || !motor->online || !motor->position_valid || !motor->position_zeroed) {
        (void)rmec_motor_enable(motor, false);
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    /* Subtract in the unsigned domain after choosing direction, preserving
     * single-count differences near both signed extremes. */
    const bool reverse = target_counts < motor->position_counts;
    const uint64_t magnitude = reverse ? (uint64_t)motor->position_counts - (uint64_t)target_counts :
                                         (uint64_t)target_counts - (uint64_t)motor->position_counts;
    float speed = (float)magnitude * motor->position_kp;
    if (!isfinite(speed)) {
        (void)rmec_motor_enable(motor, false);
        return RMEC_ERROR_INTERNAL;
    }
    if (speed > motor->position_max_rpm) { speed = motor->position_max_rpm; }
    if (isfinite(effort_limit) && effort_limit > motor->position_effort_limit) {
        effort_limit = motor->position_effort_limit;
    }
    return command(motor, RMEC_MOTOR_POSITION, reverse ? -speed : speed, dt_s, effort_limit, output);
}
