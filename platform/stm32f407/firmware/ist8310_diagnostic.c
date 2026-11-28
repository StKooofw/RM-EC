#include "board_c_i2c.h"
#include "rmec_ist8310.h"
#include "stm32f4xx_hal.h"

extern const rmec_time_source_t board_c_platform_time;

enum { ID_ATTEMPTS = 1000, SAMPLE_TARGET = 16, SAMPLE_ATTEMPTS = 80, UART_TIMEOUT_MS = 50 };

typedef struct {
    uint32_t done, id, attempts, successful, nack, timeout, other;
    uint32_t sensor_init, samples, sample_error, nack_probe, timeout_probe, recovery, release;
    int32_t x, y, z;
    uint32_t elapsed_ms, uart;
    uint32_t sample_not_ready;
    uint32_t timeout_reinit, timeout_reason, recovery_status, sensor_reset_recovery;
} diagnostic_t;

volatile diagnostic_t board_c_ist8310_result;
static UART_HandleTypeDef console;
static const rmec_i2c_config_t bus_config = { .scl_hz = 400000U };

static HAL_StatusTypeDef console_init(void)
{
    __HAL_RCC_GPIOG_CLK_ENABLE();
    __HAL_RCC_USART6_CLK_ENABLE();
    GPIO_InitTypeDef pin = {
        .Pin = GPIO_PIN_14, .Mode = GPIO_MODE_AF_PP, .Pull = GPIO_NOPULL,
        .Speed = GPIO_SPEED_FREQ_LOW, .Alternate = GPIO_AF8_USART6,
    };
    HAL_GPIO_Init(GPIOG, &pin);
    console.Instance = USART6;
    console.Init = (UART_InitTypeDef){
        .BaudRate = 115200U, .WordLength = UART_WORDLENGTH_8B, .StopBits = UART_STOPBITS_1,
        .Parity = UART_PARITY_NONE, .Mode = UART_MODE_TX, .HwFlowCtl = UART_HWCONTROL_NONE,
        .OverSampling = UART_OVERSAMPLING_16,
    };
    return HAL_UART_Init(&console);
}

static void reset_sensor(void)
{
    __HAL_RCC_GPIOG_CLK_ENABLE();
    HAL_GPIO_WritePin(GPIOG, GPIO_PIN_6, GPIO_PIN_RESET);
    GPIO_InitTypeDef reset = {
        .Pin = GPIO_PIN_6, .Mode = GPIO_MODE_OUTPUT_PP, .Pull = GPIO_NOPULL,
        .Speed = GPIO_SPEED_FREQ_LOW,
    };
    HAL_GPIO_Init(GPIOG, &reset);
    HAL_Delay(50U);
    HAL_GPIO_WritePin(GPIOG, GPIO_PIN_6, GPIO_PIN_SET);
    HAL_Delay(50U);
}

static bool is_nack(rmec_i2c_reason_t reason)
{
    return reason == RMEC_I2C_REASON_ADDRESS_NACK || reason == RMEC_I2C_REASON_DATA_NACK;
}

static rmec_status_t recover_bus(void)
{
    const rmec_status_t status = rmec_i2c_deinit(&board_c_i2c3);
    return status == RMEC_OK ? rmec_i2c_init(&board_c_i2c3, &bus_config) : status;
}

static void read_samples(diagnostic_t *stats)
{
    stats->sensor_init = (uint32_t)rmec_ist8310_init(&board_c_i2c3, &board_c_platform_time);
    if (stats->sensor_init != RMEC_OK) {
        return;
    }
    for (unsigned int i = 0U; i < SAMPLE_ATTEMPTS && stats->samples < SAMPLE_TARGET; ++i) {
        rmec_ist8310_sample_t sample;
        HAL_Delay(10U);
        const rmec_status_t status = rmec_ist8310_read(&board_c_i2c3, &sample);
        if (status == RMEC_OK) {
            ++stats->samples;
            stats->x = sample.x;
            stats->y = sample.y;
            stats->z = sample.z;
        } else if (status == RMEC_ERROR_BUSY) {
            ++stats->sample_not_ready;
        } else {
            ++stats->sample_error;
        }
    }
}

static void test_recovery(diagnostic_t *stats)
{
    uint8_t byte;
    rmec_i2c_result_t result;
    /* The board's I2C3 schematic shows only IST8310 at 0x0E. Use a read probe. */
    rmec_status_t status = rmec_i2c_transfer(&board_c_i2c3, 0x0FU, NULL, 0U, &byte, 1U, 10U, &result);
    stats->nack_probe = status == RMEC_ERROR_HARDWARE &&
                        result.reason == RMEC_I2C_REASON_ADDRESS_NACK && !result.needs_reinit;
    status = rmec_ist8310_read_id(&board_c_i2c3, &byte, 10U, &result);
    if (status != RMEC_OK || byte != RMEC_IST8310_WHO_AM_I) {
        return;
    }

    /* A 1 ms budget close to a tick boundary exercises expiry without touching the pins. */
    for (unsigned int i = 0U; i < 128U; ++i) {
        static const uint8_t reg = 0x02U;
        uint8_t data[7];
        status = rmec_i2c_transfer(&board_c_i2c3, 0x0EU, &reg, 1U, data, sizeof data, 1U, &result);
        if (status != RMEC_OK) {
            stats->timeout_probe = status == RMEC_ERROR_TIMEOUT && result.reason == RMEC_I2C_REASON_TIMEOUT;
            stats->timeout_reason = (uint32_t)result.reason;
            stats->timeout_reinit = result.needs_reinit;
            if (result.needs_reinit) {
                status = recover_bus();
                if (status != RMEC_OK) {
                    stats->recovery_status = (uint32_t)status;
                    return;
                }
            }
            break;
        }
    }
    status = rmec_ist8310_read_id(&board_c_i2c3, &byte, 10U, &result);
    stats->recovery_status = (uint32_t)status;
    stats->recovery = status == RMEC_OK && byte == RMEC_IST8310_WHO_AM_I;
    if (!stats->recovery && status == RMEC_ERROR_TIMEOUT && result.reason == RMEC_I2C_REASON_BUS_BUSY &&
        rmec_i2c_deinit(&board_c_i2c3) == RMEC_OK) {
        /* An interrupted read can leave the target waiting for clocks. Reset the
         * known sensor via its dedicated board pin while the bus is released. */
        reset_sensor();
        if (rmec_i2c_init(&board_c_i2c3, &bus_config) == RMEC_OK &&
            rmec_ist8310_init(&board_c_i2c3, &board_c_platform_time) == RMEC_OK &&
            rmec_ist8310_read_id(&board_c_i2c3, &byte, 10U, NULL) == RMEC_OK) {
            stats->sensor_reset_recovery = byte == RMEC_IST8310_WHO_AM_I;
        }
    }
}

