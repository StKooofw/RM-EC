#ifndef RMEC_VL53L0X_H
#define RMEC_VL53L0X_H

#include "rmec_i2c.h"
#include "rmec_time.h"

enum { RMEC_VL53L0X_MODEL_ID = 0xee };

/* Read the default-page model ID before initialization, without starting a measurement. */
rmec_status_t rmec_vl53l0x_read_id(rmec_i2c_t *bus, uint8_t *id, uint32_t timeout_ms,
                                  rmec_i2c_result_t *result);

typedef struct {
    rmec_i2c_t *bus;
    const rmec_time_source_t *time;
    /* Most recent failing I2C transaction of the operation, if any. */
    rmec_i2c_result_t last_io;
    /* Driver-owned storage. Zero-initialize the instance before first use. */
    uint8_t state;
    uint8_t stop_variable;
} rmec_vl53l0x_t;

typedef struct {
    uint16_t distance_mm;
    uint8_t raw_status;
    bool valid;
} rmec_vl53l0x_sample_t;

/* One foreground/task owner. The caller provides the initialized bus and a
 * running time source. The module must use its default address (0x29).
 * Set io_2v8 only when appropriate for the module. Reset the sensor before
 * retrying a failed initialization which may have left it partially set up. */
rmec_status_t rmec_vl53l0x_init(rmec_vl53l0x_t *sensor, bool io_2v8);
rmec_status_t rmec_vl53l0x_read_single(rmec_vl53l0x_t *sensor, rmec_vl53l0x_sample_t *sample);
rmec_status_t rmec_vl53l0x_start_continuous(rmec_vl53l0x_t *sensor);
rmec_status_t rmec_vl53l0x_read_continuous(rmec_vl53l0x_t *sensor, rmec_vl53l0x_sample_t *sample);
rmec_status_t rmec_vl53l0x_stop(rmec_vl53l0x_t *sensor);

/* Read operations publish a sample only on RMEC_OK. A completed measurement
 * can have valid=false. Use the raw status for diagnosis. Each ready wait is
 * bounded by 300 ms on the supplied timebase plus the final I2C operation. */

#endif
