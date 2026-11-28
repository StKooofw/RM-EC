#include "dmmc02_i2c.h"
#include "dmmc02_platform.h"
#include "rmec_vl53l0x.h"

#ifdef RMEC_DMMC02_RTOS
#include "FreeRTOS.h"
#include "task.h"
#endif

enum { RUN = 1, NEAR, FAR, FINISH };
enum { WAITING, RUNNING, TARGET_READY, DONE };
enum { SINGLE_GROUP, CONTINUOUS_GROUP, FIRST_ROUND, NEAR_GROUP = 12, FAR_GROUP, RECOVERY_GROUP };
enum { ROUND_COUNT = 10, MAX_SAMPLES = 160 };

/* Commands are published by SWD. The diagnostic is the sole I2C2 owner. */
volatile struct {
    uint32_t command, stage, status, bus_init, device_init, samples, valid, invalid, errors;
    uint32_t fault_stop, fault_restart, recovery_init, recovery_stop, recovery_start;
    uint32_t final_stop, released, stack_words, elapsed_ms;
} dmmc02_vl53l0x_results;

volatile struct {
    uint32_t group, time_ms, status, mm, raw_status, valid;
} dmmc02_vl53l0x_samples[MAX_SAMPLES];

volatile struct {
    uint32_t start, stop, repeated_stop, stopped_read, before, after, valid, errors, quiet_ms;
} dmmc02_vl53l0x_cycles[ROUND_COUNT + 1];

static rmec_vl53l0x_t sensor = {
    .bus = &dmmc02_i2c2,
    .time = &dmmc02_platform_time,
};
static const rmec_i2c_config_t speed = { .scl_hz = 100000U };

static uint32_t now(void)
{
    return rmec_time_now_ms(&dmmc02_platform_time);
}

static void delay(uint32_t ms)
{
    rmec_delay_ms(&dmmc02_platform_time, ms);
}

static void sample(unsigned int group, bool single)
{
    rmec_vl53l0x_sample_t measurement = {0};
    const rmec_status_t status = single ? rmec_vl53l0x_read_single(&sensor, &measurement) :
                                         rmec_vl53l0x_read_continuous(&sensor, &measurement);
    const uint32_t index = dmmc02_vl53l0x_results.samples;
    if (index < MAX_SAMPLES) {
        dmmc02_vl53l0x_samples[index].group = group;
        dmmc02_vl53l0x_samples[index].time_ms = now();
        dmmc02_vl53l0x_samples[index].status = status;
        dmmc02_vl53l0x_samples[index].mm = measurement.distance_mm;
        dmmc02_vl53l0x_samples[index].raw_status = measurement.raw_status;
        dmmc02_vl53l0x_samples[index].valid = measurement.valid;
        ++dmmc02_vl53l0x_results.samples;
    }
    if (status != RMEC_OK) {
        ++dmmc02_vl53l0x_results.errors;
        dmmc02_vl53l0x_results.status = status;
    } else if (measurement.valid) {
        ++dmmc02_vl53l0x_results.valid;
    } else {
        ++dmmc02_vl53l0x_results.invalid;
    }
#ifdef RMEC_DMMC02_RTOS
    dmmc02_vl53l0x_results.stack_words = uxTaskGetStackHighWaterMark(NULL);
#endif
}

static void cycle(unsigned int index, unsigned int group, unsigned int count)
{
    const uint32_t valid = dmmc02_vl53l0x_results.valid;
    const uint32_t errors = dmmc02_vl53l0x_results.errors;
    dmmc02_vl53l0x_cycles[index].start = rmec_vl53l0x_start_continuous(&sensor);
    if (dmmc02_vl53l0x_cycles[index].start != RMEC_OK) {
        dmmc02_vl53l0x_results.status = dmmc02_vl53l0x_cycles[index].start;
        return;
    }
    for (unsigned int i = 0; i < count && dmmc02_vl53l0x_results.status == RMEC_OK; ++i) {
        sample(group, false);
    }
    dmmc02_vl53l0x_cycles[index].valid = dmmc02_vl53l0x_results.valid - valid;
    dmmc02_vl53l0x_cycles[index].errors = dmmc02_vl53l0x_results.errors - errors;
    dmmc02_vl53l0x_cycles[index].stop = rmec_vl53l0x_stop(&sensor);
    if (dmmc02_vl53l0x_cycles[index].stop != RMEC_OK) {
        dmmc02_vl53l0x_results.status = dmmc02_vl53l0x_cycles[index].stop;
        return;
    }
    dmmc02_vl53l0x_cycles[index].before = dmmc02_vl53l0x_results.samples;
    const uint32_t stopped_at = now();
    delay(100);
    rmec_vl53l0x_sample_t unused = {0};
    dmmc02_vl53l0x_cycles[index].stopped_read = rmec_vl53l0x_read_continuous(&sensor, &unused);
    dmmc02_vl53l0x_cycles[index].repeated_stop = rmec_vl53l0x_stop(&sensor);
    dmmc02_vl53l0x_cycles[index].after = dmmc02_vl53l0x_results.samples;
    dmmc02_vl53l0x_cycles[index].quiet_ms = now() - stopped_at;
}

