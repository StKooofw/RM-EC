#include "rmec_imu.h"

bool rmec_imu_mount_valid(rmec_imu_mount_t mount)
{
    unsigned int seen = 0;
    unsigned int axis[3];
    unsigned int inversions = 0;
    for (unsigned int i = 0; i < 3; ++i) {
        const int value = mount.axis[i];
        axis[i] = (unsigned int)(value < 0 ? -value : value);
        if (axis[i] < 1 || axis[i] > 3 || (seen & (1U << axis[i]))) { return false; }
        seen |= 1U << axis[i];
        inversions += value < 0;
        for (unsigned int j = 0; j < i; ++j) { inversions += axis[j] > axis[i]; }
    }
    return inversions % 2U == 0U;
}

void rmec_imu_update(rmec_imu_sample_t *output, rmec_imu_mount_t mount, rmec_status_t status,
                     uint32_t now, uint32_t max_age_ms, const float accel[3], const float gyro[3])
{
    if (status == RMEC_OK && !rmec_imu_mount_valid(mount)) { status = RMEC_ERROR_INVALID_PARAM; }
    output->status = status;
    if (status == RMEC_OK) {
        for (unsigned int i = 0; i < 3; ++i) {
            const int axis = mount.axis[i];
            const unsigned int index = (unsigned int)(axis < 0 ? -axis : axis) - 1U;
            const float sign = axis < 0 ? -1.0f : 1.0f;
            output->accel_m_s2[i] = sign * accel[index];
            output->gyro_rad_s[i] = sign * gyro[index];
        }
        output->completed_ms = now;
        ++output->sequence;
        output->has_sample = true;
        output->expired = false;
        output->calibrated = false;
        output->state = RMEC_IMU_FRESH;
        return;
    }
    output->expired |= output->has_sample && now - output->completed_ms >= max_age_ms;
    if (status != RMEC_ERROR_BUSY) { output->state = RMEC_IMU_ERROR; }
    else if (!output->has_sample) { output->state = RMEC_IMU_EMPTY; }
    else { output->state = output->expired ? RMEC_IMU_STALE : RMEC_IMU_HELD; }
}
