#ifndef RMEC_UART_ASYNC_H
#define RMEC_UART_ASYNC_H

#include "rmec_uart.h"

typedef struct rmec_uart_async rmec_uart_async_t;

enum {
    RMEC_UART_ASYNC_RX = 1U << 0,
    RMEC_UART_ASYNC_TX = 1U << 1,
};

typedef struct {
    uint32_t directions;
    bool rx_idle;
} rmec_uart_async_capabilities_t;

typedef struct {
    uint32_t baud_rate;
    uint32_t directions;
    uint8_t data_bits;
    uint8_t stop_bits;
    rmec_uart_parity_t parity;
    bool rx_idle;
} rmec_uart_async_profile_t;

typedef enum {
    RMEC_UART_ASYNC_UNINITIALIZED,
    RMEC_UART_ASYNC_STOPPED,
    RMEC_UART_ASYNC_RUNNING,
    RMEC_UART_ASYNC_FAULTED,
} rmec_uart_async_state_t;

typedef enum {
    RMEC_UART_ASYNC_DATA,
    RMEC_UART_ASYNC_IDLE,
    RMEC_UART_ASYNC_GAP,
} rmec_uart_async_event_type_t;

enum {
    RMEC_UART_ASYNC_GAP_OVERRUN = RMEC_UART_RX_OVERRUN,
    RMEC_UART_ASYNC_GAP_FRAMING = RMEC_UART_RX_FRAMING,
    RMEC_UART_ASYNC_GAP_NOISE = RMEC_UART_RX_NOISE,
    RMEC_UART_ASYNC_GAP_PARITY = RMEC_UART_RX_PARITY,
    RMEC_UART_ASYNC_GAP_OVERFLOW = 1U << 4,
    RMEC_UART_ASYNC_GAP_AMBIGUOUS = 1U << 5,
    RMEC_UART_ASYNC_GAP_HARDWARE = 1U << 6,
};

typedef struct {
    rmec_uart_async_event_type_t type;
    uint32_t timestamp_ms;
    uint32_t rx_generation;
    uint32_t gap_reasons;
    uint32_t known_dropped;
    bool unknown_loss;
    uint8_t byte;
} rmec_uart_async_event_t;

typedef struct {
    uint32_t overrun;
    uint32_t framing;
    uint32_t noise;
    uint32_t parity;
    uint32_t overflow;
    uint32_t ambiguous;
    uint32_t hardware;
} rmec_uart_async_rx_gap_counts_t;

typedef struct {
    rmec_uart_async_state_t state;
    rmec_uart_async_capabilities_t capabilities;
    uint32_t configured_directions;
    uint32_t run_generation;
    uint32_t rx_generation;
    rmec_status_t fault_status;
    uint32_t last_gap_reasons;
    uint32_t rx_gaps;
    uint32_t rx_known_dropped;
    uint32_t rx_unknown_loss_events;
    uint32_t rx_high_water;
    rmec_uart_async_rx_gap_counts_t gap_counts;
    uint32_t rx_pending_bytes; /* Unread software DATA, excluding IDLE, GAP and the hardware FIFO. */
    bool rx_idle_pending; /* At least one unread IDLE in the same snapshot. */
    bool rx_fifo_pending; /* A FIFO backend observed unread hardware data. No byte count implied. */
} rmec_uart_async_status_t;

/* One task or foreground owner serializes all public calls for a BSP-bound static
 * instance. Handoff follows release and external synchronization. TX is a reserved
 * direction for a future capability interface. This implementation supports RX.
 *
 * init reports BUSY for a claimed USART, independent of requested direction.
 * This includes a FAULTED instance retained after a failed release. HARDWARE
 * from init indicates a new claim retained by this configure attempt.
 * An unclaimed binding rejects unsupported directions or profiles. A successful
 * init claims the full USART and leaves it STOPPED. start opens a fresh stream.
 * stop invalidates queued RX and leaves the claim held. deinit releases the claim.
 * After FAULTED, recover with stop/deinit/init/start. A failed release retains the
 * claim. An already STOPPED port accepts stop again. Status is readable before
 * init. Counts reset on deinit, and generations and counts wrap modulo 2^32.
 * known_dropped counts bytes, including unread DATA discarded on stop or GAP.
 * Timestamps use the same uint32_t millisecond clock as the owner, including zero. */
rmec_status_t rmec_uart_async_init(rmec_uart_async_t *uart, const rmec_uart_async_profile_t *profile);
rmec_status_t rmec_uart_async_start(rmec_uart_async_t *uart);
rmec_status_t rmec_uart_async_get_status(const rmec_uart_async_t *uart,
                                        rmec_uart_async_status_t *status);
rmec_status_t rmec_uart_async_stop(rmec_uart_async_t *uart);
rmec_status_t rmec_uart_async_deinit(rmec_uart_async_t *uart);

/* Returns an ordered prefix and writes only that prefix. count is required and
 * disjoint from out and the instance. A zero capacity permits NULL out and leaves
 * all events pending, returning OK while a terminal GAP is pending. GAP precedes
 * surviving events of its generation. A terminal GAP is returned in the prefix
 * with RMEC_ERROR_HARDWARE. Later empty drains in FAULTED return RMEC_ERROR_HARDWARE.
 * Other line errors arrive as ordinary GAPs. STOPPED and UNINITIALIZED return
 * RMEC_ERROR_NOT_INITIALIZED.
 *
 * Board C and DM-MC02 check RX service before the first pop, even when no
 * IRQ has arrived. A status query alone does not perform this check.
 * If a GAP arrives between slots, a prefix can span multiple generations. Clear
 * parser and input validity on GAP. Check state and rx_generation again before
 * publishing input derived from the drained events. Only DATA carries a byte. */
rmec_status_t rmec_uart_async_rx_drain(rmec_uart_async_t *uart, rmec_uart_async_event_t *out,
                                      size_t capacity, size_t *count);

#endif
