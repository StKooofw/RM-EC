#include "rmec_m3508_bench.h"
#define CHECK(c) do { if (!(c)) { return __LINE__; } } while (0)
int main(void)
{
    rmec_m3508_bench_t bench = {0};
    CHECK(rmec_motor_init(&bench.motor, rmec_motor_dji_capabilities(false, RMEC_DJI_C620),
        (rmec_pid_t){.kp=30}, BENCH_FEEDBACK_MS, 3) == RMEC_OK);
    int16_t out;
    uint32_t start = UINT32_MAX - 10;
    CHECK(rmec_motor_feedback(&bench.motor, 0, 0, start) == RMEC_OK);
    rmec_m3508_step(&bench, start, false, true, false, .005f, &out);
    CHECK(bench.state == BENCH_WAIT && out == 0);
    rmec_m3508_step(&bench, start, true, true, false, .005f, &out);
    CHECK(bench.state == BENCH_RUN && out == BENCH_CURRENT_LIMIT);
    bench.motor.feedback_ms = start + 1000;
    rmec_m3508_step(&bench, start + 1000, false, true, false, .005f, &out);
    CHECK(bench.state == BENCH_STOP && bench.reason == BENCH_TIME && out == 0);
    rmec_m3508_step(&bench, start + 1001, true, true, false, .005f, &out);
    CHECK(bench.state == BENCH_STOP && out == 0);
    bench.state = BENCH_WAIT;
    bench.reason = BENCH_NONE;
    rmec_m3508_step(&bench, start + 1001, true, false, false, .005f, &out);
    CHECK(bench.state == BENCH_STOP && out == 0);
    const int16_t speeds[] = {-9, BENCH_OVERSPEED_RPM + 1, 0, 0};
    const uint32_t reasons[] = {BENCH_DIRECTION, BENCH_SPEED, BENCH_FEEDBACK, BENCH_CAN};
    for (unsigned int i = 0; i < 4; ++i) {
        bench.state = BENCH_WAIT;
        bench.reason = BENCH_NONE;
        CHECK(rmec_motor_feedback(&bench.motor, 0, 0, 100) == RMEC_OK);
        rmec_m3508_step(&bench, 100, true, true, false, .005f, &out);
        CHECK(bench.state == BENCH_RUN);
        if (i != 2) { CHECK(rmec_motor_feedback(&bench.motor, 0, speeds[i], 119) == RMEC_OK); }
        rmec_m3508_step(&bench, 120, false, false, i == 3, .005f, &out);
        CHECK(bench.state == BENCH_STOP && bench.reason == reasons[i] && out == 0);
    }

    /* Force saturation using a synthetic gain at the 4 RPM target. */
    bench = (rmec_m3508_bench_t){0};
    CHECK(rmec_motor_init(&bench.motor, rmec_motor_dji_capabilities(false, RMEC_DJI_C620),
        (rmec_pid_t){.kp = 30, .ki = 4}, BENCH_FEEDBACK_MS, 3) == RMEC_OK);
    for (uint32_t now = 0; now < 100; now += 5) {
        CHECK(rmec_motor_feedback(&bench.motor, 0, 0, now) == RMEC_OK);
        rmec_m3508_step(&bench, now, now == 0, true, false, .005f, &out);
        CHECK(out == BENCH_CURRENT_LIMIT && bench.motor.speed_pid.running);
        CHECK(bench.motor.speed_pid.unclamped_output > BENCH_CURRENT_LIMIT);
        CHECK(bench.motor.speed_pid.integral == 0);
    }
    /* Synthetic speed rise removes the saturation without changing the limit. */
    CHECK(rmec_motor_feedback(&bench.motor, 1, (int16_t)(BENCH_OUTPUT_RPM * BENCH_RATIO) - 6, 100) == RMEC_OK);
    rmec_m3508_step(&bench, 100, false, false, false, .005f, &out);
    CHECK(out > 0 && out < BENCH_CURRENT_LIMIT && bench.motor.speed_pid.integral > 0);
    CHECK(bench.motor.speed_pid.unclamped_output < BENCH_CURRENT_LIMIT);
    CHECK(rmec_motor_feedback(&bench.motor, 2, (int16_t)(BENCH_OUTPUT_RPM * BENCH_RATIO) + 15, 105) == RMEC_OK);
    rmec_m3508_step(&bench, 105, false, false, false, .005f, &out);
    CHECK(out == 0 && bench.motor.speed_pid.running && bench.motor.speed_pid.unclamped_output < 0);
    rmec_m3508_step(&bench, 125, false, false, false, .005f, &out);
    CHECK(out == 0 && bench.reason == BENCH_FEEDBACK && !bench.motor.speed_pid.running);
    CHECK(bench.motor.speed_pid.integral == 0 && bench.motor.speed_pid.unclamped_output == 0);

    rmec_pid_t exact_limit = {.kp = 1};
    CHECK(rmec_pid_step(&exact_limit, 500, .005f, 500, true) == 500);
    CHECK(exact_limit.running && exact_limit.unclamped_output == 500);
    CHECK(rmec_pid_step(&exact_limit, 500, .005f, 500, false) == 0);
    CHECK(!exact_limit.running && exact_limit.unclamped_output == 0);
    return 0;
}