static HAL_StatusTypeDef print_stat(const char *label, int32_t value)
{
    uint8_t line[40];
    size_t length = 0U;
    while (*label != '\0') {
        line[length++] = (uint8_t)*label++;
    }
    line[length++] = '=';
    uint32_t magnitude = (uint32_t)value;
    if (value < 0) {
        line[length++] = '-';
        magnitude = 0U - magnitude;
    }
    uint8_t digits[10];
    size_t count = 0U;
    do {
        digits[count++] = (uint8_t)('0' + magnitude % 10U);
        magnitude /= 10U;
    } while (magnitude != 0U);
    while (count != 0U) {
        line[length++] = digits[--count];
    }
    line[length++] = '\r';
    line[length++] = '\n';
    return HAL_UART_Transmit(&console, line, (uint16_t)length, UART_TIMEOUT_MS);
}

void board_c_ist8310_diagnostic(void)
{
    const uint32_t start = HAL_GetTick();
    diagnostic_t stats = {
        .sensor_init = RMEC_ERROR_NOT_INITIALIZED, .release = RMEC_ERROR_NOT_INITIALIZED,
        .uart = (uint32_t)console_init(),
    };
    reset_sensor();
    const rmec_status_t init = rmec_i2c_init(&board_c_i2c3, &bus_config);
    if (init == RMEC_OK) {
        for (unsigned int i = 0U; i < ID_ATTEMPTS; ++i) {
            uint8_t id;
            rmec_i2c_result_t result;
            const rmec_status_t status = rmec_ist8310_read_id(&board_c_i2c3, &id, 10U, &result);
            ++stats.attempts;
            if (status == RMEC_OK && id == RMEC_IST8310_WHO_AM_I) {
                stats.id = id;
                ++stats.successful;
            } else if (is_nack(result.reason)) {
                ++stats.nack;
            } else if (status == RMEC_ERROR_TIMEOUT) {
                ++stats.timeout;
            } else {
                if (status == RMEC_OK) {
                    stats.id = id;
                }
                ++stats.other;
            }
            if (result.needs_reinit && recover_bus() != RMEC_OK) {
                break;
            }
        }
        if (stats.successful != 0U) {
            read_samples(&stats);
            test_recovery(&stats);
        }
        stats.release = (uint32_t)rmec_i2c_deinit(&board_c_i2c3);
    } else {
        stats.sensor_init = (uint32_t)init;
    }
    stats.elapsed_ms = HAL_GetTick() - start;
    if (stats.uart == HAL_OK) {
        const struct { const char *label; int32_t value; } values[] = {
            {"IST8310_ID", (int32_t)stats.id}, {"ATTEMPTS", (int32_t)stats.attempts},
            {"OK", (int32_t)stats.successful}, {"NACK", (int32_t)stats.nack},
            {"TIMEOUT", (int32_t)stats.timeout}, {"OTHER", (int32_t)stats.other},
            {"SENSOR_INIT", (int32_t)stats.sensor_init}, {"SAMPLES", (int32_t)stats.samples},
            {"SAMPLE_ERRORS", (int32_t)stats.sample_error}, {"NOT_READY", (int32_t)stats.sample_not_ready},
            {"X", stats.x}, {"Y", stats.y}, {"Z", stats.z},
            {"NACK_PROBE", (int32_t)stats.nack_probe}, {"TIMEOUT_PROBE", (int32_t)stats.timeout_probe},
            {"RECOVERY", (int32_t)stats.recovery}, {"RELEASE", (int32_t)stats.release},
            {"TIMEOUT_REASON", (int32_t)stats.timeout_reason}, {"TIMEOUT_REINIT", (int32_t)stats.timeout_reinit},
            {"RECOVERY_STATUS", (int32_t)stats.recovery_status},
            {"SENSOR_RESET_RECOVERY", (int32_t)stats.sensor_reset_recovery},
            {"ELAPSED_MS", (int32_t)stats.elapsed_ms},
        };
        for (size_t i = 0U; i < sizeof values / sizeof values[0]; ++i) {
            stats.uart = (uint32_t)print_stat(values[i].label, values[i].value);
            if (stats.uart != HAL_OK) {
                break;
            }
        }
    }
    stats.done = 1U;
    board_c_ist8310_result = stats;
}
