#ifndef RMEC_BMI088_PORT_H
#define RMEC_BMI088_PORT_H
#include "rmec_bmi088.h"
#include "rmec_imu.h"

/* The port and time source must outlive the device. Zero-initialize it.
 * A non-null port denotes the task's retained bus claim, including a failed
 * start or stop whose cleanup did not confirm release. Call stop again to
 * retry that release before attempting start. */
typedef struct {
    rmec_bmi088_t sensor;
    const rmec_bmi088_port_t *port;
} rmec_bmi088_device_t;

rmec_status_t rmec_bmi088_device_start(rmec_bmi088_device_t *device, const rmec_bmi088_port_t *port);
rmec_status_t rmec_bmi088_device_sample(const rmec_bmi088_device_t *device,
                                       rmec_imu_sample_t *output, uint32_t max_age_ms);
/* Stops sampling before trying to release the bus. Release errors take
 * precedence. A suspend error can be returned after the claim is cleared. */
rmec_status_t rmec_bmi088_device_stop(rmec_bmi088_device_t *device);

#endif
