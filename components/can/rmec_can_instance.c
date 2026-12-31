#include <stddef.h>

#include "rmec_can_backend.h"

enum { ABORT_WAIT_MS = 10 };

bool rmec_can_claim_acquire(rmec_can_claim_t *claim, const void *owner)
{
    const void *expected = NULL;
    return atomic_compare_exchange_strong(&claim->owner, &expected, owner);
}

bool rmec_can_claim_owned(const rmec_can_claim_t *claim, const void *owner)
{
    return atomic_load(&claim->owner) == owner;
}

static uint32_t next_id(uint32_t previous)
{
    return previous == UINT32_MAX ? 1U : previous + 1U;
}

static bool owns_controller(const rmec_can_instance_t *instance)
{
    return instance->binding != NULL && rmec_can_claim_owned(instance->binding->claim, instance);
}

static rmec_status_t ready(const rmec_can_instance_t *instance)
{
    if (instance == NULL) { return RMEC_ERROR_INVALID_PARAM; }
    if (!owns_controller(instance)) { return RMEC_ERROR_NOT_INITIALIZED; }
    if (instance->diagnostics.state == RMEC_CAN_FAULTED) { return RMEC_ERROR_HARDWARE; }
    return instance->diagnostics.state == RMEC_CAN_RUNNING ? RMEC_OK : RMEC_ERROR_NOT_INITIALIZED;
}

static void break_rx(rmec_can_instance_t *instance)
{
    instance->diagnostics.rx_epoch = next_id(instance->diagnostics.rx_epoch);
    instance->rx_resync = true;
}

static void finish(rmec_can_instance_t *instance, rmec_can_tx_outcome_t outcome, bool terminal)
{
    instance->tx_result.outcome = outcome;
    instance->tx_result.controller_terminal = terminal;
    instance->tx_result.link_ack = outcome == RMEC_CAN_TX_SENT && instance->mode == RMEC_CAN_ACTIVE;
    instance->tx_pending = false;
    instance->tx_ready = true;
}

static void harvest(rmec_can_instance_t *instance)
{
    if (!instance->tx_pending || !instance->tx_result.controller_enqueued) { return; }
    const rmec_can_binding_t *binding = instance->binding;
    switch (binding->backend->tx_state(binding->context)) {
    case RMEC_CAN_HW_PENDING: break;
    case RMEC_CAN_HW_SENT: finish(instance, RMEC_CAN_TX_SENT, true); break;
    case RMEC_CAN_HW_CANCELLED: finish(instance, RMEC_CAN_TX_CANCELLED, true); break;
    case RMEC_CAN_HW_FAILED: finish(instance, RMEC_CAN_TX_FAILED, true); break;
    case RMEC_CAN_HW_UNCONFIRMED: finish(instance, RMEC_CAN_TX_UNCONFIRMED, true); break;
    }
}

static bool quiesce(rmec_can_instance_t *instance)
{
    const rmec_can_binding_t *binding = instance->binding;
    const bool quiet = binding->backend->quiesce(binding->context);
    harvest(instance);
    if (instance->tx_pending) {
        rmec_can_tx_outcome_t outcome = RMEC_CAN_TX_CANCELLED;
        if (instance->tx_result.controller_enqueued) {
            outcome = quiet ? RMEC_CAN_TX_UNCONFIRMED : RMEC_CAN_TX_FAULT;
        }
        finish(instance, outcome, false);
    }
    return quiet;
}

static void fail_running(rmec_can_instance_t *instance, rmec_can_fault_t fault, rmec_can_tx_stop_t reason)
{
    if (instance->tx_pending && instance->tx_result.stop_reason == RMEC_CAN_TX_NO_STOP_REQUEST) {
        instance->tx_result.stop_reason = reason;
    }
    break_rx(instance);
    instance->diagnostics.last_fault = fault;
    instance->diagnostics.state = RMEC_CAN_FAULTED;
    /* Isolate immediately. An explicit stop must confirm the faulted instance before release. */
    (void)quiesce(instance);
}

