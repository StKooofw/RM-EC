#include "rmec_m3508_bench.h"
#define CHECK(x) do { if (!(x)) { return __LINE__; } } while (0)
int main(void)
{
    rmec_m3508_bench_t b = {0};
    CHECK(rmec_motor_init(&b.motor, rmec_motor_dji_capabilities(false, RMEC_DJI_C620),
                          (rmec_pid_t){.kp = 7, .ki = 4}, 20, 3) == RMEC_OK);
    CHECK(rmec_motor_configure_position(&b.motor, .09f, 200, BENCH_CURRENT_LIMIT) == RMEC_OK);
    CHECK(rmec_motor_feedback(&b.motor, 5000, 0, 1) == RMEC_OK);
    int16_t output;
    rmec_m3508_step(&b, 1, true, true, false, .001f, &output);
    CHECK(b.state == BENCH_RUN && b.motor.position_zeroed && output > 0 && output <= BENCH_CURRENT_LIMIT);
    for (uint32_t now = 2; now < 12; ++now) {
        CHECK(rmec_motor_feedback(&b.motor, (uint16_t)((5000 + (now - 1) * 400) % 8192), 0, now) == RMEC_OK);
        rmec_m3508_step(&b, now, false, false, false, .001f, &output);
        CHECK(output >= 0);
    }
    CHECK(b.motor.position_counts == 4000 && b.coasting && output == 0);
    for (uint32_t now = 12; now <= 111; ++now) {
        CHECK(rmec_motor_feedback(&b.motor, 808, 0, now) == RMEC_OK);
        rmec_m3508_step(&b, now, false, false, false, .001f, &output);
        CHECK(output == 0);
    }
    CHECK(b.state == BENCH_STOP && b.reason == BENCH_ARRIVED);
    rmec_m3508_step(&b, 112, true, true, false, .001f, &output);
    CHECK(b.state == BENCH_STOP && output == 0);
    return 0;
}
