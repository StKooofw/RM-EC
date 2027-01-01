#include "FreeRTOS.h"
#include "task.h"
#include "rmec_bmi088_port.h"
#ifdef RMEC_WHEELED_ROBOT
#include "wheeled_imu.h"
#endif

/* Debugger output. A halted snapshot with valid=true contains one complete pair. */
typedef struct {
    uint32_t timestamp_ms;
    uint32_t valid_samples;
    rmec_status_t status;
    bool valid;
    float accel_m_s2[3];
    float gyro_rad_s[3];
    rmec_imu_sample_t sample;
    uint32_t startup_attempts, release_attempts;
    rmec_status_t last_release_status;
} bmi088_output_t;

volatile bmi088_output_t rmec_bmi088_example_output = { .status = RMEC_ERROR_NOT_INITIALIZED };

#ifdef RMEC_SPI2_DMA_BENCH
/* The debugger requests one publication and waits for the task to clear the flag.
 * Keep the copy stable until the next request, including failed publications. */
volatile uint32_t rmec_bmi088_capture_request;
volatile bmi088_output_t rmec_bmi088_capture;
#endif

#if !defined(RMEC_WHEELED_ROBOT) || defined(RMEC_BMI088_TIMING_WINDOW)
volatile struct {
    uint32_t elapsed_ms, success, waiting, errors, max_gap_ms, expired, done;
} rmec_bmi088_window;
#endif

static StaticTask_t storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t stack[320];

enum { SAMPLE_PERIOD_MS = 20U, RETRY_MS = 100U, MAX_AGE_MS = 100U, ERROR_LIMIT = 3U };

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
    unsigned int errors = 0U;
    uint32_t first_error_ms = 0U;
#if !defined(RMEC_WHEELED_ROBOT) || defined(RMEC_BMI088_TIMING_WINDOW)
    const uint32_t start = rmec_time_now_ms(time);
    uint32_t last_fresh_ms = 0U;
#endif
    for (;;) {
        const rmec_status_t sampled = startup == RMEC_OK
            ? rmec_bmi088_device_sample(&device, &output, MAX_AGE_MS) : startup;
        const uint32_t now = rmec_time_now_ms(time);
        if (startup == RMEC_OK) {
            if (sampled == RMEC_OK) {
                errors = 0U;
            } else if (sampled == RMEC_ERROR_BUSY) {
                /* Pending data alone is normal. An earlier error followed
                 * by a full window without progress also requires recovery. */
                if (errors != 0U && now - first_error_ms >= MAX_AGE_MS) {
                    startup = RMEC_ERROR_TIMEOUT;
                }
            } else {
                if (errors++ == 0U) { first_error_ms = now; }
                if (errors >= ERROR_LIMIT || now - first_error_ms >= MAX_AGE_MS ||
                    !retryable_start(sampled)) {
                    startup = sampled;
                }
            }
        }
        if (startup != RMEC_OK) {
            /* Keep the publication number but discard data and freshness
             * from the previous ownership period. */
            output = (rmec_imu_sample_t){.sequence = output.sequence};
            rmec_imu_update(&output, port->mount, startup, now, MAX_AGE_MS, NULL, NULL);
        }
#if !defined(RMEC_WHEELED_ROBOT) || defined(RMEC_BMI088_TIMING_WINDOW)
        if (!rmec_bmi088_window.done) {
            rmec_bmi088_window.elapsed_ms = now - start;
            rmec_bmi088_window.success += output.state == RMEC_IMU_FRESH;
            rmec_bmi088_window.waiting += output.status == RMEC_ERROR_BUSY;
            rmec_bmi088_window.errors += output.state == RMEC_IMU_ERROR;
            rmec_bmi088_window.expired += output.expired;
            if (output.state == RMEC_IMU_FRESH) {
                /* Recovery clears the public sample, not the window's last success. */
                if (rmec_bmi088_window.success > 1U) {
                    const uint32_t gap = output.completed_ms - last_fresh_ms;
                    if (gap > rmec_bmi088_window.max_gap_ms) { rmec_bmi088_window.max_gap_ms = gap; }
                }
                last_fresh_ms = output.completed_ms;
            }
            rmec_bmi088_window.done = rmec_bmi088_window.elapsed_ms >= 10000U;
        }
#endif
        rmec_bmi088_example_output.valid = false;
        rmec_bmi088_example_output.timestamp_ms = now;
        rmec_bmi088_example_output.status = output.status;
        rmec_bmi088_example_output.sample = output;
#ifdef RMEC_WHEELED_ROBOT
        rmec_wheeled_imu_publish(&output);
#endif
        if (output.state == RMEC_IMU_FRESH) {
            for (size_t axis = 0; axis < 3U; ++axis) {
                rmec_bmi088_example_output.accel_m_s2[axis] = output.accel_m_s2[axis];
                rmec_bmi088_example_output.gyro_rad_s[axis] = output.gyro_rad_s[axis];
            }
            rmec_bmi088_example_output.valid_samples = output.sequence;
            rmec_bmi088_example_output.valid = true;
        }
#ifdef RMEC_SPI2_DMA_BENCH
        if (rmec_bmi088_capture_request != 0U) {
            rmec_bmi088_capture = rmec_bmi088_example_output;
            rmec_bmi088_capture_request = 0U;
        }
#endif
        if (startup == RMEC_OK) {
            rmec_delay_ms(time, SAMPLE_PERIOD_MS);
            continue;
        }
        const bool restart = retryable_start(startup);
        if (!restart && device.port == NULL) {
            vTaskDelay(pdMS_TO_TICKS(1000U));
            continue;
        }
        vTaskDelay(pdMS_TO_TICKS(RETRY_MS));
        if (device.port != NULL) {
            if (rmec_bmi088_example_output.release_attempts != UINT32_MAX) {
                ++rmec_bmi088_example_output.release_attempts;
            }
            rmec_bmi088_example_output.last_release_status = rmec_bmi088_device_stop(&device);
        }
        if (restart && device.port == NULL) {
            if (rmec_bmi088_example_output.startup_attempts != UINT32_MAX) {
                ++rmec_bmi088_example_output.startup_attempts;
            }
            startup = rmec_bmi088_device_start(&device, port);
            errors = 0U;
        }
    }
}

bool rmec_bmi088_example_create_task(void)
{
    static TaskHandle_t task;
    if (xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED || task != NULL) {
        return false;
    }
    task = xTaskCreateStatic(sample_task, "BMI088", 320U, (void *)&rmec_board_bmi088, 1U,
                             stack, &storage);
    return task != NULL;
}
