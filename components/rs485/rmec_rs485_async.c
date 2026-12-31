#include "rmec_rs485_backend.h"

#include <string.h>

static rmec_status_t check(const rmec_rs485_async_t *port)
{
    if (!port) { return RMEC_ERROR_INVALID_PARAM; }
    return port->binding && port->owner == port ? RMEC_OK : RMEC_ERROR_NOT_INITIALIZED;
}

static bool valid_binding(const rmec_rs485_binding_t *binding)
{
    if (!binding || !binding->hardware || !binding->ops ||
        binding->abort_window_ms == 0U || binding->abort_window_ms > INT32_MAX) {
        return false;
    }
    const rmec_rs485_backend_t *ops = binding->ops;
    return ops->claim && ops->release && ops->start && ops->quiesce &&
           ops->sample && ops->write && ops->receive;
}

static uint32_t advance_id(uint32_t value)
{
    return value == UINT32_MAX ? 1U : value + 1U;
}

rmec_status_t rmec_rs485_async_init(rmec_rs485_async_t *port, const rmec_rs485_binding_t *binding)
{
    if (!port || !valid_binding(binding)) { return RMEC_ERROR_INVALID_PARAM; }
    if (port->binding) { return RMEC_ERROR_BUSY; }
    const rmec_status_t status = binding->ops->claim(binding->hardware);
    if (status != RMEC_OK) { return status; }
    port->owner = port;
    port->binding = binding;
    port->state = RMEC_RS485_STOPPED;
    port->quiesced = true;
    return RMEC_OK;
}

rmec_status_t rmec_rs485_async_start(rmec_rs485_async_t *port, bool enable_tx)
{
    const rmec_status_t status = check(port);
    if (status != RMEC_OK) { return status; }
    if (port->state == RMEC_RS485_FAULTED) { return RMEC_ERROR_HARDWARE; }
    if (port->state != RMEC_RS485_STOPPED || port->result_ready) { return RMEC_ERROR_BUSY; }

    const rmec_rs485_binding_t *binding = port->binding;
    bool rolled_back = false;
    const rmec_status_t started = binding->ops->start(binding->hardware, enable_tx, &rolled_back);
    if (started != RMEC_OK) {
        port->quiesced = rolled_back;
        if (!rolled_back) {
            port->state = RMEC_RS485_FAULTED;
            port->gap |= RMEC_RS485_GAP_FAULT;
        }
        return started;
    }
    port->quiesced = false;
    port->generation = advance_id(port->generation);
    port->gap = RMEC_RS485_GAP_START;
    port->tx_enabled = enable_tx;
    port->state = RMEC_RS485_RUNNING;
    return RMEC_OK;
}

rmec_status_t rmec_rs485_async_submit(rmec_rs485_async_t *port, const uint8_t *data, size_t size,
                                    uint32_t now_ms, uint32_t timeout_ms,
                                    rmec_rs485_ticket_t *ticket)
{
    if (!data || !ticket || size == 0U || size > RMEC_RS485_TX_CAPACITY ||
        timeout_ms == 0U || timeout_ms > INT32_MAX) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    const rmec_status_t status = check(port);
    if (status != RMEC_OK) { return status; }
    if (port->state == RMEC_RS485_FAULTED) { return RMEC_ERROR_HARDWARE; }
    if (port->state == RMEC_RS485_STOPPING || port->pending || port->result_ready) {
        return RMEC_ERROR_BUSY;
    }
    if (port->state != RMEC_RS485_RUNNING) { return RMEC_ERROR_NOT_INITIALIZED; }
    if (!port->tx_enabled) { return RMEC_ERROR_NOT_SUPPORTED; }

    memcpy(port->tx, data, size);
    port->next_request = advance_id(port->next_request);
    port->result = (rmec_rs485_tx_result_t){
        .ticket = {port->generation, port->next_request},
        .size = size,
    };
    port->submitted_ms = now_ms;
    port->timeout_ms = timeout_ms;
    port->pending = true;
    *ticket = port->result.ticket;
    return RMEC_OK;
}

static void publish(rmec_rs485_async_t *port, rmec_rs485_tx_outcome_t outcome)
{
    port->result.outcome = outcome;
    port->pending = false;
    port->result_ready = true;
}

