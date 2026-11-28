#ifndef RMEC_M3508_BENCH_H
#define RMEC_M3508_BENCH_H
#include "rmec_motor_dji.h"

enum { BENCH_WAIT, BENCH_RUN, BENCH_STOP };
enum { BENCH_NONE, BENCH_TIME, BENCH_FEEDBACK, BENCH_SPEED, BENCH_DIRECTION, BENCH_CAN, BENCH_TRAVEL, BENCH_ARRIVED };
enum { BENCH_DURATION_MS = 1000, BENCH_CURRENT_LIMIT = 2000, BENCH_FEEDBACK_MS = 20 };
#define BENCH_RATIO (3591.0f / 187.0f)
#ifdef RMEC_M3508_POSITION
#define BENCH_OUTPUT_RPM 12.0f
#define BENCH_OVERSPEED_RPM 230
enum { BENCH_TARGET_COUNTS = 4096, BENCH_POSITION_TOL = 256, BENCH_MAX_TRAVEL = 6144 };
#elif defined(RMEC_M3508_12RPM)
#define BENCH_OUTPUT_RPM 12.0f
#define BENCH_OVERSPEED_RPM 288
#else
#define BENCH_OUTPUT_RPM 4.0f
#define BENCH_OVERSPEED_RPM 115
#endif
#define BENCH_ARM_WORD UINT32_C(0x4d333530)

typedef struct {
    uint32_t state, reason, started;
    rmec_motor_t motor;
#ifdef RMEC_M3508_POSITION
    uint32_t hold_start;
    bool holding, coasting;
#endif
} rmec_m3508_bench_t;

static inline void rmec_m3508_step(rmec_m3508_bench_t *bench, uint32_t now, bool arm,
                                   bool stationary, bool transport_failed, float dt, int16_t *output)
{
    *output = 0;
    rmec_motor_check_feedback(&bench->motor, now, transport_failed);
    if (bench->state == BENCH_WAIT && arm) {
        if (!transport_failed && stationary &&
#ifdef RMEC_M3508_POSITION
            rmec_motor_zero_position(&bench->motor) == RMEC_OK &&
#endif
            rmec_motor_enable(&bench->motor, true) == RMEC_OK) {
            bench->state = BENCH_RUN;
            bench->started = now;
        } else {
            bench->reason = transport_failed ? BENCH_CAN : BENCH_FEEDBACK;
        }
    }
    if (bench->state == BENCH_RUN) {
        if (transport_failed) { bench->reason = BENCH_CAN; }
        else if (!bench->motor.online || !bench->motor.enabled) { bench->reason = BENCH_FEEDBACK; }
        else if (bench->motor.speed_rpm > BENCH_OVERSPEED_RPM) { bench->reason = BENCH_SPEED; }
        else if (bench->motor.speed_rpm < -8) { bench->reason = BENCH_DIRECTION; }
        else if (now - bench->started >= BENCH_DURATION_MS) { bench->reason = BENCH_TIME; }
#ifdef RMEC_M3508_POSITION
        else if (!bench->motor.position_valid) { bench->reason = BENCH_FEEDBACK; }
        else if (bench->motor.position_counts >= BENCH_MAX_TRAVEL || bench->motor.position_counts < -256) {
            bench->reason = BENCH_TRAVEL;
        } else if (bench->coasting || bench->motor.position_counts >= BENCH_TARGET_COUNTS - BENCH_POSITION_TOL) {
            bench->coasting = true;
            if (bench->motor.position_counts <= BENCH_TARGET_COUNTS + BENCH_POSITION_TOL &&
                bench->motor.position_counts >= BENCH_TARGET_COUNTS - BENCH_POSITION_TOL &&
                bench->motor.speed_rpm == 0) {
                if (!bench->holding) { bench->hold_start = now; bench->holding = true; }
                if (now - bench->hold_start >= 100U) { bench->reason = BENCH_ARRIVED; }
            } else { bench->holding = false; }
        } else if (rmec_motor_command_position(&bench->motor, BENCH_TARGET_COUNTS, dt,
                                                BENCH_CURRENT_LIMIT, output) != RMEC_OK) {
            bench->reason = BENCH_FEEDBACK;
        }
#else
        else if (rmec_motor_command(&bench->motor, RMEC_MOTOR_SPEED, BENCH_OUTPUT_RPM * BENCH_RATIO,
                                    dt, BENCH_CURRENT_LIMIT, output) != RMEC_OK) { bench->reason = BENCH_FEEDBACK; }
#endif
    }
    if (bench->reason != BENCH_NONE) {
        bench->state = BENCH_STOP;
        (void)rmec_motor_enable(&bench->motor, false);
        *output = 0;
    }
    if (*output < 0) { *output = 0; }
}
#endif