static void test_recovery(void)
{
    if (rmec_vl53l0x_start_continuous(&sensor) != RMEC_OK ||
        rmec_i2c_deinit(&dmmc02_i2c2) != RMEC_OK) {
        dmmc02_vl53l0x_results.status = RMEC_ERROR_HARDWARE;
        return;
    }
    dmmc02_vl53l0x_results.fault_stop = rmec_vl53l0x_stop(&sensor);
    dmmc02_vl53l0x_results.fault_restart = rmec_vl53l0x_start_continuous(&sensor);
    dmmc02_vl53l0x_results.recovery_init = rmec_i2c_init(&dmmc02_i2c2, &speed);
    if (dmmc02_vl53l0x_results.recovery_init != RMEC_OK) {
        dmmc02_vl53l0x_results.status = dmmc02_vl53l0x_results.recovery_init;
        return;
    }
    dmmc02_vl53l0x_results.recovery_stop = rmec_vl53l0x_stop(&sensor);
    if (dmmc02_vl53l0x_results.recovery_stop != RMEC_OK) {
        dmmc02_vl53l0x_results.status = dmmc02_vl53l0x_results.recovery_stop;
        return;
    }
    dmmc02_vl53l0x_results.recovery_start = rmec_vl53l0x_start_continuous(&sensor);
    dmmc02_vl53l0x_results.status = dmmc02_vl53l0x_results.recovery_start;
    if (dmmc02_vl53l0x_results.status == RMEC_OK) {
        sample(RECOVERY_GROUP, false);
    }
    const rmec_status_t status = rmec_vl53l0x_stop(&sensor);
    if (dmmc02_vl53l0x_results.status == RMEC_OK) {
        dmmc02_vl53l0x_results.status = status;
    }
}

void dmmc02_vl53l0x_run(void)
{
    const uint32_t ready_at = now();
    while (dmmc02_vl53l0x_results.command != RUN) {
        if (now() - ready_at >= 600000U) {
            dmmc02_vl53l0x_results.stage = DONE;
            return;
        }
        delay(20);
    }
    dmmc02_vl53l0x_results.command = 0;
    dmmc02_vl53l0x_results.stage = RUNNING;
    const uint32_t start = now();
    const rmec_status_t initialized = rmec_i2c_init(&dmmc02_i2c2, &speed);
    dmmc02_vl53l0x_results.bus_init = initialized;
    dmmc02_vl53l0x_results.status = initialized;
    if (initialized == RMEC_OK) {
        const rmec_status_t configured = rmec_vl53l0x_init(&sensor, true);
        dmmc02_vl53l0x_results.device_init = configured;
        dmmc02_vl53l0x_results.status = configured;
        if (configured == RMEC_OK) {
            for (unsigned int i = 0; i < 8 && dmmc02_vl53l0x_results.status == RMEC_OK; ++i) {
                sample(SINGLE_GROUP, true);
            }
            for (unsigned int i = 0; i <= ROUND_COUNT && dmmc02_vl53l0x_results.status == RMEC_OK; ++i) {
                cycle(i, CONTINUOUS_GROUP + i, i == 0 ? 40U : 5U);
            }
            if (dmmc02_vl53l0x_results.status == RMEC_OK) {
                test_recovery();
            }
            bool near_done = false, far_done = false;
            const uint32_t target_start = now();
            dmmc02_vl53l0x_results.stage = TARGET_READY;
            while (dmmc02_vl53l0x_results.status == RMEC_OK && now() - target_start < 600000U) {
                const uint32_t command = dmmc02_vl53l0x_results.command;
                if (command == FINISH) {
                    break;
                }
                if ((command == NEAR && !near_done) || (command == FAR && !far_done)) {
                    const bool near = command == NEAR;
                    for (unsigned int i = 0; i < 20 && dmmc02_vl53l0x_results.status == RMEC_OK; ++i) {
                        sample(near ? NEAR_GROUP : FAR_GROUP, true);
                    }
                    near_done |= near;
                    far_done |= !near;
                }
                dmmc02_vl53l0x_results.command = 0;
                delay(20);
            }
            dmmc02_vl53l0x_results.final_stop = rmec_vl53l0x_stop(&sensor);
        }
        dmmc02_vl53l0x_results.released = rmec_i2c_deinit(&dmmc02_i2c2) == RMEC_OK;
    }
    dmmc02_vl53l0x_results.elapsed_ms = now() - start;
    dmmc02_vl53l0x_results.stage = DONE;
}

#ifdef RMEC_DMMC02_RTOS
static StaticTask_t validation_tcb;
static StackType_t validation_stack[384];

static void validation_task(void *argument)
{
    (void)argument;
    dmmc02_vl53l0x_run();
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

bool dmmc02_vl53l0x_create_task(void)
{
    return xTaskCreateStatic(validation_task, "VL53L0X", 384, NULL, 2,
                             validation_stack, &validation_tcb) != NULL;
}
#endif