static rmec_status_t isolate(rmec_rs485_async_t *port, rmec_rs485_link_t *link)
{
    const rmec_rs485_binding_t *binding = port->binding;
    const rmec_status_t status = binding->ops->quiesce(binding->hardware, link);
    port->quiesced = status == RMEC_OK;
    return status;
}

static void enter_fault(rmec_rs485_async_t *port)
{
    port->state = RMEC_RS485_FAULTED;
    port->gap |= RMEC_RS485_GAP_FAULT;
}

static rmec_status_t isolate_fault(rmec_rs485_async_t *port)
{
    rmec_rs485_link_t link = {0};
    const bool isolated = isolate(port, &link) == RMEC_OK;
    port->quiesced = false; /* Recovery must independently confirm isolation. */
    enter_fault(port);
    if (port->pending) {
        port->result.link = link;
        port->result.isolation_confirmed = isolated;
        publish(port, RMEC_RS485_TX_FAULT);
    }
    return RMEC_ERROR_HARDWARE;
}

static rmec_status_t stop_if_drained(rmec_rs485_async_t *port)
{
    if (port->state != RMEC_RS485_STOPPING) { return RMEC_OK; }
    if (port->pending) { return RMEC_ERROR_BUSY; }
    rmec_rs485_link_t link = {0};
    const rmec_status_t status = isolate(port, &link);
    if (status == RMEC_OK) {
        port->state = RMEC_RS485_STOPPED;
    } else {
        enter_fault(port);
    }
    return status;
}

static rmec_status_t progress(rmec_rs485_async_t *port, uint32_t now_ms,
                              rmec_rs485_end_reason_t requested)
{
    if (!port->pending) { return stop_if_drained(port); }

    const rmec_rs485_binding_t *binding = port->binding;
    rmec_rs485_tx_result_t *tx = &port->result;
    const rmec_rs485_sample_t sample = binding->ops->sample(binding->hardware);
    /* Before the first TDR write, even a stalled or cancelled request must be in RX. */
    if (sample.hardware_fault || (tx->loaded == 0U && sample.link.de != RMEC_RS485_DE_LOW)) {
        return isolate_fault(port);
    }
    tx->link = sample.link;
    if (sample.tc && tx->loaded > 0U) { tx->tc_prefix = tx->loaded; }
    const bool rx_ready = sample.link.de == RMEC_RS485_DE_LOW && sample.link.usart_rx_enabled;
    tx->rx_turnaround_observed = tx->loaded > 0U && tx->tc_prefix == tx->loaded && rx_ready;

    if (tx->loaded == tx->size && tx->rx_turnaround_observed) {
        publish(port, RMEC_RS485_TX_COMPLETE);
        return stop_if_drained(port);
    }

    if (tx->end_requested == RMEC_RS485_END_NONE) {
        if (now_ms - port->submitted_ms >= port->timeout_ms) {
            tx->end_requested = RMEC_RS485_END_TIMEOUT;
            port->abort_from_ms = port->submitted_ms + port->timeout_ms;
        } else if (requested != RMEC_RS485_END_NONE) {
            tx->end_requested = requested;
            port->abort_from_ms = now_ms;
        }
    }

    if (tx->end_requested != RMEC_RS485_END_NONE) {
        if (tx->loaded == 0U || tx->rx_turnaround_observed) {
            publish(port, RMEC_RS485_TX_INTERRUPTED);
        } else if (now_ms - port->abort_from_ms >= binding->abort_window_ms) {
            return isolate_fault(port);
        }
    } else if (tx->loaded < tx->size && sample.tx_ready) {
        const bool first = tx->loaded == 0U;
        if (first) {
            port->gap |= RMEC_RS485_GAP_TX;
        }
        port->gap |= binding->ops->write(binding->hardware, port->tx[tx->loaded], first || rx_ready);
        ++tx->loaded;
        tx->rx_turnaround_observed = false;
    }
    return stop_if_drained(port);
}

rmec_status_t rmec_rs485_async_service(rmec_rs485_async_t *port, uint32_t now_ms)
{
    const rmec_status_t status = check(port);
    if (status != RMEC_OK) { return status; }
    if (port->state == RMEC_RS485_FAULTED) { return RMEC_ERROR_HARDWARE; }
    if (port->state == RMEC_RS485_STOPPED) { return RMEC_ERROR_NOT_INITIALIZED; }
    return progress(port, now_ms, RMEC_RS485_END_NONE);
}

