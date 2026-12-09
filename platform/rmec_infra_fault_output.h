#ifndef RMEC_INFRA_FAULT_OUTPUT_H
#define RMEC_INFRA_FAULT_OUTPUT_H

#include "rmec_isr_diagnostics.h"

typedef struct {
    bool fault_pending;
    bool fault_updated;
    bool recovery_pending;
} rmec_infra_fault_output_t;

/* One task owns the slot and outbox. After recovery, leave new events in the
 * bounded ISR queue until the sink accepts both records for this incident. */
static inline void rmec_infra_fault_output_step(
    rmec_infra_fault_output_t *output, rmec_fault_slot_t *fault,
    rmec_isr_diag_t *queue, uint32_t (*now_ms)(void), rmec_diag_sink_t sink, void *context,
    volatile uint32_t *consumed, volatile uint32_t *recovered)
{
    bool attempted_fault = false;
    if (!output->recovery_pending) {
        rmec_isr_event_t event;
        for (unsigned int i = 0; i < 2U && rmec_isr_diag_pop(queue, &event); ++i) {
            ++*consumed;
            output->fault_updated = true;
            if (rmec_fault_report(fault, event.source, event.code, event.level, event.ms, 1000U)) {
                output->fault_pending = !rmec_fault_write(&fault->record, sink, context);
                output->fault_updated = output->fault_pending;
                attempted_fault = true;
            }
        }
        if (fault->active) {
            const uint32_t now = now_ms();
            const unsigned int tail = atomic_load_explicit(&queue->tail, memory_order_relaxed);
            /* The task owns tail. Acquire head after sampling the clock so any
             * event published through that sample can defer recovery. */
            const unsigned int head = atomic_load_explicit(&queue->head, memory_order_acquire);
            if (head == tail && now - fault->record.last_ms >= 100U && rmec_fault_recover(fault, now)) {
                ++*recovered;
                /* A rate-limited update still belongs in the final record. */
                output->fault_pending = output->fault_updated;
                output->recovery_pending = true;
            }
        }
    }
    if (output->fault_pending && !attempted_fault) {
        output->fault_pending = !rmec_fault_write(&fault->record, sink, context);
        output->fault_updated = output->fault_pending;
    }
    if (output->recovery_pending && !output->fault_pending) {
        output->recovery_pending = !rmec_diag_event_write(
            RMEC_EVENT_RECOVER, fault->recovered_ms, fault->record.source, sink, context);
    }
}

#endif
