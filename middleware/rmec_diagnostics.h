#ifndef RMEC_DIAGNOSTICS_H
#define RMEC_DIAGNOSTICS_H
#include "rmec_common_services.h"
#include <stdbool.h>
#include <stdint.h>

typedef enum { RMEC_DIAG_DEBUG, RMEC_DIAG_INFO, RMEC_DIAG_WARNING, RMEC_DIAG_ERROR, RMEC_DIAG_FATAL } rmec_diag_level_t;
typedef struct {
    uint32_t first_ms, last_ms, emitted_ms, count;
    uint16_t source, code;
    rmec_diag_level_t level;
} rmec_fault_t;

/* Zero-initialize. A single task records diagnosed faults independently of its
 * output sink. A zero count means no record. A halted debugger can read a
 * completed snapshot when writing is false. Contents are reset on reboot. */
typedef struct {
    rmec_fault_t latest_error, first_fatal, latest_fatal;
    bool writing;
} rmec_diag_critical_history_t;
void rmec_diag_retain_critical(volatile rmec_diag_critical_history_t *history,
                               const rmec_fault_t *fault);

/* Static one-owner records. A slot tracks one source during an active episode. */
typedef struct {
    uint32_t period_ms, budget_ms, stack_words;
    uint8_t priority;
    const char *name;
} rmec_task_contract_t;
typedef struct {
    uint32_t started_ms, last_start_ms, max_execution_ms, max_jitter_ms, overruns, runs, stack_free_words;
    uint64_t elapsed_execution_ms;
} rmec_task_stats_t;

/* Retain the latest code, peak severity and aggregate timestamps and count.
 * Report on activation, severity escalation or interval expiry. Recovery clears
 * the active state while preserving the episode's record. */
typedef struct {
    rmec_fault_t record;
    uint32_t recovered_ms;
    bool active;
} rmec_fault_slot_t;
/* A bounded UART adapter can use this sink from a diagnostic task. */
typedef bool (*rmec_diag_sink_t)(void *context, const char *data, uint32_t length);

enum { RMEC_DIAG_LINE_CAPACITY = 55 };
/* Zero-initialize. One task owns the outbox and its transport. A producer
 * retains records that it must retry when the outbox refuses a line. */
typedef struct {
    uint32_t length, offset;
    uint8_t bytes[RMEC_DIAG_LINE_CAPACITY];
} rmec_diag_outbox_t;
/* Adapter for rmec_diag_sink_t. Copies one line, without replacing pending bytes. */
bool rmec_diag_outbox_enqueue(void *context, const char *data, uint32_t length);
/* Try to accept one byte without waiting. A false result leaves it pending. */
typedef bool (*rmec_diag_try_byte_t)(void *context, uint8_t byte);
uint32_t rmec_diag_outbox_drain(rmec_diag_outbox_t *outbox, uint32_t budget,
                                rmec_diag_try_byte_t write, void *context);

/* Emit one retained transition without consuming it. Keep the log stable while
 * iterating and advance the index only after the sink accepts the entire line. */
bool rmec_diag_link_write(const rmec_event_log_t *log, unsigned int index,
                          rmec_diag_sink_t sink, void *context);
bool rmec_fault_write(const rmec_fault_t *record, rmec_diag_sink_t sink, void *context);
bool rmec_fault_report(rmec_fault_slot_t *slot, uint16_t source, uint16_t code, rmec_diag_level_t level,
                       uint32_t now, uint32_t interval);
/* The task owning the slot records the first recovery of each active episode. */
bool rmec_fault_recover(rmec_fault_slot_t *slot, uint32_t now);
void rmec_task_begin(rmec_task_stats_t *stats, const rmec_task_contract_t *contract, uint32_t now);
void rmec_task_end(rmec_task_stats_t *stats, const rmec_task_contract_t *contract, uint32_t now,
                   uint32_t stack_free_words);
/* Event lines supplement the existing six-column fault record. */
typedef enum { RMEC_EVENT_DROP, RMEC_EVENT_RECOVER, RMEC_EVENT_TIMEOUT } rmec_diag_event_t;
bool rmec_diag_event_write(rmec_diag_event_t kind, uint32_t ms, uint32_t value,
                           rmec_diag_sink_t sink, void *context);
#endif
