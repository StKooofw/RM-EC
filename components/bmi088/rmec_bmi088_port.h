#ifndef RMEC_BMI088_PORT_H
#define RMEC_BMI088_PORT_H
#include "rmec_bmi088.h"
#include "rmec_imu.h"

typedef struct {
    rmec_bmi088_binding_t sensor;
    rmec_status_t (*start_bus)(void);
    void (*stop_bus)(void);
    rmec_imu_mount_t mount;
} rmec_bmi088_port_t;

/* The port and its time source must outlive the device. One task owns the
 * device and its SPI connection until stop returns. Zero-initialize device. */
typedef struct {
    rmec_bmi088_t sensor;
    const rmec_bmi088_port_t *port;
} rmec_bmi088_device_t;

rmec_status_t rmec_bmi088_device_start(rmec_bmi088_device_t *device, const rmec_bmi088_port_t *port);
rmec_status_t rmec_bmi088_device_sample(const rmec_bmi088_device_t *device,
                                       rmec_imu_sample_t *output, uint32_t max_age_ms);
rmec_status_t rmec_bmi088_device_stop(rmec_bmi088_device_t *device);

extern const rmec_bmi088_port_t rmec_board_bmi088;
#endif
