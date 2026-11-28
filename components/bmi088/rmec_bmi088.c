#include "rmec_bmi088.h"

#include <string.h>

enum { ACCEL_ID = 0x1E, GYRO_ID = 0x0F, TRANSFER_TIMEOUT_MS = 10, DATA_READY = 0x80 };

static rmec_status_t exchange(const rmec_bmi088_binding_t *binding, bool accel,
                              const uint8_t *tx, uint8_t *rx, size_t length)
{
    void (*select)(bool) = accel ? binding->select_accel : binding->select_gyro;
    select(true);
    rmec_status_t status = binding->transfer(binding->context, tx, rx, length, TRANSFER_TIMEOUT_MS);
    select(false);
    return status;
}

static rmec_status_t read_reg(const rmec_bmi088_binding_t *binding, bool accel,
                              uint8_t reg, uint8_t *data, size_t length)
{
    uint8_t tx[8] = { (uint8_t)(reg | 0x80U) };
    uint8_t rx[8];
    const size_t offset = accel ? 2U : 1U;
    rmec_status_t status = exchange(binding, accel, tx, rx, offset + length);
    if (status == RMEC_OK) {
        memcpy(data, &rx[offset], length);
    }
    return status;
}

static rmec_status_t write_reg(const rmec_bmi088_binding_t *binding, bool accel,
                               uint8_t reg, uint8_t value, uint32_t settling_ms)
{
    const uint8_t tx[] = {reg, value};
    rmec_status_t status = exchange(binding, accel, tx, NULL, sizeof tx);
    if (status == RMEC_OK) {
        rmec_delay_ms(binding->time, settling_ms);
    }
    return status;
}

static rmec_status_t configure(const rmec_bmi088_binding_t *binding, bool accel)
{
    /* RoboMaster's Mode 3 entry touches accel CS before and after soft reset. */
    uint8_t value;
    rmec_status_t status = accel ? read_reg(binding, true, 0x00, &value, 1U) : RMEC_OK;
    if (status == RMEC_OK) {
        status = write_reg(binding, accel, accel ? 0x7E : 0x14, 0xB6, 80U);
    }
    if (status == RMEC_OK && accel) {
        status = read_reg(binding, true, 0x00, &value, 1U);
        rmec_delay_ms(binding->time, 1U);
    }
    if (status == RMEC_OK) {
        status = read_reg(binding, accel, 0x00, &value, 1U);
    }
    if (status != RMEC_OK) {
        return status;
    }
    if (value != (accel ? ACCEL_ID : GYRO_ID)) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }

    static const uint8_t accel_config[][2] = {{0x7C, 0x00}, {0x7D, 0x04},
                                               {0x40, 0xAB}, {0x41, 0x00}};
    static const uint8_t gyro_config[][2] = {{0x11, 0x00}, {0x0F, 0x00},
                                              {0x10, 0x82}, {0x15, 0x80}};
    const uint8_t (*config)[2] = accel ? accel_config : gyro_config;
    for (size_t i = 0; i < sizeof accel_config / sizeof accel_config[0]; ++i) {
        status = write_reg(binding, accel, config[i][0], config[i][1], 5U);
        if (status == RMEC_OK) {
            status = read_reg(binding, accel, config[i][0], &value, 1U);
        }
        if (status != RMEC_OK || value != config[i][1]) {
            return status != RMEC_OK ? status : RMEC_ERROR_HARDWARE;
        }
    }
    return RMEC_OK;
}

rmec_status_t rmec_bmi088_init(rmec_bmi088_t *sensor, const rmec_bmi088_binding_t *binding)
{
    if (sensor == NULL || binding == NULL || binding->transfer == NULL ||
        binding->select_accel == NULL || binding->select_gyro == NULL ||
        binding->select_accel == binding->select_gyro ||
        binding->time == NULL || binding->time->delay_ms == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (sensor->binding != NULL) {
        return RMEC_ERROR_BUSY;
    }
    sensor->binding = binding;
    binding->select_accel(false);
    binding->select_gyro(false);
    rmec_status_t status = configure(binding, true);
    if (status == RMEC_OK) {
        status = configure(binding, false);
    }
    sensor->ready = status == RMEC_OK;
    return status;
}

static int16_t decode(const uint8_t *data)
{
    const int32_t raw = data[0] | ((int32_t)data[1] << 8);
    return (int16_t)(raw <= INT16_MAX ? raw : raw - 65536);
}

rmec_status_t rmec_bmi088_read(const rmec_bmi088_t *sensor, rmec_bmi088_sample_t *sample)
{
    if (sensor == NULL || sample == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (!sensor->ready) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }

    uint8_t accel_status, gyro_status, accel[6], gyro[6];
    const rmec_bmi088_binding_t *binding = sensor->binding;
    rmec_status_t status = read_reg(binding, true, 0x03, &accel_status, 1U);
    if (status != RMEC_OK) {
        return status;
    }
    if ((accel_status & DATA_READY) == 0U) {
        return RMEC_ERROR_BUSY;
    }
    /* The gyro DRDY flag clears after 280–400 us. When the caller supplies
     * a clock, seek the next pulse within a bounded window. The poll limit
     * also handles a stalled clock. */
    const bool timed = binding->time->now_ms != NULL;
    const uint32_t start = timed ? rmec_time_now_ms(binding->time) : 0U;
    for (unsigned int attempt = 0;; ++attempt) {
        status = read_reg(binding, false, 0x0A, &gyro_status, 1U);
        if (status != RMEC_OK) { return status; }
        if ((gyro_status & DATA_READY) != 0U) { break; }
        if (!timed || attempt >= 255U || rmec_time_elapsed_ms(binding->time, start) >= 3U) {
            return RMEC_ERROR_BUSY;
        }
    }
    status = read_reg(binding, true, 0x12, accel, sizeof accel);
    if (status == RMEC_OK) {
        status = read_reg(binding, false, 0x02, gyro, sizeof gyro);
    }
    if (status != RMEC_OK) {
        return status;
    }

    for (size_t axis = 0; axis < 3U; ++axis) {
        sample->accel_raw[axis] = decode(&accel[axis * 2U]);
        sample->gyro_raw[axis] = decode(&gyro[axis * 2U]);
        sample->accel_m_s2[axis] = sample->accel_raw[axis] * (3.0f * 9.80665f / 32768.0f);
        sample->gyro_rad_s[axis] = sample->gyro_raw[axis] * (2000.0f * 0.01745329252f / 32768.0f);
    }
    return RMEC_OK;
}

rmec_status_t rmec_bmi088_deinit(rmec_bmi088_t *sensor)
{
    if (sensor == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (sensor->binding == NULL) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    sensor->ready = false;
    const rmec_bmi088_binding_t *binding = sensor->binding;
    const rmec_status_t accel = write_reg(binding, true, 0x7D, 0x00, 5U);
    const rmec_status_t gyro = write_reg(binding, false, 0x11, 0x80, 35U);
    binding->select_accel(false);
    binding->select_gyro(false);
    if (accel == RMEC_OK && gyro == RMEC_OK) {
        sensor->binding = NULL;
    }
    return accel != RMEC_OK ? accel : gyro;
}
