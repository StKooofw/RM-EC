#ifndef RMEC_RS485_ASYNC_H
#define RMEC_RS485_ASYNC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "rmec_status.h"

#define RMEC_RS485_TX_CAPACITY 256U

typedef enum {
    RMEC_RS485_UNINITIALIZED,
    RMEC_RS485_STOPPED,
    RMEC_RS485_RUNNING,
    RMEC_RS485_STOPPING,
    RMEC_RS485_FAULTED,
} rmec_rs485_state_t;

typedef enum {
    RMEC_RS485_DE_UNKNOWN,
    RMEC_RS485_DE_LOW,
    RMEC_RS485_DE_HIGH,
} rmec_rs485_de_t;

typedef struct {
    rmec_rs485_de_t de;
    bool usart_rx_enabled; /* Receiver enable observed at the MCU. */
} rmec_rs485_link_t;

typedef struct {
    uint32_t generation;
    uint32_t request;
} rmec_rs485_ticket_t;

typedef enum {
    RMEC_RS485_END_NONE,
    RMEC_RS485_END_TIMEOUT,
    RMEC_RS485_END_CANCEL,
    RMEC_RS485_END_STOP,
} rmec_rs485_end_reason_t;

typedef enum {
    RMEC_RS485_TX_COMPLETE,
    RMEC_RS485_TX_INTERRUPTED,
    RMEC_RS485_TX_FAULT,
} rmec_rs485_tx_outcome_t;

typedef struct {
    rmec_rs485_ticket_t ticket;
    rmec_rs485_tx_outcome_t outcome;
    rmec_rs485_end_reason_t end_requested;
    size_t size;
    size_t loaded;          /* Bytes accepted by TDR. */
    size_t tc_prefix;       /* Loaded prefix for which USART TC was observed. */
    rmec_rs485_link_t link; /* Observation at completion or after isolation. */
    bool rx_turnaround_observed; /* DE low and MCU RX enabled after the last TDR write. */
    bool isolation_confirmed;   /* For forced exits, the backend verified quiescence. */
    /* loaded - tc_prefix is the unconfirmed USART tail. The A/B result and
     * any peer reception or execution remain unknown for every outcome. */
} rmec_rs485_tx_result_t;

enum {
    RMEC_RS485_GAP_START = 1U << 0,
    RMEC_RS485_GAP_STOP = 1U << 1,
    RMEC_RS485_GAP_TX = 1U << 2,
    RMEC_RS485_GAP_FAULT = 1U << 3,
    RMEC_RS485_GAP_OVERRUN = 1U << 4,
    RMEC_RS485_GAP_FRAMING = 1U << 5,
    RMEC_RS485_GAP_NOISE = 1U << 6,
    RMEC_RS485_GAP_PARITY = 1U << 7,
};

typedef struct {
    uint32_t generation;
    uint32_t gap; /* Nonzero denotes a discontinuity in place of a byte. */
    uint8_t byte;
} rmec_rs485_rx_event_t;

struct rmec_rs485_binding;
typedef struct rmec_rs485_binding rmec_rs485_binding_t;

/* Zero-initialize once. Storage is caller-owned and must stay at a stable
 * address. A copy cannot drive or release the bound port. Members are private. */
typedef struct rmec_rs485_async {
    const rmec_rs485_binding_t *binding;
    rmec_rs485_state_t state;
    uint32_t generation;
    uint32_t next_request;
    uint32_t gap;
    uint32_t submitted_ms;
    uint32_t timeout_ms;
    uint32_t abort_from_ms;
    bool tx_enabled;
    bool pending;
    bool result_ready;
    bool quiesced;
    rmec_rs485_tx_result_t result;
    uint8_t tx[RMEC_RS485_TX_CAPACITY];
    const struct rmec_rs485_async *owner;
} rmec_rs485_async_t;

/* One foreground/task per instance. The binding must outlive the claim. */
rmec_status_t rmec_rs485_async_init(rmec_rs485_async_t *port, const rmec_rs485_binding_t *binding);
rmec_status_t rmec_rs485_async_start(rmec_rs485_async_t *port, bool enable_tx);
/* Stop may return BUSY while draining. Call service or stop with current time. */
rmec_status_t rmec_rs485_async_stop(rmec_rs485_async_t *port, uint32_t now_ms);
rmec_status_t rmec_rs485_async_recover_quiesce(rmec_rs485_async_t *port);
rmec_status_t rmec_rs485_async_deinit(rmec_rs485_async_t *port);

/* Submit copies 1..256 bytes. now_ms is monotonic with uint32_t wrap.
 * timeout_ms is 1..INT32_MAX. Each service call loads at most one byte. */
rmec_status_t rmec_rs485_async_submit(rmec_rs485_async_t *port, const uint8_t *data, size_t size,
                                    uint32_t now_ms, uint32_t timeout_ms,
                                    rmec_rs485_ticket_t *ticket);
rmec_status_t rmec_rs485_async_service(rmec_rs485_async_t *port, uint32_t now_ms);
/* Only the current pending ticket accepts cancellation. A matching retained
 * result returns BUSY, and a stale or consumed ticket returns INVALID_PARAM.
 * OK acknowledges the call. Only the terminal result reports the outcome. */
rmec_status_t rmec_rs485_async_cancel(rmec_rs485_async_t *port, rmec_rs485_ticket_t ticket,
                                    uint32_t now_ms);
rmec_status_t rmec_rs485_async_take_result(rmec_rs485_async_t *port, rmec_rs485_tx_result_t *result);
/* A latched lifecycle/direction GAP precedes the next delivered byte.
 * Receiver loss returns HARDWARE without data, faults any pending ticket
 * and latches GAP_FAULT. Confirm isolation with recover_quiesce before deinit. */
rmec_status_t rmec_rs485_async_receive(rmec_rs485_async_t *port, rmec_rs485_rx_event_t *event);

#endif
