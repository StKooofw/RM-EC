#include "rmec_imu.h"
#define CHECK(test) do { if (!(test)) { return __LINE__; } } while (0)
int main(void)
{
    const rmec_imu_mount_t identity = {{1, 2, 3}}, rotated = {{-2, 1, 3}};
    CHECK(rmec_imu_mount_valid(identity) && rmec_imu_mount_valid(rotated));
    CHECK(!rmec_imu_mount_valid((rmec_imu_mount_t){{2, 1, 3}}));
    CHECK(!rmec_imu_mount_valid((rmec_imu_mount_t){{1, -1, 3}}));
    CHECK(!rmec_imu_mount_valid((rmec_imu_mount_t){{1, 2, -128}}));
    rmec_imu_sample_t output = {0};
    const float accel[] = {1, 2, 3}, gyro[] = {-4, 5, 6};
    rmec_imu_update(&output, identity, RMEC_ERROR_BUSY, 0, 10, 0, 0);
    CHECK(output.state == RMEC_IMU_EMPTY && !output.has_sample);
    rmec_imu_update(&output, identity, RMEC_OK, UINT32_MAX - 4U, 10, accel, gyro);
    CHECK(output.state == RMEC_IMU_FRESH && output.accel_m_s2[1] == 2 && !output.calibrated);
    rmec_imu_update(&output, identity, RMEC_ERROR_BUSY, 4, 10, 0, 0);
    CHECK(output.state == RMEC_IMU_HELD && output.sequence == 1 && !output.expired);
    rmec_imu_update(&output, identity, RMEC_ERROR_TIMEOUT, 5, 10, 0, 0);
    CHECK(output.state == RMEC_IMU_ERROR && output.expired && output.status == RMEC_ERROR_TIMEOUT);
    CHECK(output.completed_ms == UINT32_MAX - 4U && output.gyro_rad_s[0] == -4);
    rmec_imu_update(&output, identity, RMEC_ERROR_BUSY, 6, 10, 0, 0);
    CHECK(output.state == RMEC_IMU_STALE && output.has_sample);
    rmec_imu_update(&output, rotated, RMEC_OK, 7, 10, accel, gyro);
    CHECK(output.state == RMEC_IMU_FRESH && output.sequence == 2 && output.completed_ms == 7);
    CHECK(!output.expired && output.accel_m_s2[0] == -2 && output.accel_m_s2[1] == 1);
    CHECK(output.gyro_rad_s[0] == -5 && output.gyro_rad_s[1] == -4 && output.gyro_rad_s[2] == 6);
    return 0;
}
