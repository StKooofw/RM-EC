#ifndef RMEC_BMI088_PORT_H
#define RMEC_BMI088_PORT_H
#include "rmec_bmi088.h"
#include "rmec_imu.h"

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

extern const rmec_bmi088_port_t rmec_board_bmi088;
#endif
