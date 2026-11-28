#include "rmec_bmi088_port.h"

rmec_status_t rmec_bmi088_device_start(rmec_bmi088_device_t *device, const rmec_bmi088_port_t *port)
{
    if (!device || !port || !port->start_bus || !port->stop_bus || !port->sensor.time ||
        !port->sensor.time->now_ms || !rmec_imu_mount_valid(port->mount)) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (device->port) {
        return RMEC_ERROR_BUSY;
    }
    rmec_status_t status = port->start_bus();
    if (status != RMEC_OK) {
        return status;
    }
    device->port = port;
    status = rmec_bmi088_init(&device->sensor, &port->sensor);
    if (status != RMEC_OK) {
        (void)rmec_bmi088_device_stop(device);
    }
    return status;
}

rmec_status_t rmec_bmi088_device_sample(const rmec_bmi088_device_t *device,
                                       rmec_imu_sample_t *output, uint32_t max_age_ms)
{
    if (!device || !output || !max_age_ms) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (!device->port) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    rmec_bmi088_sample_t raw;
    const rmec_status_t status = rmec_bmi088_read(&device->sensor, &raw);
    const uint32_t now = rmec_time_now_ms(device->port->sensor.time);
    rmec_imu_update(output, device->port->mount, status, now, max_age_ms,
                    raw.accel_m_s2, raw.gyro_rad_s);
    return status;
}

rmec_status_t rmec_bmi088_device_stop(rmec_bmi088_device_t *device)
{
    if (!device) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (!device->port) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    const rmec_status_t status = rmec_bmi088_deinit(&device->sensor);
    device->port->stop_bus();
    *device = (rmec_bmi088_device_t){0};
    return status;
}
