#include "rmec_motor_dji.h"
#include <float.h>
#define CHECK(x) do { if (!(x)) { return __LINE__; } } while (0)
int main(void)
{
    rmec_motor_t left, right;
    int16_t out = 42;
    const rmec_pid_t gains = {.kp = 2};
    CHECK(rmec_motor_init(&left, rmec_motor_dji_capabilities(false, RMEC_DJI_C620), gains, 50, 2) == RMEC_OK);
    CHECK(rmec_motor_init(&right, rmec_motor_dji_capabilities(true, RMEC_DJI_C620), gains, 50, 2) == RMEC_OK);
    CHECK(right.capabilities.effort_unit == RMEC_MOTOR_VOLTAGE_COUNTS);
    CHECK(rmec_motor_dji_capabilities(false, RMEC_DJI_C610).effort_limit == 10000);
    CHECK(rmec_motor_enable(&left, true) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_motor_feedback(&left, 8190, 10, UINT32_MAX) == RMEC_OK);
    CHECK(rmec_motor_feedback(&left, 3, 10, 0) == RMEC_OK && left.position_counts == 5);
    CHECK(rmec_motor_feedback(&left, 8190, 10, 1) == RMEC_OK && left.position_counts == 0);
    CHECK(!right.online && rmec_motor_enable(&left, true) == RMEC_OK);
    CHECK(rmec_motor_command(&left, RMEC_MOTOR_POSITION, 1, .001f, 500, &out) == RMEC_ERROR_NOT_SUPPORTED && out == 0);
    CHECK(rmec_motor_command(&left, RMEC_MOTOR_SPEED, 100, .001f, 500, &out) == RMEC_OK && out == 180);
    CHECK(rmec_motor_command(&left, RMEC_MOTOR_EFFORT, -2000, 0, 500, &out) == RMEC_OK && out == -500);
    CHECK(rmec_motor_feedback(&left, 4094, 10, 2) == RMEC_OK && !left.position_valid);
    CHECK(rmec_motor_zero_position(&left) == RMEC_OK && left.position_valid);
    CHECK(rmec_motor_feedback(&left, 4095, 10, 5) == RMEC_OK && !left.position_valid && left.online);
    rmec_motor_check_feedback(&left, 55, false);
    CHECK(!left.online && !left.enabled && !left.speed_pid.running);
    CHECK(rmec_motor_feedback(&left, 17, 20, 56) == RMEC_OK && !left.position_valid);
    CHECK(rmec_motor_command(&left, RMEC_MOTOR_SPEED, 100, .001f, 500, &out) == RMEC_ERROR_NOT_INITIALIZED && out == 0);
    CHECK(rmec_motor_enable(&left, true) == RMEC_OK && rmec_motor_zero_position(&left) == RMEC_OK);
    CHECK(rmec_motor_feedback(&left, 18, 20, 57) == RMEC_OK && left.position_counts == 1);
    rmec_motor_check_feedback(&left, 57, true);
    CHECK(!left.online && !left.enabled && !left.position_valid);
    CHECK(rmec_motor_command_position(&right, 1, .001f, 100, &out) == RMEC_ERROR_NOT_SUPPORTED && out == 0);
    CHECK(rmec_motor_configure_position(&left, INFINITY, 20, 100) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_motor_configure_position(&left, 2, 20, 100) == RMEC_OK);
    CHECK(rmec_motor_feedback(&left, 18, 0, 58) == RMEC_OK);
    CHECK(rmec_motor_enable(&left, true) == RMEC_OK);
    CHECK(rmec_motor_command_position(&left, 100, .001f, 500, &out) == RMEC_ERROR_NOT_INITIALIZED && out == 0);
    CHECK(rmec_motor_zero_position(&left) == RMEC_OK && rmec_motor_enable(&left, true) == RMEC_OK);
    CHECK(rmec_motor_command_position(&left, 100, .001f, 500, &out) == RMEC_OK && out == 40);
    CHECK(rmec_motor_command_position(&left, -100, .001f, 12, &out) == RMEC_OK && out == -12);
    left.position_counts = INT64_MAX - 1;
    CHECK(rmec_motor_command_position(&left, INT64_MAX, .001f, 500, &out) == RMEC_OK && out == 4);
    CHECK(rmec_motor_command_position(&left, INT64_MIN, .001f, 500, &out) == RMEC_OK && out == -40);
    left.speed_pid.integral = 9;
    CHECK(rmec_motor_command(&left, RMEC_MOTOR_SPEED, 10, .001f, 500, &out) == RMEC_OK && out == 20);
    CHECK(rmec_motor_command_position(&left, INT64_MAX, .001f, 500, &out) == RMEC_OK);
    CHECK(rmec_motor_feedback(&left, 19, 0, 61) == RMEC_OK && !left.enabled && !left.position_zeroed);
    CHECK(rmec_motor_zero_position(&left) == RMEC_OK && rmec_motor_enable(&left, true) == RMEC_OK);
    CHECK(rmec_motor_command_position(&left, 1, .001f, INFINITY, &out) == RMEC_ERROR_INVALID_PARAM && out == 0);
    CHECK(!left.enabled && !left.speed_pid.running);
    CHECK(rmec_motor_enable(&left, true) == RMEC_OK);
    CHECK(rmec_motor_command(&left, RMEC_MOTOR_SPEED, NAN, .001f, 500, &out) == RMEC_ERROR_INVALID_PARAM && out == 0);
    CHECK(!left.enabled);
    rmec_pid_t pid = {.kp = 2, .integral = 1, .running = true};
    CHECK(rmec_pid_step(&pid, 1, INFINITY, 100, true) == 0 && !pid.running && pid.integral == 0);
    CHECK(rmec_pid_step(&pid, INFINITY, .001f, 100, true) == 0 && !pid.running);

    /* Rejecting the integral can overflow a previously finite P + I + D. */
    rmec_pid_t cancellation = {.kp = FLT_MAX * .75f, .ki = -FLT_MAX * .5f,
                               .kd = FLT_MAX * .5f, .running = true};
    CHECK(rmec_pid_step(&cancellation, 1, 1, FLT_MAX * .6f, true) == 0);
    CHECK(!cancellation.running && cancellation.unclamped_output == 0);

    /* A finite large position request can saturate, an overflow must disarm. */
    for (int sign = -1; sign <= 1; sign += 2) {
        rmec_motor_t motor;
        CHECK(rmec_motor_init(&motor, rmec_motor_dji_capabilities(false, RMEC_DJI_C620),
                              gains, 50, 2) == RMEC_OK);
        CHECK(rmec_motor_configure_position(&motor, FLT_MAX, 20, 100) == RMEC_OK);
        CHECK(rmec_motor_feedback(&motor, 0, 0, 0) == RMEC_OK);
        CHECK(rmec_motor_zero_position(&motor) == RMEC_OK);
        CHECK(rmec_motor_enable(&motor, true) == RMEC_OK);
        CHECK(rmec_motor_command_position(&motor, sign, .001f, 100, &out) == RMEC_OK && out == sign * 40);
        CHECK(rmec_motor_command_position(&motor, sign * 2, .001f, 100, &out) == RMEC_ERROR_INTERNAL);
        CHECK(out == 0 && !motor.enabled && !motor.mode_active && !motor.speed_pid.running);
        CHECK(rmec_motor_command_position(&motor, sign * 2, .001f, 100, &out) ==
              RMEC_ERROR_NOT_INITIALIZED && out == 0);
        CHECK(rmec_motor_command_position(&motor, sign, .001f, 100, &out) ==
              RMEC_ERROR_NOT_INITIALIZED && out == 0);
        CHECK(rmec_motor_enable(&motor, true) == RMEC_OK);
        CHECK(rmec_motor_command_position(&motor, sign, .001f, 100, &out) == RMEC_OK && out == sign * 40);
    }

    /* A non-finite integral must not become a finite full-scale command. */
    for (int sign = -1; sign <= 1; sign += 2) {
        rmec_motor_t motor;
        const rmec_pid_t extreme = {.ki = FLT_MAX};
        CHECK(rmec_motor_init(&motor, rmec_motor_dji_capabilities(false, RMEC_DJI_C620),
                              extreme, 50, 2) == RMEC_OK);
        CHECK(rmec_motor_feedback(&motor, 0, 0, 0) == RMEC_OK);
        CHECK(rmec_motor_enable(&motor, true) == RMEC_OK);
        CHECK(rmec_motor_command(&motor, RMEC_MOTOR_SPEED, sign * 1000, .01f, 200, &out) ==
              RMEC_ERROR_INTERNAL);
        CHECK(out == 0 && !motor.enabled && !motor.mode_active && !motor.speed_pid.running);
        CHECK(motor.speed_pid.integral == 0 && motor.speed_pid.previous_error == 0 &&
              motor.speed_pid.unclamped_output == 0);
        CHECK(rmec_motor_command(&motor, RMEC_MOTOR_SPEED, 0, .01f, 200, &out) ==
              RMEC_ERROR_NOT_INITIALIZED && out == 0);
        CHECK(rmec_motor_enable(&motor, true) == RMEC_OK);
        CHECK(rmec_motor_command(&motor, RMEC_MOTOR_SPEED, 0, .01f, 200, &out) == RMEC_OK && out == 0);
    }

    /* A lower power budget must also constrain the stored integral. */
    const rmec_pid_t pi = {.kp = 1, .ki = 100};
    for (int sign = -1; sign <= 1; sign += 2) {
        rmec_motor_t motor;
        CHECK(rmec_motor_init(&motor, rmec_motor_dji_capabilities(false, RMEC_DJI_C620), pi, 50, 2) == RMEC_OK);
        CHECK(rmec_motor_feedback(&motor, 0, 0, 0) == RMEC_OK);
        CHECK(rmec_motor_enable(&motor, true) == RMEC_OK);
        CHECK(rmec_motor_command(&motor, RMEC_MOTOR_SPEED, sign * 80, .01f, 200, &out) == RMEC_OK);
        CHECK(out == sign * 160);
        CHECK(rmec_motor_command(&motor, RMEC_MOTOR_SPEED, sign * 80, .01f, 20, &out) == RMEC_OK);
        CHECK(out == sign * 20);
        CHECK(rmec_motor_command(&motor, RMEC_MOTOR_SPEED, 0, .01f, 200, &out) == RMEC_OK);
        CHECK(out == sign * 20);

        /* An opposing error can unwind the old integral into the new range. */
        const rmec_pid_t reverse = {.kp = 1, .ki = 200};
        CHECK(rmec_motor_init(&motor, rmec_motor_dji_capabilities(false, RMEC_DJI_C620), reverse, 50, 2) == RMEC_OK);
        CHECK(rmec_motor_feedback(&motor, 0, 0, 0) == RMEC_OK);
        CHECK(rmec_motor_enable(&motor, true) == RMEC_OK);
        CHECK(rmec_motor_command(&motor, RMEC_MOTOR_SPEED, sign * 12.5f, .01f, 200, &out) == RMEC_OK);
        CHECK(rmec_motor_command(&motor, RMEC_MOTOR_SPEED, -sign * 15, .01f, 20, &out) == RMEC_OK);
        CHECK(out == -sign * 20);

        /* A rejected reversal must not keep driving in the old direction. */
        CHECK(rmec_motor_enable(&motor, false) == RMEC_OK);
        CHECK(rmec_motor_enable(&motor, true) == RMEC_OK);
        CHECK(rmec_motor_command(&motor, RMEC_MOTOR_SPEED, sign * 10, .01f, 200, &out) == RMEC_OK);
        CHECK(rmec_motor_command(&motor, RMEC_MOTOR_SPEED, -sign * 15, .01f, 20, &out) == RMEC_OK);
        CHECK(out == -sign * 15 && motor.speed_pid.integral == 0);

        CHECK(rmec_motor_command(&motor, RMEC_MOTOR_SPEED, sign * 10, .01f, 200, &out) == RMEC_OK);
        CHECK(rmec_motor_command(&motor, RMEC_MOTOR_SPEED, -sign * 30, .001f, 10, &out) == RMEC_OK);
        CHECK(motor.speed_pid.integral == sign * 10);
        CHECK(rmec_motor_command(&motor, RMEC_MOTOR_SPEED, -sign * 15, .001f, 10, &out) == RMEC_OK);
        CHECK(motor.speed_pid.integral == sign * 7);
    }
    /* A rejected angle must neither refresh the sample nor bypass its expiry. */
    CHECK(rmec_motor_feedback(&right, 23, 10, UINT32_MAX - 20U) == RMEC_OK);
    CHECK(rmec_motor_enable(&right, true) == RMEC_OK);
    CHECK(rmec_motor_command(&right, RMEC_MOTOR_SPEED, 30, .001f, 500, &out) == RMEC_OK);
    CHECK(rmec_motor_feedback(&right, 8192, 99, 28) == RMEC_ERROR_INVALID_PARAM);
    CHECK(right.online && right.enabled && right.speed_pid.running);
    CHECK(rmec_motor_feedback(&right, 8192, 99, 29) == RMEC_ERROR_INVALID_PARAM);
    CHECK(!right.online && !right.enabled && !right.speed_pid.running);
    CHECK(right.feedback_ms == UINT32_MAX - 20U && right.angle == 23 && right.speed_rpm == 10);
    CHECK(rmec_motor_feedback(&right, 24, 11, 30) == RMEC_OK);
    CHECK(rmec_motor_command(&right, RMEC_MOTOR_SPEED, 30, .001f, 500, &out) ==
          RMEC_ERROR_NOT_INITIALIZED && out == 0);
    CHECK(rmec_motor_enable(&right, true) == RMEC_OK);
    CHECK(rmec_motor_command(&right, RMEC_MOTOR_SPEED, 30, .001f, 500, &out) == RMEC_OK && out == 38);
    return 0;
}
