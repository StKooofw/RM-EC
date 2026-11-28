#ifndef RMEC_SPI_BACKEND_H
#define RMEC_SPI_BACKEND_H

#include <stdbool.h>
#include <stdatomic.h>

#include "rmec_spi.h"
#include "rmec_time.h"

typedef enum { RMEC_SPI_TX, RMEC_SPI_RX, RMEC_SPI_FINISH } rmec_spi_step_t;

typedef struct {
    rmec_status_t (*context_status)(bool transfer);
    /* On failure, configure leaves the hardware released. */
    rmec_status_t (*configure)(void *binding, const rmec_spi_config_t *config);
    rmec_status_t (*stop)(void *binding);
    /* A HARDWARE result triggers abort. Other failures leave the bus idle. */
    rmec_status_t (*begin)(void *binding, size_t len);
    /* BUSY means no progress. FINISH does not use byte. */
    rmec_status_t (*poll)(void *binding, rmec_spi_step_t step, uint8_t *byte);
    /* A successful abort returns the configured bus to idle. */
    rmec_status_t (*abort)(void *binding);
} rmec_spi_backend_t;

typedef enum {
    RMEC_SPI_UNINITIALIZED, RMEC_SPI_READY, RMEC_SPI_ACTIVE, RMEC_SPI_FAULTED,
} rmec_spi_state_t;

struct rmec_spi {
    const rmec_spi_backend_t *backend;
    void *binding;
    const rmec_time_source_t *time;
    atomic_uint state;
};

#endif
