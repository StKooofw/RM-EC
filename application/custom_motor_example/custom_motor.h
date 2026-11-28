#ifndef RMEC_CUSTOM_MOTOR_EXAMPLE_H
#define RMEC_CUSTOM_MOTOR_EXAMPLE_H

#include "rmec_motor.h"

/* Example encoder/PWM drive: the board supplies shaft angle (4096 counts/rev)
 * and measured shaft RPM. The output is signed PWM duty in thousandths. */
typedef struct {
    bool reverse;
    uint16_t duty_permille;
} custom_motor_pwm_t;

rmec_status_t custom_motor_init(rmec_motor_t *motor, rmec_pid_t gains);

/* Supply each new measurement with rmec_motor_feedback(), then explicitly enable.
 * Call this on every control tick, even when no encoder update arrived. The
 * caller applies the returned PWM magnitude and direction, including zero. */
rmec_status_t custom_motor_step(rmec_motor_t *motor, uint32_t now_ms, float target_rpm,
                                float dt_s, custom_motor_pwm_t *pwm);

#endif
