#ifndef RMEC_UART_H
#define RMEC_UART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "rmec_status.h"

typedef struct rmec_uart rmec_uart_t;

/* Supplied by the BSP when uart_console is selected. This is the existing
 * polling port, not a second owner. It shares the referee USART with async RX. */
extern rmec_uart_t *const rmec_board_uart_console;

typedef enum {
    RMEC_UART_PARITY_NONE,
    RMEC_UART_PARITY_EVEN,
    RMEC_UART_PARITY_ODD,
} rmec_uart_parity_t;

typedef struct {
    uint32_t baud_rate;
    uint8_t data_bits;
    uint8_t stop_bits;
    rmec_uart_parity_t parity;
    bool tx_enabled;
    bool rx_enabled;
} rmec_uart_config_t;

typedef enum {
    RMEC_UART_UNINITIALIZED,
    RMEC_UART_READY,
    RMEC_UART_FAULTED,
} rmec_uart_state_t;

enum {
    RMEC_UART_RX_OVERRUN = 1U << 0,
    RMEC_UART_RX_FRAMING = 1U << 1,
    RMEC_UART_RX_NOISE = 1U << 2,
    RMEC_UART_RX_PARITY = 1U << 3,
    RMEC_UART_MAX_TRANSFER_BYTES = 256U,
    RMEC_UART_MAX_TIMEOUT_MS = 1000U,
};

typedef struct {
    rmec_uart_state_t state;
    rmec_status_t last_io_status;
    uint32_t last_rx_faults;
} rmec_uart_status_t;

/* All operations, including status queries, belong to one foreground/task owner.
 * An application must serialize handoffs and must never enter this API from an ISR.
 * Reconfiguration or deinit may return BUSY while TX is still on the wire.
 * If deinit cannot confirm a submitted TX tail due to hardware loss, it
 * releases the instance and returns RMEC_ERROR_HARDWARE. Do not retry deinit.
 * Repeated init returns BUSY even after hardware setup fails. The original
 * owner must deinit the faulted instance before another init. */
rmec_status_t rmec_uart_init(rmec_uart_t *uart, const rmec_uart_config_t *config);
rmec_status_t rmec_uart_configure(rmec_uart_t *uart, const rmec_uart_config_t *config);
rmec_status_t rmec_uart_deinit(rmec_uart_t *uart);
rmec_status_t rmec_uart_get_status(const rmec_uart_t *uart, rmec_uart_status_t *status);

/* Buffers are borrowed until return. Length and progress are bytes. A NULL buffer is
 * allowed for zero length. Progress is required and must not alias the buffer or device.
 * Zero timeout probes without waiting. Positive timeouts share one operation deadline.
 * Accepted TX bytes may still be in the peripheral. Only the reported RX prefix is valid. */
rmec_status_t rmec_uart_write(rmec_uart_t *uart, const uint8_t *data, size_t len,
                              uint32_t timeout_ms, size_t *accepted);
rmec_status_t rmec_uart_read(rmec_uart_t *uart, uint8_t *data, size_t len, uint32_t timeout_ms,
                             size_t *received);

#endif
