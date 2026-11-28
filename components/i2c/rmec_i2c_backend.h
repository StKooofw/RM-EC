#ifndef RMEC_I2C_BACKEND_H
#define RMEC_I2C_BACKEND_H

#include "rmec_i2c.h"
#include "rmec_time.h"

#include <stdatomic.h>

typedef enum {
    RMEC_I2C_IDLE,
    RMEC_I2C_START_WRITE,
    RMEC_I2C_START_READ,
    RMEC_I2C_ADDRESS_WRITE,
    RMEC_I2C_ADDRESS_READ,
    RMEC_I2C_WRITE,
    RMEC_I2C_WRITE_DONE,
    RMEC_I2C_READ,
    RMEC_I2C_FINISH,
} rmec_i2c_step_t;

typedef struct {
    uint8_t address_7bit;
    uint8_t tx_byte;
    uint8_t *rx;
    size_t tx_length;
    size_t rx_remaining;
    size_t received;
    bool restart;
    bool started;
} rmec_i2c_io_t;

typedef struct {
    rmec_status_t (*context_status)(bool transfer);
    /* Failure leaves resources released. */
    rmec_status_t (*configure)(const void *binding, const rmec_i2c_config_t *config);
    void (*release)(const void *binding);
    /* Each call is bounded and does not wait. BUSY asks the caller to poll again.
     * Set started once START is requested. READ success consumes 1..rx_remaining
     * bytes. FINISH confirms STOP and idle. WRITE_DONE issues STOP for TX-only. */
    rmec_status_t (*poll)(const void *binding, rmec_i2c_step_t step,
                          rmec_i2c_io_t *io, rmec_i2c_reason_t *reason);
    /* A STOP/idle check can return BUSY. On force, quiesce immediately and
     * return whether another transaction may safely use the configured bus. */
    rmec_status_t (*abort)(const void *binding, rmec_i2c_reason_t reason, bool force);
} rmec_i2c_backend_t;

struct rmec_i2c {
    const rmec_i2c_backend_t *backend;
    const void *binding;
    const rmec_time_source_t *time;
    atomic_uint state;
};

#endif
