#include "rmec_diagnostics.h"
#include <string.h>

void rmec_diag_retain_critical(volatile rmec_diag_critical_history_t *history,
                               const rmec_fault_t *fault)
{
    if (fault->level == RMEC_DIAG_FATAL) {
        history->writing = true;
        if (history->first_fatal.count == 0U) {
            history->first_fatal = *fault;
        }
        history->latest_fatal = *fault;
        history->writing = false;
    } else if (fault->level == RMEC_DIAG_ERROR) {
        history->writing = true;
        history->latest_error = *fault;
        history->writing = false;
    }
}

bool rmec_diag_outbox_enqueue(void *context, const char *data, uint32_t length)
{
    rmec_diag_outbox_t *outbox = context;
    if (outbox->length != outbox->offset || length == 0U || length > sizeof outbox->bytes) {
        return false;
    }
    memcpy(outbox->bytes, data, length);
    outbox->length = length;
    outbox->offset = 0U;
    return true;
}

uint32_t rmec_diag_outbox_drain(rmec_diag_outbox_t *outbox, uint32_t budget,
                                rmec_diag_try_byte_t write, void *context)
{
    const uint32_t start = outbox->offset;
    while (outbox->offset - start < budget && outbox->offset < outbox->length &&
           write(context, outbox->bytes[outbox->offset])) {
        ++outbox->offset;
    }
    return outbox->offset - start;
}

/* Fixed columns: severity, source, code, first_ms, last_ms, occurrences (hex). */
bool rmec_fault_write(const rmec_fault_t *record, rmec_diag_sink_t sink, void *context)
{
    const uint32_t fields[] = {record->level, record->source, record->code,
                               record->first_ms, record->last_ms, record->count};
    static const char digits[] = "0123456789abcdef";
    char line[RMEC_DIAG_LINE_CAPACITY];
    uint32_t offset = 0;
    for (unsigned int i = 0; i < sizeof fields / sizeof fields[0]; ++i) {
        for (unsigned int n = 8; n > 0; --n) {
            line[offset++] = digits[(fields[i] >> ((n - 1U) * 4U)) & 15U];
        }
        line[offset++] = ' ';
    }
    line[offset - 1U] = '\r';
    line[offset++] = '\n';
    return sink(context, line, offset);
}

bool rmec_fault_report(rmec_fault_slot_t *slot, uint16_t source, uint16_t code, rmec_diag_level_t level,
                       uint32_t now, uint32_t interval)
{
    rmec_fault_t *record = &slot->record;
    const bool first = !slot->active;
    const bool emit = first || level > record->level || now - record->emitted_ms >= interval;
    if (first) {
        *record = (rmec_fault_t){.first_ms = now, .source = source, .level = level};
        slot->active = true;
    }
    if (level > record->level) { record->level = level; }
    record->code = code;
    record->last_ms = now;
    if (record->count != UINT32_MAX) { ++record->count; }
    if (emit) { record->emitted_ms = now; }
    return emit;
}

bool rmec_fault_recover(rmec_fault_slot_t *slot, uint32_t now)
{
    if (!slot->active) { return false; }
    slot->recovered_ms = now;
    slot->active = false;
    return true;
}

void rmec_task_begin(rmec_task_stats_t *stats, const rmec_task_contract_t *contract, uint32_t now)
{
    if (stats->runs != 0U && contract->period_ms != 0U) {
        const uint32_t actual = now - stats->last_start_ms;
        const uint32_t jitter = actual > contract->period_ms ? actual - contract->period_ms : contract->period_ms - actual;
        if (jitter > stats->max_jitter_ms) { stats->max_jitter_ms = jitter; }
    }
    stats->last_start_ms = stats->started_ms = now;
}

void rmec_task_end(rmec_task_stats_t *stats, const rmec_task_contract_t *contract, uint32_t now,
                   uint32_t stack_free_words)
{
    const uint32_t elapsed = now - stats->started_ms;
    if (elapsed > stats->max_execution_ms) { stats->max_execution_ms = elapsed; }
    if (elapsed > contract->budget_ms && stats->overruns != UINT32_MAX) { ++stats->overruns; }
    stats->elapsed_execution_ms += elapsed;
    stats->stack_free_words = stack_free_words;
    if (stats->runs != UINT32_MAX) { ++stats->runs; }
}

static char *decimal(char *out, uint32_t value)
{
    char digits[10];
    unsigned int count = 0;
    do {
        digits[count++] = (char)('0' + value % 10U);
        value /= 10U;
    } while (value != 0U);
    while (count != 0U) { *out++ = digits[--count]; }
    return out;
}

bool rmec_diag_link_write(const rmec_event_log_t *log, unsigned int index,
                          rmec_diag_sink_t sink, void *context)
{
    rmec_event_t event;
    if (!rmec_log_read(log, index, &event) ||
        (event.state != RMEC_LINK_ONLINE && event.state != RMEC_LINK_OFFLINE)) {
        return false;
    }
    char line[RMEC_DIAG_LINE_CAPACITY] = "link ";
    char *out = decimal(line + 5, event.ms);
    *out++ = ' ';
    out = decimal(out, event.source);
    *out++ = ' ';
    *out++ = event.state == RMEC_LINK_ONLINE ? '1' : '2';
    *out++ = '\r';
    *out++ = '\n';
    return sink(context, line, (uint32_t)(out - line));
}

bool rmec_diag_event_write(rmec_diag_event_t kind, uint32_t ms, uint32_t value,
                           rmec_diag_sink_t sink, void *context)
{
    static const char *const names[] = {"drop ", "recover ", "timeout "};
    if ((unsigned int)kind >= sizeof names / sizeof names[0]) { return false; }
    char line[32];
    char *out = line;
    for (const char *name = names[kind]; *name; ++name) { *out++ = *name; }
    out = decimal(out, ms);
    *out++ = ' ';
    out = decimal(out, value);
    *out++ = '\r';
    *out++ = '\n';
    return sink(context, line, (uint32_t)(out - line));
}
