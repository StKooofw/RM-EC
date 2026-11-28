#ifndef RMEC_ISR_DIAGNOSTICS_H
#define RMEC_ISR_DIAGNOSTICS_H
#include "rmec_diagnostics.h"
#include <stdatomic.h>

enum { RMEC_ISR_DIAG_CAPACITY = 8 };
typedef struct { uint32_t ms; uint16_t source, code; rmec_diag_level_t level; } rmec_isr_event_t;
/* Initialize to zero before enabling the one producer IRQ. One task consumes. */
typedef struct {
    atomic_uint head, tail, dropped;
    rmec_isr_event_t events[RMEC_ISR_DIAG_CAPACITY];
} rmec_isr_diag_t;
bool rmec_isr_diag_push(rmec_isr_diag_t *queue, rmec_isr_event_t event);
bool rmec_isr_diag_pop(rmec_isr_diag_t *queue, rmec_isr_event_t *event);
bool rmec_fault_recover(rmec_fault_slot_t *slot, uint32_t now);
#endif
