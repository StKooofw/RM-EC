#include "rmec_uart_async_backend.h"

static uintptr_t lock_uart(const rmec_uart_async_t *uart)
{
    return uart->binding->backend->enter_critical();
}

static void unlock_uart(const rmec_uart_async_t *uart, uintptr_t mask)
{
    uart->binding->backend->exit_critical(mask);
}

static rmec_status_t check_context(const rmec_uart_async_t *uart, bool needs_active_scheduler)
{
    if (uart == NULL || uart->binding == NULL || uart->binding->backend == NULL ||
        uart->binding->backend->context_status == NULL ||
        uart->binding->backend->enter_critical == NULL ||
        uart->binding->backend->exit_critical == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    return uart->binding->backend->context_status(needs_active_scheduler);
}

static bool valid_profile(const rmec_uart_async_profile_t *profile)
{
    return profile != NULL && profile->baud_rate != 0U && profile->directions != 0U &&
           (profile->directions & ~(uint32_t)(RMEC_UART_ASYNC_RX | RMEC_UART_ASYNC_TX)) == 0U &&
           profile->data_bits >= 7U && profile->data_bits <= 9U &&
           (profile->stop_bits == 1U || profile->stop_bits == 2U) &&
           (profile->parity == RMEC_UART_PARITY_NONE || profile->parity == RMEC_UART_PARITY_EVEN ||
            profile->parity == RMEC_UART_PARITY_ODD) &&
           (!profile->rx_idle || (profile->directions & RMEC_UART_ASYNC_RX) != 0U);
}

static bool valid_binding(const rmec_uart_async_t *uart)
{
    const rmec_uart_async_backend_t *backend = uart->binding->backend;
    return uart->binding->claim != NULL && uart->rx_slots != NULL && uart->rx_capacity != 0U &&
           uart->binding->capabilities.directions == RMEC_UART_ASYNC_RX &&
           backend->now_ms != NULL && backend->configure != NULL && backend->prepare_rx != NULL &&
           backend->enable_irq != NULL && backend->stop != NULL && backend->release != NULL;
}

/* Called while locked. Counts only bytes that were still owned by the ring. */
static uint32_t discard_rx(rmec_uart_async_t *uart)
{
    const uint32_t dropped = uart->rx_bytes;
    uart->rx_read = 0;
    uart->rx_write = 0;
    uart->rx_events = 0;
    uart->rx_bytes = 0;
    uart->status.rx_known_dropped += dropped;
    return dropped;
}

static void report_gap(rmec_uart_async_t *uart, uint32_t reasons, uint32_t known_dropped,
                       bool unknown_loss, uint32_t timestamp_ms)
{
    const uint32_t queued_dropped = discard_rx(uart);
    rmec_uart_async_status_t *status = &uart->status;
    ++status->rx_generation;
    ++status->rx_gaps;
    status->rx_known_dropped += known_dropped;
    status->rx_unknown_loss_events += unknown_loss;
    status->last_gap_reasons = reasons;
    status->gap_counts.overrun += (reasons & RMEC_UART_ASYNC_GAP_OVERRUN) != 0U;
    status->gap_counts.framing += (reasons & RMEC_UART_ASYNC_GAP_FRAMING) != 0U;
    status->gap_counts.noise += (reasons & RMEC_UART_ASYNC_GAP_NOISE) != 0U;
    status->gap_counts.parity += (reasons & RMEC_UART_ASYNC_GAP_PARITY) != 0U;
    status->gap_counts.overflow += (reasons & RMEC_UART_ASYNC_GAP_OVERFLOW) != 0U;
    status->gap_counts.ambiguous += (reasons & RMEC_UART_ASYNC_GAP_AMBIGUOUS) != 0U;
    status->gap_counts.hardware += (reasons & RMEC_UART_ASYNC_GAP_HARDWARE) != 0U;

    if (!uart->gap_pending) {
        uart->gap = (rmec_uart_async_event_t){.type = RMEC_UART_ASYNC_GAP};
    }
    uart->gap.timestamp_ms = timestamp_ms;
    uart->gap.rx_generation = status->rx_generation;
    uart->gap.gap_reasons |= reasons;
    uart->gap.known_dropped += queued_dropped + known_dropped;
    uart->gap.unknown_loss = uart->gap.unknown_loss || unknown_loss;
    uart->gap_pending = true;
}

static void fault_running_rx(rmec_uart_async_t *uart, rmec_status_t failure, uint32_t reasons,
                             uint32_t known_dropped, bool unknown_loss, uint32_t timestamp_ms)
{
    report_gap(uart, reasons | RMEC_UART_ASYNC_GAP_HARDWARE, known_dropped, unknown_loss,
               timestamp_ms);
    uart->status.fault_status = failure;
    uart->status.state = RMEC_UART_ASYNC_FAULTED;
}

rmec_status_t rmec_uart_async_init(rmec_uart_async_t *uart, const rmec_uart_async_profile_t *profile)
{
    if (!valid_profile(profile)) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    const rmec_status_t context = check_context(uart, false);
    if (context != RMEC_OK) {
        return context;
    }
    if (!valid_binding(uart)) {
        return RMEC_ERROR_INVALID_PARAM;
    }

    const rmec_uart_async_binding_t *binding = uart->binding;
    const bool supported = (profile->directions & ~binding->capabilities.directions) == 0U &&
                           (!profile->rx_idle || binding->capabilities.rx_idle) &&
                           profile->data_bits <= 8U;
    uintptr_t mask = lock_uart(uart);
    if (binding->claim->owner != NULL) {
        unlock_uart(uart, mask);
        return RMEC_ERROR_BUSY;
    }
    if (uart->status.state != RMEC_UART_ASYNC_UNINITIALIZED) {
        unlock_uart(uart, mask);
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    if (!supported) {
        unlock_uart(uart, mask);
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    binding->claim->owner = uart;
    unlock_uart(uart, mask);

    const rmec_status_t result = binding->backend->configure(binding->hardware, profile);
    mask = lock_uart(uart);
    if (result == RMEC_OK) {
        uart->profile = *profile;
        uart->status.configured_directions = profile->directions;
        uart->status.state = RMEC_UART_ASYNC_STOPPED;
    } else if (result == RMEC_ERROR_HARDWARE) {
        uart->status.state = RMEC_UART_ASYNC_FAULTED;
        uart->status.fault_status = result;
    } else {
        binding->claim->owner = NULL;
    }
    unlock_uart(uart, mask);
    return result;
}

/* Called while locked. A copied descriptor still points at the live RX ring. */
static rmec_uart_async_state_t state_for_claim(const rmec_uart_async_t *uart,
                                              const rmec_uart_async_claim_t *claim)
{
    return claim->owner == uart ? uart->status.state : RMEC_UART_ASYNC_UNINITIALIZED;
}

static rmec_uart_async_state_t owned_state(const rmec_uart_async_t *uart)
{
    const rmec_uart_async_claim_t *claim = uart->binding->claim;
    return claim != NULL ? state_for_claim(uart, claim) : RMEC_UART_ASYNC_UNINITIALIZED;
}

rmec_status_t rmec_uart_async_start(rmec_uart_async_t *uart)
{
    const rmec_status_t context = check_context(uart, true);
    if (context != RMEC_OK) {
        return context;
    }
    const uintptr_t mask = lock_uart(uart);
    const rmec_uart_async_state_t state = owned_state(uart);
    unlock_uart(uart, mask);
    if (state == RMEC_UART_ASYNC_UNINITIALIZED) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    if (state == RMEC_UART_ASYNC_RUNNING) {
        return RMEC_ERROR_BUSY;
    }
    if (state == RMEC_UART_ASYNC_FAULTED) {
        return RMEC_ERROR_HARDWARE;
    }

    const rmec_uart_async_binding_t *binding = uart->binding;
    const rmec_status_t result = binding->backend->prepare_rx(binding->hardware);
    const uintptr_t publish_mask = lock_uart(uart);
    if (result == RMEC_OK) {
        ++uart->status.run_generation;
        ++uart->status.rx_generation;
        uart->status.state = RMEC_UART_ASYNC_RUNNING;
    } else if (result == RMEC_ERROR_HARDWARE) {
        uart->status.state = RMEC_UART_ASYNC_FAULTED;
        uart->status.fault_status = result;
    }
    unlock_uart(uart, publish_mask);
    if (result == RMEC_OK) {
        binding->backend->enable_irq(binding->hardware);
    }
    return result;
}

rmec_status_t rmec_uart_async_get_status(const rmec_uart_async_t *uart,
                                        rmec_uart_async_status_t *status)
{
    if (status == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    const rmec_status_t context = check_context(uart, false);
    if (context == RMEC_OK) {
        const uintptr_t mask = lock_uart(uart);
        if (owned_state(uart) != uart->status.state) {
            unlock_uart(uart, mask);
            return RMEC_ERROR_NOT_INITIALIZED;
        }
        *status = uart->status;
        status->rx_pending_bytes = uart->rx_bytes;
        status->rx_idle_pending = uart->rx_events > uart->rx_bytes;
        const rmec_uart_async_backend_t *backend = uart->binding->backend;
        status->rx_fifo_pending = status->state == RMEC_UART_ASYNC_RUNNING &&
            backend->rx_fifo_pending != NULL && backend->rx_fifo_pending(uart->binding->hardware);
        unlock_uart(uart, mask);
        status->capabilities = uart->binding->capabilities;
    }
    return context;
}

rmec_status_t rmec_uart_async_stop(rmec_uart_async_t *uart)
{
    const rmec_status_t context = check_context(uart, false);
    if (context != RMEC_OK) {
        return context;
    }
    const uintptr_t mask = lock_uart(uart);
    const rmec_uart_async_state_t state = owned_state(uart);
    unlock_uart(uart, mask);
    if (state == RMEC_UART_ASYNC_UNINITIALIZED) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    if (state == RMEC_UART_ASYNC_STOPPED) {
        return RMEC_OK;
    }

    const rmec_uart_async_binding_t *binding = uart->binding;
    const rmec_status_t result = binding->backend->stop(binding->hardware);
    const uint32_t timestamp_ms = result == RMEC_OK ? 0U : binding->backend->now_ms(binding->hardware);
    const uintptr_t finish_mask = lock_uart(uart);
    /* An IRQ could have faulted the port before stop masked it. Preserve that cause. */
    if (owned_state(uart) == RMEC_UART_ASYNC_RUNNING) {
        if (result == RMEC_OK) {
            discard_rx(uart);
            uart->gap_pending = false;
            ++uart->status.rx_generation;
            uart->status.state = RMEC_UART_ASYNC_STOPPED;
        } else {
            fault_running_rx(uart, result, 0, 0, true, timestamp_ms);
        }
    }
    unlock_uart(uart, finish_mask);
    return result;
}

rmec_status_t rmec_uart_async_deinit(rmec_uart_async_t *uart)
{
    const rmec_status_t context = check_context(uart, false);
    if (context != RMEC_OK) {
        return context;
    }
    const uintptr_t mask = lock_uart(uart);
    const rmec_uart_async_state_t state = owned_state(uart);
    unlock_uart(uart, mask);
    if (state == RMEC_UART_ASYNC_UNINITIALIZED) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    if (state == RMEC_UART_ASYNC_RUNNING) {
        return RMEC_ERROR_BUSY;
    }

    const rmec_uart_async_binding_t *binding = uart->binding;
    const rmec_status_t result = binding->backend->release(binding->hardware);
    const uintptr_t finish_mask = lock_uart(uart);
    if (result == RMEC_OK) {
        binding->claim->owner = NULL;
        uart->gap_pending = false;
        uart->status = (rmec_uart_async_status_t){
            .run_generation = uart->status.run_generation,
            .rx_generation = uart->status.rx_generation,
        };
    } else if (uart->status.state != RMEC_UART_ASYNC_FAULTED) {
        uart->status.state = RMEC_UART_ASYNC_FAULTED;
        uart->status.fault_status = result;
    }
    unlock_uart(uart, finish_mask);
    return result;
}

static uint32_t next_slot(const rmec_uart_async_t *uart, uint32_t index)
{
    ++index;
    return index == uart->rx_capacity ? 0U : index;
}

rmec_status_t rmec_uart_async_rx_drain(rmec_uart_async_t *uart, rmec_uart_async_event_t *out,
                                      size_t capacity, size_t *count)
{
    if (count == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    *count = 0;
    if (capacity != 0U && out == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    const rmec_status_t context = check_context(uart, true);
    if (context != RMEC_OK) {
        return context;
    }

    const rmec_uart_async_backend_t *backend = uart->binding->backend;
    /* The claim address is fixed. Read its owner under the lock for each event. */
    const rmec_uart_async_claim_t *claim = uart->binding->claim;
    if (claim == NULL) { return RMEC_ERROR_NOT_INITIALIZED; }

    size_t used = 0U;
    rmec_status_t result = RMEC_OK;
    do {
        const uintptr_t mask = backend->enter_critical();
        rmec_uart_async_state_t state = state_for_claim(uart, claim);
        if (state == RMEC_UART_ASYNC_UNINITIALIZED || state == RMEC_UART_ASYNC_STOPPED) {
            backend->exit_critical(mask);
            result = RMEC_ERROR_NOT_INITIALIZED;
            break;
        }
        if (used == 0U && state == RMEC_UART_ASYNC_RUNNING && backend->check_rx != NULL) {
            uint32_t fault_ms;
            if (!backend->check_rx(uart->binding->hardware, &fault_ms)) {
                fault_running_rx(uart, RMEC_ERROR_HARDWARE, 0U, 0U, true, fault_ms);
                state = RMEC_UART_ASYNC_FAULTED;
            }
        }
        if (capacity == 0U || (!uart->gap_pending && uart->rx_events == 0U)) {
            const bool terminal = state == RMEC_UART_ASYNC_FAULTED && !uart->gap_pending;
            backend->exit_critical(mask);
            if (terminal) { result = RMEC_ERROR_HARDWARE; }
            break;
        }

        if (uart->gap_pending) {
            *out = uart->gap;
            uart->gap_pending = false;
        } else {
            const rmec_uart_async_rx_slot_t slot = uart->rx_slots[uart->rx_read];
            out->type = slot.idle ? RMEC_UART_ASYNC_IDLE : RMEC_UART_ASYNC_DATA;
            out->timestamp_ms = slot.timestamp_ms;
            out->rx_generation = uart->status.rx_generation;
            out->byte = slot.byte;
            uart->rx_read = next_slot(uart, uart->rx_read);
            --uart->rx_events;
            uart->rx_bytes -= !slot.idle;
        }
        backend->exit_critical(mask);

        /* An IRQ may reuse the slot now. Finish only the caller's private event. */
        if (out->type != RMEC_UART_ASYNC_GAP) {
            out->gap_reasons = 0U;
            out->known_dropped = 0U;
            out->unknown_loss = false;
        }
        ++out;
        ++used;
        if (state == RMEC_UART_ASYNC_FAULTED) {
            result = RMEC_ERROR_HARDWARE;
            break;
        }
    } while (used < capacity);
    *count = used;
    return result;
}

static void isr_push_rx(rmec_uart_async_t *uart, uint8_t byte, bool idle, uint32_t timestamp_ms)
{
    const uintptr_t mask = lock_uart(uart);
    if (owned_state(uart) == RMEC_UART_ASYNC_RUNNING && (!idle || uart->profile.rx_idle)) {
        if (uart->rx_events == uart->rx_capacity) {
            report_gap(uart, RMEC_UART_ASYNC_GAP_OVERFLOW, !idle, false, timestamp_ms);
        } else {
            const uint8_t data_mask = uart->profile.data_bits == 7U ? 0x7fU : 0xffU;
            uart->rx_slots[uart->rx_write] =
                (rmec_uart_async_rx_slot_t){.timestamp_ms = timestamp_ms,
                                          .byte = (uint8_t)(byte & data_mask),
                                          .idle = idle};
            uart->rx_write = next_slot(uart, uart->rx_write);
            ++uart->rx_events;
            uart->rx_bytes += !idle;
            if (uart->status.rx_high_water < uart->rx_bytes) {
                uart->status.rx_high_water = uart->rx_bytes;
            }
        }
    }
    unlock_uart(uart, mask);
}

void rmec_uart_async_isr_data(rmec_uart_async_t *uart, uint8_t byte, uint32_t timestamp_ms)
{
    isr_push_rx(uart, byte, false, timestamp_ms);
}

void rmec_uart_async_isr_idle(rmec_uart_async_t *uart, uint32_t timestamp_ms)
{
    isr_push_rx(uart, 0, true, timestamp_ms);
}

void rmec_uart_async_isr_gap(rmec_uart_async_t *uart, uint32_t reasons, uint32_t known_dropped,
                            bool unknown_loss, uint32_t timestamp_ms)
{
    const uintptr_t mask = lock_uart(uart);
    if (owned_state(uart) == RMEC_UART_ASYNC_RUNNING && reasons != 0U) {
        report_gap(uart, reasons, known_dropped, unknown_loss, timestamp_ms);
    }
    unlock_uart(uart, mask);
}

void rmec_uart_async_isr_fault(rmec_uart_async_t *uart, uint32_t reasons, uint32_t known_dropped,
                              bool unknown_loss, uint32_t timestamp_ms)
{
    const uintptr_t mask = lock_uart(uart);
    if (owned_state(uart) == RMEC_UART_ASYNC_RUNNING) {
        fault_running_rx(uart, RMEC_ERROR_HARDWARE, reasons, known_dropped, unknown_loss, timestamp_ms);
    }
    unlock_uart(uart, mask);
}
