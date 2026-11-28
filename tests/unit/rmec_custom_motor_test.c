#include "custom_motor.h"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)

int main(void)
{
    rmec_motor_t motor;
    custom_motor_pwm_t pwm;
    const rmec_pid_t gains = {.kp = 10};
    CHECK(custom_motor_init(&motor, gains) == RMEC_OK);
    CHECK(rmec_motor_feedback(&motor, 4094, 10, 100) == RMEC_OK);
    CHECK(rmec_motor_enable(&motor, true) == RMEC_OK);
    CHECK(custom_motor_step(&motor, 100, 15, 0.001f, &pwm) == RMEC_OK);
    CHECK(!pwm.reverse && pwm.duty_permille == 50);
    CHECK(rmec_motor_feedback(&motor, 1, 12, 101) == RMEC_OK);
    CHECK(motor.position_counts == 3);
    CHECK(custom_motor_step(&motor, 101, -200, 0.001f, &pwm) == RMEC_OK);
    CHECK(pwm.reverse && pwm.duty_permille == 1000);
    CHECK(custom_motor_step(&motor, 151, 15, 0.001f, &pwm) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(pwm.duty_permille == 0 && !motor.enabled);
    CHECK(rmec_motor_feedback(&motor, 5, 0, 152) == RMEC_OK);
    CHECK(custom_motor_step(&motor, 152, 15, 0.001f, &pwm) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(pwm.duty_permille == 0);
    return 0;
}
