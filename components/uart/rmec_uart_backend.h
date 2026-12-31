#ifndef RMEC_UART_BACKEND_H
#define RMEC_UART_BACKEND_H

#include "rmec_uart.h"

/* Private contract for the BSP and its platform backend. BUSY from a byte probe
 * means no progress. Hardware setup failure leaves the peripheral disabled. */
typedef struct {
    rmec_status_t (*context_status)(bool transfer);
    rmec_status_t (*configure)(const void *binding, const rmec_uart_config_t *config,
                               bool reconfigure);
    /* BUSY retains ownership. HARDWARE releases it with an unconfirmed TX tail. */
    rmec_status_t (*stop)(const void *binding, bool faulted);
    rmec_status_t (*now_us)(const void *binding, uint32_t *now);
    void (*wait_for_poll)(void);
    /* Consecutive BUSY waits with no change in now_us. */
    unsigned int stalled_wait_limit;
    rmec_status_t (*try_write)(const void *binding, uint8_t data);
    rmec_status_t (*try_read)(const void *binding, uint8_t *data, uint32_t *faults);
} rmec_uart_backend_t;

struct rmec_uart {
    const rmec_uart_backend_t *backend;
    const void *binding;
    rmec_uart_config_t config;
    rmec_uart_status_t status;
};

#endif
