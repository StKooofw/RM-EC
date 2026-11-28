#include "rmec_m3508_bench.h"
#include "FreeRTOS.h"
#include "task.h"
#include "stm32f4xx_hal.h"

extern const rmec_can_port_t rmec_bench_can;
static StaticTask_t task;
_Alignas(portBYTE_ALIGNMENT) static StackType_t stack[320];
static rmec_m3508_bench_t bench;
volatile uint32_t rmec_m3508_arm;
volatile struct {
    uint32_t start_status, state, reason, stationary_ms, feedback_count, zero_queued, tx_errors;
    uint32_t stopped_ms, ended_ms, rows;
} rmec_m3508_result;
volatile struct {
    uint32_t ms;
    int16_t rpm, current, command;
    uint16_t angle;
    uint8_t state, fresh, temp;
    uint8_t reason;
    float pid_demand;
    bool pid_valid, demand_outside_limits, command_at_upper_limit, command_at_lower_limit;
#ifdef RMEC_M3508_POSITION
    int32_t counts;
    uint8_t position_valid;
#endif
} rmec_m3508_samples[320];

#ifdef RMEC_M3508_DROP
/* Watchable timestamps and counters. The receive loop continues during injection. */
volatile struct {
    uint32_t last_control_ms, mask_ms, timeout_ms, first_stop_zero_ms;
    uint32_t resumed_ms, masked_frames, fresh_after_resume, enabled_after_resume;
    int32_t speed_at_mask;
} rmec_m3508_drop;
#endif

