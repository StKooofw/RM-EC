#ifndef RMEC_I2C_H
#define RMEC_I2C_H

#include "rmec_status.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct rmec_i2c rmec_i2c_t;

typedef struct {
    uint32_t scl_hz;
} rmec_i2c_config_t;

/* BSP-selected bus and supported timing. This does not reserve the bus or
 * imply that a particular slave is connected. */
typedef struct {
    rmec_i2c_t *bus;
    rmec_i2c_config_t config;
} rmec_i2c_port_t;

extern const rmec_i2c_port_t rmec_board_i2c_default;

typedef enum {
    RMEC_I2C_REASON_NONE = 0,
    RMEC_I2C_REASON_BUS_BUSY,
    RMEC_I2C_REASON_TIMEOUT,
    RMEC_I2C_REASON_ADDRESS_NACK,
    RMEC_I2C_REASON_DATA_NACK,
    RMEC_I2C_REASON_ARBITRATION_LOST,
    RMEC_I2C_REASON_BUS_ERROR,
    RMEC_I2C_REASON_OVERRUN,
    RMEC_I2C_REASON_OTHER_HARDWARE,
} rmec_i2c_reason_t;

typedef struct {
    rmec_i2c_reason_t reason;
    bool needs_reinit;
} rmec_i2c_result_t;

enum {
    RMEC_I2C_MAX_PHASE_BYTES = 255,
    RMEC_I2C_MAX_TIMEOUT_MS = 1000,
};

/* Use a BSP instance from one foreground or task owner with a running timebase.
 * Serialize ownership handoffs and keep these operations out of ISR context. */
rmec_status_t rmec_i2c_init(rmec_i2c_t *bus, const rmec_i2c_config_t *config);
rmec_status_t rmec_i2c_deinit(rmec_i2c_t *bus);

/* Use an unshifted address from 0x08 through 0x77. A zero length omits that
 * direction. Two nonempty phases are joined by repeated START. The timeout is
 * 1 to 1000 ms from initial BUSY through final STOP. Failure cleanup can
 * take up to 2 additional timebase milliseconds. Keep TX, RX and result disjoint
 * and valid until return. Discard RX on failure. A failed write may have
 * reached the device. If needs_reinit is set, deinit before initializing
 * again. An initial bus-busy timeout will not send START or STOP. */
rmec_status_t rmec_i2c_transfer(rmec_i2c_t *bus, uint8_t address_7bit,
                               const uint8_t *tx, size_t tx_len,
                               uint8_t *rx, size_t rx_len,
                               uint32_t timeout_ms, rmec_i2c_result_t *result);

#endif
