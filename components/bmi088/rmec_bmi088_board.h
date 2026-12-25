#ifndef RMEC_BMI088_BOARD_H
#define RMEC_BMI088_BOARD_H

#include "rmec_imu_mount.h"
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
    rmec_bmi088_binding_t sensor;
    /* Claim the bus. A failed claim must leave ownership unchanged. */
    rmec_status_t (*start_bus)(void);
    /* OK confirms that a bus held by this device was released. */
    rmec_status_t (*stop_bus)(void);
    rmec_imu_mount_t mount;
    /* Optional board preparation after a claim, before any transfer. */
    rmec_status_t (*prepare_bus)(void);
} rmec_bmi088_port_t;

extern const rmec_bmi088_port_t rmec_board_bmi088;

#endif
