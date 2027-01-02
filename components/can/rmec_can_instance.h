#ifndef RMEC_CAN_INSTANCE_H
#define RMEC_CAN_INSTANCE_H

#include "rmec_can.h"

/* A zero-initialized instance has stable storage for its entire lifetime.
 * One foreground task owns all calls on it. Bindings are supplied by the BSP.
 * The selected controller has one receive owner and routes its filter to FIFO0. */
typedef struct rmec_can_binding rmec_can_binding_t;

/* The BSP supplies its first Classic CAN binding when can is selected.
 * This aliases the existing controller and shares its exclusive claim. */
extern const rmec_can_binding_t *const rmec_board_can1;

typedef enum {
    RMEC_CAN_UNINITIALIZED,
    RMEC_CAN_STOPPED,
    RMEC_CAN_RUNNING,
    RMEC_CAN_FAULTED,
} rmec_can_state_t;

typedef enum {
    RMEC_CAN_SILENT,
    RMEC_CAN_ACTIVE,
    RMEC_CAN_INTERNAL_LOOPBACK,
} rmec_can_mode_t;

typedef struct {
    uint16_t filter_id;
    uint16_t filter_mask;
    rmec_can_mode_t mode;
} rmec_can_config_t;

typedef struct {
    uint32_t generation;
    uint32_t request;
} rmec_can_ticket_t;

typedef enum {
    RMEC_CAN_TX_SENT,
    RMEC_CAN_TX_CANCELLED,
    RMEC_CAN_TX_FAILED,
    RMEC_CAN_TX_UNCONFIRMED,
    RMEC_CAN_TX_FAULT,
} rmec_can_tx_outcome_t;

typedef enum {
    RMEC_CAN_TX_NO_STOP_REQUEST,
    RMEC_CAN_TX_USER_CANCEL,
    RMEC_CAN_TX_TIMEOUT,
    RMEC_CAN_TX_STOP,
    RMEC_CAN_TX_BUS_OFF,
    RMEC_CAN_TX_CONTROLLER_STOPPED,
} rmec_can_tx_stop_t;

typedef struct {
    rmec_can_ticket_t ticket;
    rmec_can_tx_outcome_t outcome;
    rmec_can_tx_stop_t stop_reason;
    bool controller_enqueued;
    bool controller_terminal;
    bool link_ack; /* Normal mode completion proves a CAN ACK, with no peer identity. */
} rmec_can_tx_result_t;

typedef enum {
    RMEC_CAN_NO_FAULT,
    RMEC_CAN_START_FAILED,
    RMEC_CAN_RX_OVERRUN,
    RMEC_CAN_RX_INVALID,
    RMEC_CAN_BUS_OFF,
    RMEC_CAN_ABORT_EXPIRED,
    RMEC_CAN_QUIESCE_FAILED,
    RMEC_CAN_TX_BACKEND_ERROR,
    RMEC_CAN_UNEXPECTED_INIT,
    RMEC_CAN_CLOCK_LOST,
} rmec_can_fault_t;

typedef struct {
    rmec_can_state_t state;
    rmec_can_fault_t last_fault;
    uint32_t generation;
    uint32_t rx_epoch;
    uint32_t rx_overrun_events; /* Observed latches. The number of lost frames is unknown. */
} rmec_can_diagnostics_t;

typedef struct {
    rmec_can_frame_t frame;
    uint32_t generation;
    uint32_t rx_epoch;
} rmec_can_rx_result_t;

/* Private state in public storage. Initialize with {0} and keep at one address.
 * A by-value copy cannot operate or release the original controller. */
typedef struct {
    const rmec_can_binding_t *binding;
    rmec_can_diagnostics_t diagnostics;
    rmec_can_mode_t mode;
    rmec_can_frame_t tx_frame;
    rmec_can_tx_result_t tx_result;
    uint32_t submitted_at;
    uint32_t wait_ms;
    uint32_t abort_at;
    bool tx_pending;
    bool tx_ready;
    bool quiesced;
    bool rx_resync;
} rmec_can_instance_t;

rmec_status_t rmec_can_instance_init(rmec_can_instance_t *instance, const rmec_can_binding_t *binding);
rmec_status_t rmec_can_instance_start(rmec_can_instance_t *instance, const rmec_can_config_t *config);
/* stop also confirms isolation after a fault. A faulted instance must be deinitialized before restart. */
rmec_status_t rmec_can_instance_stop(rmec_can_instance_t *instance);
rmec_status_t rmec_can_instance_deinit(rmec_can_instance_t *instance);

/* Submit copies the frame. An occupied TX slot returns BUSY without advancing
 * the existing request. Service can enqueue an accepted request on a subsequent call.
 * now_ms is monotonic modulo 2^32, with wait_ms in 1..INT32_MAX. The task
 * services outstanding requests within that time domain, including during wrap. */
rmec_status_t rmec_can_instance_submit(rmec_can_instance_t *instance, const rmec_can_frame_t *frame,
                                      uint32_t now_ms, uint32_t wait_ms, rmec_can_ticket_t *ticket);
rmec_status_t rmec_can_instance_service(rmec_can_instance_t *instance, uint32_t now_ms);
/* A stale cancellation returns NOT_INITIALIZED on a running instance without
 * consuming hardware events or advancing another request.
 * RX overrun does not delay cancellation of a live ticket. OK acknowledges the
 * cancel request. Take the terminal result to learn its outcome. */
rmec_status_t rmec_can_instance_cancel(rmec_can_instance_t *instance, rmec_can_ticket_t ticket, uint32_t now_ms);
rmec_status_t rmec_can_instance_take_tx(rmec_can_instance_t *instance, rmec_can_tx_result_t *result);
/* BUSY means empty. During RX resync, NOT_INITIALIZED means a frame was discarded
 * or an empty boundary was re-established. HARDWARE indicates an observed fault. */
rmec_status_t rmec_can_instance_receive(rmec_can_instance_t *instance, rmec_can_rx_result_t *result);
rmec_status_t rmec_can_instance_diagnostics(const rmec_can_instance_t *instance, rmec_can_diagnostics_t *result);

#endif
