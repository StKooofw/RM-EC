#include "rmec_ist8310.h"

enum {
    ADDRESS = 0x0E,
    REG_WHO_AM_I = 0x00,
    REG_STATUS = 0x02,
    DRDY = 0x01,
    TIMEOUT_MS = 10,
};

static rmec_status_t read_registers(rmec_i2c_t *bus, uint8_t reg, uint8_t *out, size_t length,
                                     uint32_t timeout, rmec_i2c_result_t *result)
{
    return rmec_i2c_transfer(bus, ADDRESS, &reg, 1U, out, length, timeout, result);
}

rmec_status_t rmec_ist8310_read_id(rmec_i2c_t *bus, uint8_t *id, uint32_t timeout_ms,
                                   rmec_i2c_result_t *result)
{
    return read_registers(bus, REG_WHO_AM_I, id, 1U, timeout_ms, result);
}

rmec_status_t rmec_ist8310_init(rmec_i2c_t *bus, const rmec_time_source_t *time)
{
    if (time == NULL || time->delay_ms == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    uint8_t value;
    rmec_status_t status = rmec_ist8310_read_id(bus, &value, TIMEOUT_MS, NULL);
    if (status != RMEC_OK) {
        return status;
    }
    if (value != RMEC_IST8310_WHO_AM_I) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }

    static const uint8_t configuration[][2] = {
        {0x0B, 0x08}, {0x41, 0x09}, {0x42, 0xC0}, {0x0A, 0x0B},
    };
    for (size_t i = 0; i < sizeof configuration / sizeof configuration[0]; ++i) {
        status = rmec_i2c_transfer(bus, ADDRESS, configuration[i], 2U, NULL, 0U, TIMEOUT_MS, NULL);
        if (status != RMEC_OK) {
            return status;
        }
        rmec_delay_ms(time, 1U);
        status = read_registers(bus, configuration[i][0], &value, 1U, TIMEOUT_MS, NULL);
        if (status != RMEC_OK) {
            return status;
        }
        if (value != configuration[i][1]) {
            return RMEC_ERROR_HARDWARE;
        }
        rmec_delay_ms(time, 1U);
    }
    return RMEC_OK;
}

static int16_t decode_axis(const uint8_t *data)
{
    const int32_t value = (int32_t)data[0] | ((int32_t)data[1] << 8);
    return (int16_t)(value < 32768 ? value : value - 65536);
}

rmec_status_t rmec_ist8310_read(rmec_i2c_t *bus, rmec_ist8310_sample_t *sample)
{
    if (sample == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    uint8_t data[7];
    const rmec_status_t status = read_registers(bus, REG_STATUS, data, sizeof data, TIMEOUT_MS, NULL);
    if (status != RMEC_OK) {
        return status;
    }
    if ((data[0] & DRDY) == 0U) {
        return RMEC_ERROR_BUSY;
    }
    *sample = (rmec_ist8310_sample_t){
        .x = decode_axis(&data[1]), .y = decode_axis(&data[3]), .z = decode_axis(&data[5]),
    };
    return RMEC_OK;
}
