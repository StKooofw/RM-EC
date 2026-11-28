#include "bmi088_validation.h"
#include "FreeRTOS.h"
#include "task.h"

enum { SAMPLE_CAPACITY = 64, MAX_SESSION_MS = 180000 };

volatile struct {
    uint32_t command, stage, bus_status, sensor_status, valid, busy, errors, last_error;
    uint32_t sensor_release, bus_release, stack_words;
    int32_t latest[6], minimum[6], maximum[6];
} bmi088_validation_result;

volatile struct {
    uint32_t timestamp;
    int32_t raw[6];
} bmi088_validation_samples[SAMPLE_CAPACITY];

rmec_status_t bmi088_validation_transfer(void *bus, const uint8_t *tx, uint8_t *rx,
                                         size_t length, uint32_t timeout_ms)
{
    size_t done;
    const rmec_status_t status = rmec_spi_transfer(bus, tx, rx, length, timeout_ms, &done);
    return status == RMEC_OK && done != length ? RMEC_ERROR_HARDWARE : status;
}

void bmi088_validation_run(rmec_spi_t *bus, const rmec_bmi088_binding_t *binding,
                            rmec_status_t (*prepare_selects)(void))
{
    const rmec_spi_config_t config = { .mode = RMEC_SPI_MODE_3, .max_sck_hz = 1000000U };
    rmec_status_t status = prepare_selects == NULL ? RMEC_OK : prepare_selects();
    if (status == RMEC_OK) {
        status = rmec_spi_init(bus, &config);
    }
    bmi088_validation_result.bus_status = status;
    if (status == RMEC_OK) {
        rmec_bmi088_t sensor = {0};
        status = rmec_bmi088_init(&sensor, binding);
        bmi088_validation_result.sensor_status = status;
        if (status == RMEC_OK) {
            bmi088_validation_result.stage = 1U;
            const uint32_t start = rmec_time_now_ms(binding->time);
            while (bmi088_validation_result.command == 0U &&
                   rmec_time_elapsed_ms(binding->time, start) < MAX_SESSION_MS) {
                rmec_bmi088_sample_t sample;
                status = rmec_bmi088_read(&sensor, &sample);
                if (status == RMEC_OK) {
                    const uint32_t count = bmi088_validation_result.valid;
                    const uint32_t index = count % SAMPLE_CAPACITY;
                    bmi088_validation_samples[index].timestamp = rmec_time_now_ms(binding->time);
                    for (size_t axis = 0; axis < 6U; ++axis) {
                        const int32_t value = axis < 3U ? sample.accel_raw[axis] : sample.gyro_raw[axis - 3U];
                        bmi088_validation_samples[index].raw[axis] = value;
                        bmi088_validation_result.latest[axis] = value;
                        if (count == 0U || value < bmi088_validation_result.minimum[axis]) {
                            bmi088_validation_result.minimum[axis] = value;
                        }
                        if (count == 0U || value > bmi088_validation_result.maximum[axis]) {
                            bmi088_validation_result.maximum[axis] = value;
                        }
                    }
                    bmi088_validation_result.valid = count + 1U;
                } else if (status == RMEC_ERROR_BUSY) {
                    ++bmi088_validation_result.busy;
                } else {
                    ++bmi088_validation_result.errors;
                    bmi088_validation_result.last_error = status;
                }
                rmec_delay_ms(binding->time, 20U);
            }
        }
        bmi088_validation_result.sensor_release = rmec_bmi088_deinit(&sensor);
        bmi088_validation_result.bus_release = rmec_spi_deinit(bus);
    }
    bmi088_validation_result.stack_words = uxTaskGetStackHighWaterMark(NULL);
    bmi088_validation_result.stage = 2U;
}
