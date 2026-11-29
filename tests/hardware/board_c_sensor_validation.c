#include "board_c_io.h"
#include "bmi088_validation.h"
#include "board_c_diagnostics.h"
#include "board_c_i2c.h"
#include "board_c_spi.h"
#include "rmec_ist8310.h"
#include "FreeRTOS.h"
#include "task.h"

extern const rmec_time_source_t board_c_platform_time;

volatile struct {
    uint32_t phase, key_high, uart, init, samples, busy, errors, nack, nack_reason, recovery, released;
    int32_t x, y, z;
} board_c_sensor_result;
static StaticTask_t task_storage;
static StackType_t stack[384];

static void sample_ist8310(unsigned int attempts)
{
    for (unsigned int attempt = 0; attempt < attempts; ++attempt) {
        rmec_ist8310_sample_t sample;
        const rmec_status_t status = rmec_ist8310_read(&board_c_i2c3, &sample);
        if (status == RMEC_OK) {
            ++board_c_sensor_result.samples;
            board_c_sensor_result.x = sample.x;
            board_c_sensor_result.y = sample.y;
            board_c_sensor_result.z = sample.z;
        } else if (status == RMEC_ERROR_BUSY) {
            ++board_c_sensor_result.busy;
        } else {
            ++board_c_sensor_result.errors;
        }
        rmec_delay_ms(&board_c_platform_time, 20U);
    }
}

static void run_ist8310(void)
{
    const rmec_i2c_config_t speed = { .scl_hz = 400000U };
    board_c_ist8310_reset(&board_c_platform_time);
    rmec_status_t status = rmec_i2c_init(&board_c_i2c3, &speed);
    board_c_sensor_result.init = status;
    if (status != RMEC_OK) {
        return;
    }
    status = rmec_ist8310_init(&board_c_i2c3, &board_c_platform_time);
    board_c_sensor_result.init = status;
    if (status == RMEC_OK) {
        sample_ist8310(24U);
        uint8_t value;
        rmec_i2c_result_t transaction;
        board_c_sensor_result.nack =
            rmec_i2c_transfer(&board_c_i2c3, 0x0FU, NULL, 0U, &value, 1U, 10U, &transaction);
        board_c_sensor_result.nack_reason = transaction.reason;
        board_c_sensor_result.recovery = rmec_ist8310_read_id(&board_c_i2c3, &value, 10U, &transaction);
        if (board_c_sensor_result.recovery == RMEC_OK && value != RMEC_IST8310_WHO_AM_I) {
            board_c_sensor_result.recovery = RMEC_ERROR_HARDWARE;
        }
        sample_ist8310(24U);
    }
    board_c_sensor_result.released = rmec_i2c_deinit(&board_c_i2c3);
}

/* This task owns all three TIM5 channels for the duration of the indication. */
volatile rmec_status_t board_c_blue_led_status;
volatile rmec_status_t board_c_rgb_status[3]; /* Blue, green, red. */

static void indicate(void)
{
    rmec_pwm_t *const rgb[] = {&board_c_blue_led_pwm, &board_c_green_led_pwm, &board_c_red_led_pwm};
    bool acquired[3] = {false};
    bool enabled = false;
    for (unsigned int i = 0U; i < 3U; ++i) {
        const rmec_pwm_config_t config = {.frequency_hz = 1000U, .duty_permyriad = 1000U * (i + 1U)};
        rmec_pwm_rate_t rate;
        rmec_status_t status = rmec_pwm_init(rgb[i], &config, &rate);
        acquired[i] = status == RMEC_OK;
        if (acquired[i]) {
            status = rmec_pwm_set_enabled(rgb[i], true);
            enabled |= status == RMEC_OK;
        }
        board_c_rgb_status[i] = status;
    }
    if (enabled) { rmec_delay_ms(&board_c_platform_time, 100U); }
    for (unsigned int i = 0U; i < 3U; ++i) {
        if (acquired[i]) {
            const rmec_status_t status = rmec_pwm_deinit(rgb[i]);
            if (board_c_rgb_status[i] == RMEC_OK) { board_c_rgb_status[i] = status; }
        }
    }
    board_c_blue_led_status = board_c_rgb_status[0];
}

static void run(void *argument)
{
    (void)argument;
    board_c_key_init();
    board_c_sensor_result.key_high = board_c_key_is_high();
    board_c_sensor_result.uart = board_c_console_write('C');
    indicate();
    board_c_sensor_result.phase = 1U;
    run_ist8310();
    board_c_sensor_result.phase = 2U;
    const rmec_bmi088_binding_t binding = {
        .context = &board_c_spi1, .transfer = bmi088_validation_transfer,
        .select_accel = board_c_spi1_select_acc, .select_gyro = board_c_spi1_select_gyro,
        .time = &board_c_platform_time,
    };
    bmi088_validation_run(&board_c_spi1, &binding, NULL);
    board_c_sensor_result.phase = 3U;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

bool board_c_create_sensor_task(void)
{
    return xTaskCreateStatic(run, "Sensors", 384U, NULL, 1U, stack, &task_storage) != NULL;
}
