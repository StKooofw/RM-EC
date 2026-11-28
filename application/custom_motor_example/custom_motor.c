#include "custom_motor.h"

rmec_status_t custom_motor_init(rmec_motor_t *motor, rmec_pid_t gains)
{
    const rmec_motor_capabilities_t caps = {
        .modes = (1U << RMEC_MOTOR_EFFORT) | (1U << RMEC_MOTOR_SPEED),
        .effort_unit = RMEC_MOTOR_VOLTAGE_COUNTS,
        .effort_limit = 1000,
        .counts_per_turn = 4096,
    };
    return rmec_motor_init(motor, caps, gains, 50U, 3U);
}

rmec_status_t custom_motor_step(rmec_motor_t *motor, uint32_t now_ms, float target_rpm,
                                float dt_s, custom_motor_pwm_t *pwm)
{
    int16_t effort = 0;
    rmec_motor_check_feedback(motor, now_ms, false);
    rmec_status_t status = rmec_motor_command(motor, RMEC_MOTOR_SPEED, target_rpm, dt_s, 1000, &effort);
    pwm->reverse = effort < 0;
    pwm->duty_permille = (uint16_t)(effort < 0 ? -effort : effort);
    return status;
}
