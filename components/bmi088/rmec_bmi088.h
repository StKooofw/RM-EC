#ifndef RMEC_BMI088_H
#define RMEC_BMI088_H

#include "rmec_time.h"
#include "rmec_status.h"

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    void *context;
    rmec_status_t (*transfer)(void *context, const uint8_t *tx, uint8_t *rx,
                              size_t length, uint32_t timeout_ms);
    void (*select_accel)(bool selected);
    void (*select_gyro)(bool selected);
    const rmec_time_source_t *time;
} rmec_bmi088_binding_t;

typedef struct {
    const rmec_bmi088_binding_t *binding;
    bool ready;
} rmec_bmi088_t;

typedef struct {
    int16_t accel_raw[3], gyro_raw[3];
    float accel_m_s2[3], gyro_rad_s[3];
} rmec_bmi088_sample_t;

/* Zero-initialize sensor. A single owner holds the configured Mode 3 SPI bus
 * and both selects for the entire call. The binding must outlive the sensor. */
rmec_status_t rmec_bmi088_init(rmec_bmi088_t *sensor, const rmec_bmi088_binding_t *binding);
/* Sensor axes in X, Y, Z order. BUSY means new data is pending. The output is
 * written only on success. Accel and gyro are polled without synchronization. */
rmec_status_t rmec_bmi088_read(const rmec_bmi088_t *sensor, rmec_bmi088_sample_t *sample);
/* Suspend both devices and deselect them. The caller releases the SPI bus. */
rmec_status_t rmec_bmi088_deinit(rmec_bmi088_t *sensor);

#endif