static unsigned int observe(rmec_can_instance_t *instance)
{
    const rmec_can_binding_t *binding = instance->binding;
    harvest(instance);
    const unsigned int events = binding->backend->events(binding->context);
    if ((events & RMEC_CAN_HW_RX_OVERRUN) != 0U) {
        if (instance->diagnostics.rx_overrun_events != UINT32_MAX) { ++instance->diagnostics.rx_overrun_events; }
        instance->diagnostics.last_fault = RMEC_CAN_RX_OVERRUN;
        break_rx(instance);
    }
    if ((events & RMEC_CAN_HW_BUS_OFF) != 0U) {
        fail_running(instance, RMEC_CAN_BUS_OFF, RMEC_CAN_TX_BUS_OFF);
    } else if ((events & RMEC_CAN_HW_CLOCK_LOST) != 0U) {
        fail_running(instance, RMEC_CAN_CLOCK_LOST, RMEC_CAN_TX_CONTROLLER_STOPPED);
    } else if ((events & RMEC_CAN_HW_INIT) != 0U) {
        fail_running(instance, RMEC_CAN_UNEXPECTED_INIT, RMEC_CAN_TX_CONTROLLER_STOPPED);
    }
    return events;
}

rmec_status_t rmec_can_instance_init(rmec_can_instance_t *instance, const rmec_can_binding_t *binding)
{
    if (instance == NULL || binding == NULL || binding->claim == NULL || binding->backend == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    const rmec_can_backend_t *backend = binding->backend;
    if (backend->start == NULL || backend->quiesce == NULL || backend->events == NULL || backend->receive == NULL ||
        backend->enqueue == NULL || backend->tx_state == NULL || backend->abort == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (instance->binding != NULL || !rmec_can_claim_acquire(binding->claim, instance)) { return RMEC_ERROR_BUSY; }
    instance->binding = binding;
    instance->diagnostics.state = RMEC_CAN_STOPPED;
    instance->quiesced = true;
    return RMEC_OK;
}

rmec_status_t rmec_can_instance_start(rmec_can_instance_t *instance, const rmec_can_config_t *config)
{
    if (instance == NULL) { return RMEC_ERROR_INVALID_PARAM; }
    if (!owns_controller(instance)) { return RMEC_ERROR_NOT_INITIALIZED; }
    if (instance->diagnostics.state == RMEC_CAN_FAULTED) { return RMEC_ERROR_HARDWARE; }
    if (instance->diagnostics.state != RMEC_CAN_STOPPED || instance->tx_ready) { return RMEC_ERROR_BUSY; }
    if (config == NULL || config->filter_id > 0x7ffU || config->filter_mask > 0x7ffU ||
        (config->mode != RMEC_CAN_SILENT && config->mode != RMEC_CAN_ACTIVE &&
         config->mode != RMEC_CAN_INTERNAL_LOOPBACK)) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    const rmec_can_binding_t *binding = instance->binding;
    const rmec_status_t started = binding->backend->start(binding->context, config);
    if (started != RMEC_OK) {
        instance->diagnostics.last_fault = RMEC_CAN_START_FAILED;
        if (!quiesce(instance)) {
            instance->quiesced = false;
            instance->diagnostics.state = RMEC_CAN_FAULTED;
        }
        return started;
    }
    instance->diagnostics.state = RMEC_CAN_RUNNING;
    instance->diagnostics.generation = next_id(instance->diagnostics.generation);
    instance->diagnostics.last_fault = RMEC_CAN_NO_FAULT;
    instance->mode = config->mode;
    instance->quiesced = false;
    break_rx(instance);
    /* Start has established an empty hardware FIFO for the new generation. */
    instance->rx_resync = false;
    return RMEC_OK;
}

rmec_status_t rmec_can_instance_stop(rmec_can_instance_t *instance)
{
    if (instance == NULL) { return RMEC_ERROR_INVALID_PARAM; }
    if (!owns_controller(instance)) { return RMEC_ERROR_NOT_INITIALIZED; }
    if (instance->quiesced) { return RMEC_OK; }
    if (instance->diagnostics.state == RMEC_CAN_RUNNING) {
        (void)observe(instance);
        if (instance->diagnostics.state == RMEC_CAN_RUNNING) { break_rx(instance); }
    }
    if (instance->tx_pending && instance->tx_result.stop_reason == RMEC_CAN_TX_NO_STOP_REQUEST) {
        instance->tx_result.stop_reason = RMEC_CAN_TX_STOP;
    }
    instance->quiesced = quiesce(instance);
    if (!instance->quiesced) {
        if (instance->diagnostics.state != RMEC_CAN_FAULTED) {
            instance->diagnostics.last_fault = RMEC_CAN_QUIESCE_FAILED;
        }
        instance->diagnostics.state = RMEC_CAN_FAULTED;
        return RMEC_ERROR_HARDWARE;
    }
    if (instance->diagnostics.state != RMEC_CAN_FAULTED) { instance->diagnostics.state = RMEC_CAN_STOPPED; }
    return RMEC_OK;
}

rmec_status_t rmec_can_instance_deinit(rmec_can_instance_t *instance)
{
    if (instance == NULL) { return RMEC_ERROR_INVALID_PARAM; }
    if (!owns_controller(instance)) { return RMEC_ERROR_NOT_INITIALIZED; }
    if (!instance->quiesced || instance->tx_ready) { return RMEC_ERROR_BUSY; }
    rmec_can_claim_t *claim = instance->binding->claim;
    instance->binding = NULL;
    instance->diagnostics.state = RMEC_CAN_UNINITIALIZED;
    atomic_store(&claim->owner, NULL);
    return RMEC_OK;
}

static void begin_abort(rmec_can_instance_t *instance, rmec_can_tx_stop_t reason, uint32_t now_ms)
{
    instance->tx_result.stop_reason = reason;
    if (instance->tx_result.controller_enqueued) {
        const rmec_can_binding_t *binding = instance->binding;
        instance->abort_at = now_ms;
        binding->backend->abort(binding->context);
        harvest(instance);
    } else {
        finish(instance, RMEC_CAN_TX_CANCELLED, false);
    }
}

static void check_timeout(rmec_can_instance_t *instance, uint32_t now_ms)
{
    if (!instance->tx_pending) { return; }
    if (instance->tx_result.stop_reason == RMEC_CAN_TX_NO_STOP_REQUEST) {
        if (now_ms - instance->submitted_at >= instance->wait_ms) {
            begin_abort(instance, RMEC_CAN_TX_TIMEOUT, now_ms);
        }
    } else if (now_ms - instance->abort_at >= ABORT_WAIT_MS) {
        fail_running(instance, RMEC_CAN_ABORT_EXPIRED, RMEC_CAN_TX_TIMEOUT);
    }
}

static rmec_status_t update_running(rmec_can_instance_t *instance, uint32_t now_ms, bool enqueue)
{
    const unsigned int events = observe(instance);
    if (instance->diagnostics.state != RMEC_CAN_RUNNING) { return RMEC_ERROR_HARDWARE; }
    check_timeout(instance, now_ms);
    if (instance->diagnostics.state != RMEC_CAN_RUNNING) { return RMEC_ERROR_HARDWARE; }
    /* Preserve RX resynchronization without delaying revocation of pending TX. */
    if (enqueue && events != 0U) { return RMEC_ERROR_HARDWARE; }
    if (enqueue && instance->tx_pending && !instance->tx_result.controller_enqueued) {
        const rmec_can_binding_t *binding = instance->binding;
        const rmec_status_t posted = binding->backend->enqueue(binding->context, &instance->tx_frame);
        if (posted == RMEC_OK) {
            instance->tx_result.controller_enqueued = true;
            harvest(instance);
        } else if (posted != RMEC_ERROR_BUSY) {
            finish(instance, RMEC_CAN_TX_FAULT, false);
            (void)observe(instance);
            if (instance->diagnostics.state == RMEC_CAN_RUNNING) {
                fail_running(instance, RMEC_CAN_TX_BACKEND_ERROR, RMEC_CAN_TX_NO_STOP_REQUEST);
            }
            return RMEC_ERROR_HARDWARE;
        }
    }
    return RMEC_OK;
}

rmec_status_t rmec_can_instance_submit(rmec_can_instance_t *instance, const rmec_can_frame_t *frame,
                                      uint32_t now_ms, uint32_t wait_ms, rmec_can_ticket_t *ticket)
{
    if (frame == NULL || ticket == NULL || frame->id > 0x7ffU || frame->length > 8U ||
        wait_ms == 0U || wait_ms > INT32_MAX) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    const rmec_status_t status = ready(instance);
    if (status != RMEC_OK) { return status; }
    if (instance->tx_pending || instance->tx_ready) { return RMEC_ERROR_BUSY; }
    if (observe(instance) != 0U) { return RMEC_ERROR_HARDWARE; }
    if (instance->mode == RMEC_CAN_SILENT) { return RMEC_ERROR_NOT_SUPPORTED; }
    instance->tx_frame = *frame;
    instance->submitted_at = now_ms;
    instance->wait_ms = wait_ms;
    instance->tx_result = (rmec_can_tx_result_t){.ticket = {
        .generation = instance->diagnostics.generation, .request = next_id(instance->tx_result.ticket.request)}};
    instance->tx_pending = true;
    *ticket = instance->tx_result.ticket;
    return RMEC_OK;
}

rmec_status_t rmec_can_instance_service(rmec_can_instance_t *instance, uint32_t now_ms)
{
    const rmec_status_t status = ready(instance);
    return status == RMEC_OK ? update_running(instance, now_ms, true) : status;
}

rmec_status_t rmec_can_instance_cancel(rmec_can_instance_t *instance, rmec_can_ticket_t ticket, uint32_t now_ms)
{
    const rmec_status_t status = ready(instance);
    if (status != RMEC_OK) { return status; }
    if (!instance->tx_pending || ticket.generation != instance->tx_result.ticket.generation ||
        ticket.request != instance->tx_result.ticket.request) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    const rmec_status_t updated = update_running(instance, now_ms, false);
    if (updated != RMEC_OK) { return updated; }
    if (!instance->tx_pending) { return RMEC_ERROR_NOT_INITIALIZED; }
    if (instance->tx_result.stop_reason != RMEC_CAN_TX_NO_STOP_REQUEST) { return RMEC_ERROR_BUSY; }
    begin_abort(instance, RMEC_CAN_TX_USER_CANCEL, now_ms);
    return RMEC_OK;
}

rmec_status_t rmec_can_instance_take_tx(rmec_can_instance_t *instance, rmec_can_tx_result_t *result)
{
    if (instance == NULL || result == NULL) { return RMEC_ERROR_INVALID_PARAM; }
    if (!owns_controller(instance)) { return RMEC_ERROR_NOT_INITIALIZED; }
    if (!instance->tx_ready) { return RMEC_ERROR_BUSY; }
    *result = instance->tx_result;
    instance->tx_ready = false;
    return RMEC_OK;
}

rmec_status_t rmec_can_instance_receive(rmec_can_instance_t *instance, rmec_can_rx_result_t *result)
{
    if (result == NULL) { return RMEC_ERROR_INVALID_PARAM; }
    const rmec_status_t status = ready(instance);
    if (status != RMEC_OK) { return status; }
    if (observe(instance) != 0U) { return RMEC_ERROR_HARDWARE; }
    rmec_can_frame_t frame = {0};
    const rmec_can_binding_t *binding = instance->binding;
    const rmec_status_t received = binding->backend->receive(binding->context, &frame);
    if (observe(instance) != 0U) { return RMEC_ERROR_HARDWARE; }
    if (received != RMEC_OK && received != RMEC_ERROR_BUSY) {
        instance->diagnostics.last_fault = RMEC_CAN_RX_INVALID;
        break_rx(instance);
        return received;
    }
    if (instance->rx_resync) {
        if (received == RMEC_ERROR_BUSY) { instance->rx_resync = false; }
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    if (received == RMEC_OK) {
        *result = (rmec_can_rx_result_t){.frame = frame, .generation = instance->diagnostics.generation,
                                        .rx_epoch = instance->diagnostics.rx_epoch};
    }
    return received;
}

rmec_status_t rmec_can_instance_diagnostics(const rmec_can_instance_t *instance, rmec_can_diagnostics_t *result)
{
    if (instance == NULL || result == NULL) { return RMEC_ERROR_INVALID_PARAM; }
    if (instance->binding && !owns_controller(instance)) { return RMEC_ERROR_NOT_INITIALIZED; }
    *result = instance->diagnostics;
    return RMEC_OK;
}
