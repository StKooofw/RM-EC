#ifndef RMEC_SPI_H
#define RMEC_SPI_H

#include "rmec_status.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct rmec_spi rmec_spi_t;

typedef enum {
    RMEC_SPI_MODE_0, RMEC_SPI_MODE_1, RMEC_SPI_MODE_2, RMEC_SPI_MODE_3,
} rmec_spi_mode_t;

typedef struct {
    rmec_spi_mode_t mode;
    uint32_t max_sck_hz;
} rmec_spi_config_t;

/* Claim bus before optional prepare or select. Shares the IMU bus and chip
 * select with the onboard sensor driver. Only one owner may use them. */
typedef struct {
    rmec_spi_t *bus;
    rmec_status_t (*prepare)(void);
    void (*select)(bool selected);
} rmec_spi_device_port_t;

extern const rmec_spi_device_port_t rmec_board_gyro_spi;

enum { RMEC_SPI_MAX_TRANSFER_BYTES = 256, RMEC_SPI_MAX_TIMEOUT_MS = 1000 };

/* Use a BSP instance from its single foreground or task owner. */
rmec_status_t rmec_spi_init(rmec_spi_t *bus, const rmec_spi_config_t *config);
rmec_status_t rmec_spi_deinit(rmec_spi_t *bus);

/* Master, 8-bit, MSB first. A null TX clocks 0xFF and a null RX discards data.
 * TX and RX may be disjoint or identical. completed must be separate storage.
 * The caller owns chip select for the entire device transaction. */
rmec_status_t rmec_spi_transfer(rmec_spi_t *bus, const uint8_t *tx, uint8_t *rx,
                                size_t len, uint32_t timeout_ms, size_t *completed);

#endif
