#ifndef RMEC_IMU_H
#define RMEC_IMU_H
#include "rmec_status.h"
#include <stdbool.h>
#include <stdint.h>

/* Output axes specify signed input axes: +1 is +X, -2 is -Y. */
typedef struct { int8_t axis[3]; } rmec_imu_mount_t;
typedef enum { RMEC_IMU_EMPTY, RMEC_IMU_FRESH, RMEC_IMU_HELD, RMEC_IMU_STALE, RMEC_IMU_ERROR } rmec_imu_state_t;
typedef struct {
    float accel_m_s2[3], gyro_rad_s[3];
    uint32_t completed_ms, sequence;
    rmec_status_t status;
    rmec_imu_state_t state;
    bool has_sample, expired, calibrated;
} rmec_imu_sample_t;

bool rmec_imu_mount_valid(rmec_imu_mount_t mount);
/* Zero-initialize output. now is the time after the read returned. BUSY retains
 * the last sample. Errors retain data and independently report its expiry.
 * max_age_ms is positive. Poll within one uint32_t tick cycle. */
void rmec_imu_update(rmec_imu_sample_t *output, rmec_imu_mount_t mount, rmec_status_t status,
                     uint32_t now, uint32_t max_age_ms, const float accel[3], const float gyro[3]);
#endif
