#ifndef RMEC_IMU_MOUNT_H
#define RMEC_IMU_MOUNT_H

#include <stdint.h>

/* Output axes specify signed input axes: +1 is +X, -2 is -Y. */
typedef struct { int8_t axis[3]; } rmec_imu_mount_t;

#endif