rmec_status_t rmec_rs485_async_cancel(rmec_rs485_async_t *port, rmec_rs485_ticket_t ticket,
                                    uint32_t now_ms)
{
    const rmec_status_t status = check(port);
    if (status != RMEC_OK) { return status; }
    if ((!port->pending && !port->result_ready) ||
        ticket.generation != port->result.ticket.generation ||
        ticket.request != port->result.ticket.request) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (!port->pending) { return RMEC_ERROR_BUSY; }
    const rmec_status_t progressed = progress(port, now_ms, RMEC_RS485_END_CANCEL);
    return progressed == RMEC_ERROR_BUSY ? RMEC_OK : progressed;
}

rmec_status_t rmec_rs485_async_stop(rmec_rs485_async_t *port, uint32_t now_ms)
{
    const rmec_status_t status = check(port);
    if (status != RMEC_OK) { return status; }
    if (port->state == RMEC_RS485_FAULTED) { return RMEC_ERROR_HARDWARE; }
    if (port->state == RMEC_RS485_STOPPED) { return RMEC_OK; }
    if (port->state == RMEC_RS485_RUNNING) {
        port->state = RMEC_RS485_STOPPING;
        port->gap |= RMEC_RS485_GAP_STOP;
    }
    return progress(port, now_ms, RMEC_RS485_END_STOP);
}

rmec_status_t rmec_rs485_async_recover_quiesce(rmec_rs485_async_t *port)
{
    const rmec_status_t status = check(port);
    if (status != RMEC_OK) { return status; }
    if (port->state != RMEC_RS485_FAULTED) { return RMEC_ERROR_BUSY; }
    rmec_rs485_link_t link = {0};
    return isolate(port, &link);
}

rmec_status_t rmec_rs485_async_deinit(rmec_rs485_async_t *port)
{
    const rmec_status_t status = check(port);
    if (status != RMEC_OK) { return status; }
    if (port->pending || port->result_ready) { return RMEC_ERROR_BUSY; }
    if (port->state == RMEC_RS485_FAULTED && !port->quiesced) { return RMEC_ERROR_HARDWARE; }
    if (!port->quiesced) { return RMEC_ERROR_BUSY; }

    port->binding->ops->release(port->binding->hardware);
    port->binding = NULL;
    port->owner = NULL;
    port->gap = 0U;
    port->state = RMEC_RS485_UNINITIALIZED;
    return RMEC_OK;
}

rmec_status_t rmec_rs485_async_take_result(rmec_rs485_async_t *port, rmec_rs485_tx_result_t *result)
{
    if (!result) { return RMEC_ERROR_INVALID_PARAM; }
    const rmec_status_t status = check(port);
    if (status != RMEC_OK) { return status; }
    if (!port->result_ready) { return RMEC_ERROR_BUSY; }
    *result = port->result;
    port->result_ready = false;
    return RMEC_OK;
}

rmec_status_t rmec_rs485_async_receive(rmec_rs485_async_t *port, rmec_rs485_rx_event_t *event)
{
    if (!event) { return RMEC_ERROR_INVALID_PARAM; }
    const rmec_status_t status = check(port);
    if (status != RMEC_OK) { return status; }
    if (port->gap) {
        *event = (rmec_rs485_rx_event_t){.generation = port->generation, .gap = port->gap};
        port->gap = 0U;
        return RMEC_OK;
    }
    if (port->state == RMEC_RS485_FAULTED) { return RMEC_ERROR_HARDWARE; }
    if (port->state != RMEC_RS485_RUNNING) { return RMEC_ERROR_NOT_INITIALIZED; }
    if (port->pending && port->result.loaded > 0U) { return RMEC_ERROR_BUSY; }
    rmec_rs485_rx_event_t received = {.generation = port->generation};
    const rmec_rs485_binding_t *binding = port->binding;
    const rmec_status_t read = binding->ops->receive(binding->hardware, port->tx_enabled, &received);
    if (read == RMEC_ERROR_HARDWARE) { return isolate_fault(port); }
    if (read == RMEC_OK) { *event = received; }
    return read;
}
