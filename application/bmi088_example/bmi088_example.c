#include "FreeRTOS.h"
#include "task.h"
#include "rmec_bmi088_port.h"

/* Debugger output. A halted snapshot with valid=true contains one complete pair. */
volatile struct {
    uint32_t timestamp_ms;
    uint32_t valid_samples;
    rmec_status_t status;
    bool valid;
    float accel_m_s2[3];
    float gyro_rad_s[3];
    rmec_imu_sample_t sample;
    uint32_t startup_attempts;
} rmec_bmi088_example_output = { .status = RMEC_ERROR_NOT_INITIALIZED };

#ifdef RMEC_BMI088_TIMING_WINDOW
volatile struct {
    uint32_t elapsed_ms, success, waiting, errors, max_gap_ms, expired, done;
} rmec_bmi088_window;
#endif

static StaticTask_t storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t stack[320];

static bool retryable_start(rmec_status_t status)
{
    return status == RMEC_ERROR_BUSY || status == RMEC_ERROR_NOT_INITIALIZED ||
           status == RMEC_ERROR_TIMEOUT || status == RMEC_ERROR_HARDWARE;
}

static void sample_task(void *argument)
{
    const rmec_bmi088_port_t *port = argument;
    const rmec_time_source_t *time = port->sensor.time;
    rmec_bmi088_device_t device = {0};
    rmec_imu_sample_t output = {0};
    rmec_status_t startup = rmec_bmi088_device_start(&device, port);
    rmec_bmi088_example_output.startup_attempts = 1U;
#ifdef RMEC_BMI088_TIMING_WINDOW
    const uint32_t start = rmec_time_now_ms(time);
#endif
    for (;;) {
        if (startup == RMEC_OK) { (void)rmec_bmi088_device_sample(&device, &output, 100U); }
        const uint32_t now = rmec_time_now_ms(time);
        if (startup != RMEC_OK) { rmec_imu_update(&output, port->mount, startup, now, 100U, NULL, NULL); }
#ifdef RMEC_BMI088_TIMING_WINDOW
        if (!rmec_bmi088_window.done) {
            rmec_bmi088_window.elapsed_ms = now - start;
            rmec_bmi088_window.success += output.state == RMEC_IMU_FRESH;
            rmec_bmi088_window.waiting += output.status == RMEC_ERROR_BUSY;
            rmec_bmi088_window.errors += output.state == RMEC_IMU_ERROR;
            rmec_bmi088_window.expired += output.expired;
            if (output.state == RMEC_IMU_FRESH && rmec_bmi088_window.success > 1U) {
                const uint32_t gap = now - rmec_bmi088_example_output.sample.completed_ms;
                if (gap > rmec_bmi088_window.max_gap_ms) { rmec_bmi088_window.max_gap_ms = gap; }
            }
            rmec_bmi088_window.done = rmec_bmi088_window.elapsed_ms >= 10000U;
        }
#endif
        rmec_bmi088_example_output.valid = false;
        rmec_bmi088_example_output.timestamp_ms = now;
        rmec_bmi088_example_output.status = output.status;
        rmec_bmi088_example_output.sample = output;
        if (output.state == RMEC_IMU_FRESH) {
            for (size_t axis = 0; axis < 3U; ++axis) {
                rmec_bmi088_example_output.accel_m_s2[axis] = output.accel_m_s2[axis];
                rmec_bmi088_example_output.gyro_rad_s[axis] = output.gyro_rad_s[axis];
            }
            rmec_bmi088_example_output.valid_samples = output.sequence;
            rmec_bmi088_example_output.valid = true;
        }
        if (startup == RMEC_OK) {
            rmec_delay_ms(time, 20U);
        } else if (retryable_start(startup)) {
            vTaskDelay(pdMS_TO_TICKS(100U));
            if (rmec_bmi088_example_output.startup_attempts != UINT32_MAX) {
                ++rmec_bmi088_example_output.startup_attempts;
            }
            startup = rmec_bmi088_device_start(&device, port);
        } else {
            vTaskDelay(pdMS_TO_TICKS(1000U));
        }
    }
}

bool rmec_bmi088_example_create_task(void)
{
    return xTaskCreateStatic(sample_task, "BMI088", 320U, (void *)&rmec_board_bmi088, 1U, stack, &storage) != NULL;
}
