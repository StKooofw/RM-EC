#ifndef RMEC_WHEELED_IMU_H
#define RMEC_WHEELED_IMU_H
#include "rmec_imu.h"
#include "rmec_time.h"

/* Single sensor producer and single Robot observer. Task context only. */
void rmec_wheeled_imu_publish(const rmec_imu_sample_t *sample);
void rmec_wheeled_imu_observe(const rmec_time_source_t *time);

#endif
