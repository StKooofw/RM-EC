#ifndef RMEC_IST8310_H
#define RMEC_IST8310_H

#include "rmec_i2c.h"
#include "rmec_time.h"

enum { RMEC_IST8310_WHO_AM_I = 0x10 };

typedef struct {
    int16_t x;
    int16_t y;
    int16_t z;
} rmec_ist8310_sample_t;

/* The owner initializes the bus and releases the device from reset first. */
rmec_status_t rmec_ist8310_read_id(rmec_i2c_t *bus, uint8_t *id, uint32_t timeout_ms,
                                   rmec_i2c_result_t *result);
/* Verify identity and configure the reference continuous conversion settings.
 * Each I2C transaction allows 10 ms. Retry initialization after resetting the device. */
rmec_status_t rmec_ist8310_init(rmec_i2c_t *bus, const rmec_time_source_t *time);
/* Return BUSY until DRDY is set. Report raw signed counts. */
rmec_status_t rmec_ist8310_read(rmec_i2c_t *bus, rmec_ist8310_sample_t *sample);

#endif