static void run(void *arg)
{
    (void)arg;
    const rmec_pid_t gains = {.kp = 7.0f, .ki = 4.0f};
    if (rmec_motor_init(&bench.motor, rmec_motor_dji_capabilities(false, RMEC_DJI_C620),
                        gains, BENCH_FEEDBACK_MS, 3U) != RMEC_OK) { return; }
#ifdef RMEC_M3508_POSITION
    if (rmec_motor_configure_position(&bench.motor, 0.09f, 200.0f, BENCH_CURRENT_LIMIT) != RMEC_OK) { return; }
#endif
    rmec_m3508_result.start_status = rmec_bench_can.start(false);
    uint32_t previous = HAL_GetTick(), stationary_since = previous, last_log = previous;
    uint32_t last_feedback = previous;
    bool stationary = false;
    rmec_dji_feedback_t sample = {0};
    for (;;) {
        const uint32_t now = HAL_GetTick();
        bool fault = rmec_m3508_result.start_status != RMEC_OK || now - previous >= BENCH_FEEDBACK_MS;
        bool received = false;
        if ((CAN1->RF0R & CAN_RF0R_FOVR0) != 0U) {
            CAN1->RF0R = CAN_RF0R_FOVR0;
            fault = true;
        }
        if (!fault) {
            for (unsigned int i = 0; i < 16U; ++i) {
                rmec_can_frame_t frame;
                const rmec_status_t status = rmec_bench_can.receive(&frame);
                if (status == RMEC_ERROR_BUSY) { break; }
                if (status != RMEC_OK || !rmec_dji_feedback(&frame, 1, &sample)) { fault = true; break; }
#ifdef RMEC_M3508_DROP
                if (bench.state == BENCH_RUN && !rmec_m3508_drop.mask_ms && now - bench.started >= 700U) {
                    rmec_m3508_drop.mask_ms = now;
                    rmec_m3508_drop.speed_at_mask = sample.rpm;
                    rmec_m3508_drop.last_control_ms = bench.motor.feedback_ms;
                }
                if (rmec_m3508_drop.mask_ms && now - rmec_m3508_drop.mask_ms < 60U) {
                    ++rmec_m3508_drop.masked_frames;
                } else {
#endif
                (void)rmec_motor_feedback(&bench.motor, sample.angle, sample.rpm, now);
#ifdef RMEC_M3508_DROP
                    if (rmec_m3508_drop.mask_ms) {
                        if (!rmec_m3508_drop.resumed_ms) { rmec_m3508_drop.resumed_ms = now; }
                        rmec_m3508_drop.fresh_after_resume += bench.motor.online;
                        rmec_m3508_drop.enabled_after_resume |= bench.motor.enabled;
                    }
                }
                if (bench.state == BENCH_RUN && (sample.rpm > BENCH_OVERSPEED_RPM || sample.rpm < -8)) {
                    bench.reason = sample.rpm > BENCH_OVERSPEED_RPM ? BENCH_SPEED : BENCH_DIRECTION;
                    break;
                }
#endif
                if (sample.rpm != 0 || now - last_feedback >= BENCH_FEEDBACK_MS || !stationary) {
                    stationary_since = now;
                }
                stationary = sample.rpm == 0;
                last_feedback = now;
                received = true;
                ++rmec_m3508_result.feedback_count;
            }
        }
        if (fault || now - last_feedback >= BENCH_FEEDBACK_MS) { stationary = false; }
        rmec_m3508_result.stationary_ms = stationary ? now - stationary_since : 0;
#ifdef RMEC_M3508_DROP
        fault |= bench.state == BENCH_RUN && now - last_feedback >= BENCH_FEEDBACK_MS;
#endif
        const bool arm = rmec_m3508_arm == BENCH_ARM_WORD;
        rmec_m3508_arm = 0;
        const uint32_t old_state = bench.state;
        int16_t command;
        rmec_m3508_step(&bench, now, arm, rmec_m3508_result.stationary_ms >= 250U, fault,
                        (now - previous) * .001f, &command);
#ifdef RMEC_M3508_DROP
        if (old_state == BENCH_RUN && bench.reason == BENCH_FEEDBACK && rmec_m3508_drop.mask_ms &&
            !fault && now - last_feedback < BENCH_FEEDBACK_MS && !bench.motor.online) {
            rmec_m3508_drop.timeout_ms = now;
        }
#endif
        previous = now;
        if (old_state == BENCH_RUN && bench.state == BENCH_STOP) {
            rmec_bench_can.cancel_tx();
            rmec_m3508_result.ended_ms = now;
            stationary_since = now;
        }
        if (bench.state != BENCH_WAIT && rmec_m3508_result.start_status == RMEC_OK) {
            const int16_t currents[] = {command, 0, 0, 0};
            const rmec_can_frame_t frame = rmec_dji_command(currents);
            const rmec_status_t result = rmec_bench_can.send(&frame);
            if (result == RMEC_OK && command == 0) {
                ++rmec_m3508_result.zero_queued;
#ifdef RMEC_M3508_DROP
                if (bench.state == BENCH_STOP && !rmec_m3508_drop.first_stop_zero_ms) {
                    rmec_m3508_drop.first_stop_zero_ms = HAL_GetTick();
                }
#endif
            }
            if (result != RMEC_OK) {
                ++rmec_m3508_result.tx_errors;
                if (bench.state == BENCH_RUN) {
                    rmec_bench_can.cancel_tx();
                    rmec_m3508_step(&bench, now, false, false, true, 0, &command);
                    rmec_m3508_result.ended_ms = now;
                    stationary_since = now;
                }
            }
        }
        if (bench.state == BENCH_STOP && received && stationary && now - stationary_since >= 300U &&
            rmec_m3508_result.zero_queued && !rmec_m3508_result.stopped_ms) {
            rmec_m3508_result.stopped_ms = now;
        }
        if (bench.state != BENCH_WAIT && now - last_log >= 10U && rmec_m3508_result.rows < 320U) {
            const uint32_t index = rmec_m3508_result.rows;
            rmec_m3508_samples[index].ms = now;
            rmec_m3508_samples[index].rpm = sample.rpm;
            rmec_m3508_samples[index].current = sample.current;
            rmec_m3508_samples[index].command = command;
            rmec_m3508_samples[index].angle = sample.angle;
            rmec_m3508_samples[index].state = (uint8_t)bench.state;
            rmec_m3508_samples[index].fresh = now - last_feedback < BENCH_FEEDBACK_MS && rmec_m3508_result.feedback_count != 0U;
            rmec_m3508_samples[index].temp = sample.temperature;
            rmec_m3508_samples[index].reason = (uint8_t)bench.reason;
            const rmec_pid_t *pid = &bench.motor.speed_pid;
            rmec_m3508_samples[index].pid_demand = pid->unclamped_output;
            rmec_m3508_samples[index].pid_valid = pid->running;
            rmec_m3508_samples[index].demand_outside_limits =
                pid->running && (pid->unclamped_output < 0.0f || pid->unclamped_output > BENCH_CURRENT_LIMIT);
            rmec_m3508_samples[index].command_at_upper_limit = command == BENCH_CURRENT_LIMIT;
            rmec_m3508_samples[index].command_at_lower_limit = pid->running && command == 0;
#ifdef RMEC_M3508_POSITION
            rmec_m3508_samples[index].counts = (int32_t)bench.motor.position_counts;
            rmec_m3508_samples[index].position_valid = bench.motor.position_valid;
#endif
            ++rmec_m3508_result.rows;
            last_log = now;
        }
        rmec_m3508_result.state = bench.state;
        rmec_m3508_result.reason = bench.reason;
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

bool rmec_can_internal_create(void)
{
    return xTaskCreateStatic(run, "C620 one-shot", 320, NULL, 1, stack, &task) != NULL;
}
