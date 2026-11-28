#include "rmec_isr_diagnostics.h"
#if defined(__arm__) || defined(__thumb__)
_Static_assert(ATOMIC_INT_LOCK_FREE == 2, "ISR queue needs lock-free unsigned atomics");
#endif

bool rmec_isr_diag_push(rmec_isr_diag_t *queue, rmec_isr_event_t event)
{
    const unsigned int head = atomic_load_explicit(&queue->head, memory_order_relaxed);
    const unsigned int tail = atomic_load_explicit(&queue->tail, memory_order_acquire);
    if (head - tail == RMEC_ISR_DIAG_CAPACITY) {
        const unsigned int dropped = atomic_load_explicit(&queue->dropped, memory_order_relaxed);
        if (dropped != UINT32_MAX) { atomic_store_explicit(&queue->dropped, dropped + 1U, memory_order_relaxed); }
        return false;
    }
    queue->events[head % RMEC_ISR_DIAG_CAPACITY] = event;
    atomic_store_explicit(&queue->head, head + 1U, memory_order_release);
    return true;
}

bool rmec_isr_diag_pop(rmec_isr_diag_t *queue, rmec_isr_event_t *event)
{
    const unsigned int tail = atomic_load_explicit(&queue->tail, memory_order_relaxed);
    if (tail == atomic_load_explicit(&queue->head, memory_order_acquire)) { return false; }
    *event = queue->events[tail % RMEC_ISR_DIAG_CAPACITY];
    atomic_store_explicit(&queue->tail, tail + 1U, memory_order_release);
    return true;
}

bool rmec_fault_recover(rmec_fault_slot_t *slot, uint32_t now)
{
    if (!slot->active) { return false; }
    slot->recovered_ms = now;
    slot->active = false;
    return true;
}
