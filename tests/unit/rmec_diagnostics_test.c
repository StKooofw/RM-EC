#include "rmec_isr_diagnostics.h"
#include "../../platform/rmec_infra_fault_output.h"
#include <string.h>
#define CHECK(test) do { if (!(test)) { return __LINE__; } } while (0)
static bool capture(void *context, const char *data, uint32_t length)
{
    return length == 55U && memcmp(context, data, length) == 0;
}

typedef struct {
    char lines[5][56];
    unsigned int count;
    bool blocked;
} fault_log_t;

static bool append_line(void *context, const char *data, uint32_t length)
{
    fault_log_t *log = context;
    if (log->blocked || log->count == sizeof log->lines / sizeof log->lines[0] ||
        length >= sizeof log->lines[0]) { return false; }
    memcpy(log->lines[log->count], data, length);
    log->lines[log->count++][length] = '\0';
    return true;
}

typedef struct {
    uint8_t bytes[2U * RMEC_DIAG_LINE_CAPACITY];
    uint32_t count, available;
} byte_sink_t;

static bool try_byte(void *context, uint8_t byte)
{
    byte_sink_t *sink = context;
    if (sink->available == 0U || sink->count == sizeof sink->bytes) { return false; }
    --sink->available;
    sink->bytes[sink->count++] = byte;
    return true;
}

static int test_link_export(void)
{
    rmec_event_log_t log = {0};
    fault_log_t sink = {.blocked = true};
    CHECK(!rmec_diag_link_write(&log, 0U, append_line, &sink));
    for (unsigned int i = 0; i < RMEC_LOG_CAPACITY; ++i) {
        rmec_log_append(&log, (rmec_event_t){i, 2U, RMEC_LINK_ONLINE});
    }
    rmec_log_append(&log, (rmec_event_t){UINT32_MAX, UINT16_MAX, RMEC_LINK_OFFLINE});
    CHECK(!rmec_diag_link_write(&log, 0U, append_line, &sink));
    sink.blocked = false;
    CHECK(rmec_diag_link_write(&log, 0U, append_line, &sink));
    CHECK(rmec_diag_link_write(&log, RMEC_LOG_CAPACITY - 1U, append_line, &sink));
    CHECK(strcmp(sink.lines[0], "link 1 2 1\r\n") == 0);
    CHECK(strcmp(sink.lines[1], "link 4294967295 65535 2\r\n") == 0);
    CHECK(log.count == RMEC_LOG_CAPACITY && sink.count == 2U);
    return 0;
}

static int test_diagnostic_outbox(void)
{
    rmec_diag_outbox_t outbox = {0};
    byte_sink_t sink = {.available = 3U};
    const rmec_fault_t record = {.level = RMEC_DIAG_FATAL, .source = 9U, .code = 7U,
                                 .first_ms = 10U, .last_ms = 20U, .count = 2U};
    static const char expected[] = "00000004 00000009 00000007 0000000a 00000014 00000002\r\n"
                                   "recover 21 9\r\n";

    CHECK(rmec_diag_outbox_drain(&outbox, 8U, try_byte, &sink) == 0U);
    CHECK(!rmec_diag_outbox_enqueue(&outbox, expected, 0U));
    CHECK(!rmec_diag_outbox_enqueue(&outbox, expected, sizeof expected - 1U));
    CHECK(rmec_fault_write(&record, rmec_diag_outbox_enqueue, &outbox));
    CHECK(rmec_diag_outbox_drain(&outbox, 0U, try_byte, &sink) == 0U);
    CHECK(rmec_diag_outbox_drain(&outbox, 8U, try_byte, &sink) == 3U);
    CHECK(!rmec_diag_event_write(RMEC_EVENT_RECOVER, 21U, 9U, rmec_diag_outbox_enqueue, &outbox));
    CHECK(rmec_diag_outbox_drain(&outbox, 8U, try_byte, &sink) == 0U);

    sink.available = sizeof sink.bytes - sink.count;
    CHECK(rmec_diag_outbox_drain(&outbox, 8U, try_byte, &sink) == 8U);
    CHECK(rmec_diag_outbox_drain(&outbox, 64U, try_byte, &sink) == RMEC_DIAG_LINE_CAPACITY - 11U);
    CHECK(rmec_diag_event_write(RMEC_EVENT_RECOVER, 21U, 9U, rmec_diag_outbox_enqueue, &outbox));
    CHECK(rmec_diag_outbox_drain(&outbox, 64U, try_byte, &sink) == sizeof expected - 1U - RMEC_DIAG_LINE_CAPACITY);
    CHECK(sink.count == sizeof expected - 1U);
    CHECK(memcmp(sink.bytes, expected, sizeof expected - 1U) == 0);
    return 0;
}

static int test_diagnostic_text_boundaries(void)
{
    fault_log_t log = {0};
    CHECK(rmec_diag_event_write(RMEC_EVENT_TIMEOUT, UINT32_MAX, UINT32_MAX, append_line, &log));
    CHECK(log.count == 1U);
    CHECK(strcmp(log.lines[0], "timeout 4294967295 4294967295\r\n") == 0);

    CHECK(!rmec_diag_event_write((rmec_diag_event_t)99, 0U, 0U, append_line, &log));
    CHECK(log.count == 1U);
    log.blocked = true;
    CHECK(!rmec_diag_event_write(RMEC_EVENT_DROP, 0U, 0U, append_line, &log));
    CHECK(log.count == 1U);
    log.blocked = false;
    CHECK(rmec_diag_event_write(RMEC_EVENT_DROP, 0U, 0U, append_line, &log));
    CHECK(log.count == 2U && strcmp(log.lines[1], "drop 0 0\r\n") == 0);

    rmec_fault_slot_t fault = {0};
    CHECK(rmec_fault_report(&fault, UINT16_MAX, UINT16_MAX, RMEC_DIAG_FATAL, UINT32_MAX, 10U));
    fault.record.count = UINT32_MAX - 1U;
    CHECK(!rmec_fault_report(&fault, UINT16_MAX, UINT16_MAX, RMEC_DIAG_FATAL, 0U, 10U));
    CHECK(!rmec_fault_report(&fault, UINT16_MAX, UINT16_MAX, RMEC_DIAG_FATAL, 1U, 10U));
    CHECK(fault.record.count == UINT32_MAX);
    CHECK(rmec_fault_write(&fault.record, append_line, &log));
    CHECK(log.count == 3U);
    CHECK(strcmp(log.lines[2], "00000004 0000ffff 0000ffff ffffffff 00000001 ffffffff\r\n") == 0);
    return 0;
}

static int test_fault_retention_under_saturation(void)
{
    rmec_isr_diag_t queue = {0};
    rmec_fault_slot_t critical = {0};
    fault_log_t log = {.blocked = true};
    for (uint32_t i = 0; i < RMEC_ISR_DIAG_CAPACITY; ++i) {
        CHECK(rmec_isr_diag_push(&queue, (rmec_isr_event_t){i, 1, 2, RMEC_DIAG_WARNING}));
    }
    CHECK(!rmec_isr_diag_push(&queue, (rmec_isr_event_t){8, 1, 2, RMEC_DIAG_WARNING}));

    /* The task observes this fault independently of the ordinary ISR queue. */
    CHECK(rmec_fault_report(&critical, 9, 7, RMEC_DIAG_FATAL, 10, 100));
    CHECK(!rmec_fault_write(&critical.record, append_line, &log) && log.count == 0U);
    CHECK(!rmec_isr_diag_push(&queue, (rmec_isr_event_t){11, 1, 2, RMEC_DIAG_WARNING}));
    CHECK(atomic_load(&queue.dropped) == 2U);
    CHECK(!rmec_fault_report(&critical, 9, 7, RMEC_DIAG_FATAL, 12, 100));

    log.blocked = false;
    CHECK(rmec_diag_event_write(RMEC_EVENT_DROP, 12, atomic_load(&queue.dropped), append_line, &log));
    CHECK(rmec_fault_recover(&critical, 13) && !rmec_fault_recover(&critical, 14));
    CHECK(!critical.active && critical.recovered_ms == 13);
    CHECK(rmec_fault_write(&critical.record, append_line, &log));
    CHECK(rmec_diag_event_write(RMEC_EVENT_RECOVER, critical.recovered_ms,
                                critical.record.source, append_line, &log));
    CHECK(rmec_fault_report(&critical, 9, 7, RMEC_DIAG_FATAL, 15, 100));
    CHECK(critical.active && critical.record.count == 1U && critical.recovered_ms == 13);
    CHECK(rmec_fault_write(&critical.record, append_line, &log));
    CHECK(log.count == 4U);
    CHECK(strcmp(log.lines[0], "drop 12 2\r\n") == 0);
    CHECK(strcmp(log.lines[1], "00000004 00000009 00000007 0000000a 0000000c 00000002\r\n") == 0);
    CHECK(strcmp(log.lines[2], "recover 13 9\r\n") == 0);
    CHECK(strcmp(log.lines[3], "00000004 00000009 00000007 0000000f 0000000f 00000001\r\n") == 0);

    /* Seed the count at its numeric boundary while the queue remains full. */
    atomic_store(&queue.dropped, UINT32_MAX - 1U);
    const rmec_isr_event_t later = {16, 1, 2, RMEC_DIAG_WARNING};
    CHECK(!rmec_isr_diag_push(&queue, later) && atomic_load(&queue.dropped) == UINT32_MAX);
    CHECK(!rmec_isr_diag_push(&queue, later) && atomic_load(&queue.dropped) == UINT32_MAX);
    rmec_isr_event_t event;
    CHECK(rmec_isr_diag_pop(&queue, &event) && event.ms == 0U);
    CHECK(rmec_isr_diag_push(&queue, later));
    for (uint32_t i = 1; i < RMEC_ISR_DIAG_CAPACITY; ++i) {
        CHECK(rmec_isr_diag_pop(&queue, &event) && event.ms == i &&
              event.source == 1U && event.code == 2U && event.level == RMEC_DIAG_WARNING);
    }
    CHECK(rmec_isr_diag_pop(&queue, &event) && event.ms == later.ms);
    CHECK(!rmec_isr_diag_pop(&queue, &event));
    CHECK(atomic_load(&queue.dropped) == UINT32_MAX);
    return 0;
}

static uint32_t cycle_ms;
static rmec_isr_diag_t *queue_during_clock_read;

static uint32_t infra_now_ms(void)
{
    return cycle_ms;
}

static uint32_t infra_now_ms_with_isr(void)
{
    (void)rmec_isr_diag_push(queue_during_clock_read,
                            (rmec_isr_event_t){cycle_ms, 3U, 8U, RMEC_DIAG_ERROR});
    return cycle_ms;
}

static bool append_one_line(void *context, const char *data, uint32_t length)
{
    fault_log_t *log = context;
    if (!append_line(log, data, length)) { return false; }
    log->blocked = true;
    return true;
}

static int test_infra_fault_output(void)
{
    rmec_isr_diag_t queue = {0};
    rmec_fault_slot_t fault = {0};
    rmec_infra_fault_output_t output = {0};
    fault_log_t log = {.blocked = true};
    uint32_t consumed = 0U, recovered = 0U;

    CHECK(rmec_isr_diag_push(&queue, (rmec_isr_event_t){UINT32_MAX - 20U, 9U, 7U, RMEC_DIAG_WARNING}));
    cycle_ms = UINT32_MAX - 20U;
    rmec_infra_fault_output_step(&output, &fault, &queue, infra_now_ms,
                                 append_one_line, &log, &consumed, &recovered);
    CHECK(log.count == 0U && consumed == 1U && fault.active);
    CHECK(rmec_isr_diag_push(&queue, (rmec_isr_event_t){1U, 9U, 7U, RMEC_DIAG_WARNING}));
    cycle_ms = 100U;
    rmec_infra_fault_output_step(&output, &fault, &queue, infra_now_ms,
                                 append_one_line, &log, &consumed, &recovered);
    CHECK(consumed == 2U && fault.record.count == 2U && recovered == 0U);
    cycle_ms = 101U;
    rmec_infra_fault_output_step(&output, &fault, &queue, infra_now_ms,
                                 append_one_line, &log, &consumed, &recovered);
    CHECK(log.count == 0U && recovered == 1U && !fault.active);

    CHECK(rmec_isr_diag_push(&queue, (rmec_isr_event_t){102U, 3U, 8U, RMEC_DIAG_ERROR}));
    log.blocked = false;
    cycle_ms = 102U;
    rmec_infra_fault_output_step(&output, &fault, &queue, infra_now_ms,
                                 append_one_line, &log, &consumed, &recovered);
    CHECK(log.count == 1U && consumed == 2U && recovered == 1U);
    CHECK(strcmp(log.lines[0], "00000002 00000009 00000007 ffffffeb 00000001 00000002\r\n") == 0);
    log.blocked = false;
    cycle_ms = 103U;
    rmec_infra_fault_output_step(&output, &fault, &queue, infra_now_ms,
                                 append_one_line, &log, &consumed, &recovered);
    CHECK(log.count == 2U && consumed == 2U && recovered == 1U);
    CHECK(strcmp(log.lines[1], "recover 101 9\r\n") == 0);
    log.blocked = false;
    cycle_ms = 104U;
    rmec_infra_fault_output_step(&output, &fault, &queue, infra_now_ms,
                                 append_one_line, &log, &consumed, &recovered);
    CHECK(log.count == 3U && consumed == 3U && recovered == 1U && fault.active);
    CHECK(strcmp(log.lines[2], "00000003 00000003 00000008 00000066 00000066 00000001\r\n") == 0);
    return 0;
}

static int test_infra_final_fault_summary(void)
{
    rmec_isr_diag_t queue = {0};
    rmec_fault_slot_t fault = {0};
    rmec_infra_fault_output_t output = {0};
    fault_log_t log = {0};
    uint32_t consumed = 0U, recovered = 0U;
    const rmec_isr_event_t first = {10U, 9U, 7U, RMEC_DIAG_WARNING};
    const rmec_isr_event_t repeat = {20U, 9U, 7U, RMEC_DIAG_WARNING};

    CHECK(rmec_isr_diag_push(&queue, first));
    cycle_ms = first.ms;
    rmec_infra_fault_output_step(&output, &fault, &queue, infra_now_ms,
                                 append_one_line, &log, &consumed, &recovered);
    CHECK(log.count == 1U && consumed == 1U && fault.active);
    CHECK(strcmp(log.lines[0], "00000002 00000009 00000007 0000000a 0000000a 00000001\r\n") == 0);

    CHECK(rmec_isr_diag_push(&queue, repeat));
    log.blocked = false;
    cycle_ms = repeat.ms;
    rmec_infra_fault_output_step(&output, &fault, &queue, infra_now_ms,
                                 append_one_line, &log, &consumed, &recovered);
    CHECK(log.count == 1U && consumed == 2U && fault.active);

    log.blocked = true;
    cycle_ms = 120U;
    rmec_infra_fault_output_step(&output, &fault, &queue, infra_now_ms,
                                 append_one_line, &log, &consumed, &recovered);
    CHECK(log.count == 1U && recovered == 1U && !fault.active);

    CHECK(rmec_isr_diag_push(&queue, (rmec_isr_event_t){121U, 3U, 8U, RMEC_DIAG_ERROR}));
    log.blocked = false;
    cycle_ms = 121U;
    rmec_infra_fault_output_step(&output, &fault, &queue, infra_now_ms,
                                 append_one_line, &log, &consumed, &recovered);
    CHECK(log.count == 2U && consumed == 2U);
    CHECK(strcmp(log.lines[1], "00000002 00000009 00000007 0000000a 00000014 00000002\r\n") == 0);

    log.blocked = false;
    cycle_ms = 122U;
    rmec_infra_fault_output_step(&output, &fault, &queue, infra_now_ms,
                                 append_one_line, &log, &consumed, &recovered);
    CHECK(log.count == 3U && consumed == 2U && recovered == 1U);
    CHECK(strcmp(log.lines[2], "recover 120 9\r\n") == 0);

    log.blocked = false;
    cycle_ms = 123U;
    rmec_infra_fault_output_step(&output, &fault, &queue, infra_now_ms,
                                 append_one_line, &log, &consumed, &recovered);
    CHECK(log.count == 4U && consumed == 3U && fault.active);
    CHECK(strcmp(log.lines[3], "00000003 00000003 00000008 00000079 00000079 00000001\r\n") == 0);
    return 0;
}

static int test_infra_recovery_with_backlog(void)
{
    rmec_isr_diag_t queue = {0};
    rmec_fault_slot_t fault = {0};
    rmec_infra_fault_output_t output = {0};
    fault_log_t log = {.blocked = true};
    uint32_t consumed = 0U, recovered = 0U;
    const uint32_t first_ms = UINT32_MAX - 4U;

    /* Eight events span tick wrap. The task resumes after the quiet window
     * would already have expired for the first two events. */
    for (unsigned int i = 0; i < RMEC_ISR_DIAG_CAPACITY; ++i) {
        CHECK(rmec_isr_diag_push(&queue, (rmec_isr_event_t){first_ms + i, 9U, 7U, RMEC_DIAG_WARNING}));
    }
    CHECK(!rmec_isr_diag_push(&queue, (rmec_isr_event_t){3U, 9U, 7U, RMEC_DIAG_WARNING}));
    CHECK(atomic_load(&queue.dropped) == 1U);

    for (unsigned int step = 0; step < 4U; ++step) {
        cycle_ms = 100U + step;
        rmec_infra_fault_output_step(&output, &fault, &queue, infra_now_ms,
                                     append_one_line, &log, &consumed, &recovered);
        CHECK(consumed == 2U * (step + 1U));
        CHECK(fault.record.count == consumed && fault.record.last_ms == first_ms + consumed - 1U);
        CHECK(log.count == 0U);
        if (step < 3U) {
            CHECK(fault.active && recovered == 0U && !output.recovery_pending);
        }
    }
    CHECK(!fault.active && recovered == 1U && fault.recovered_ms == 103U);
    CHECK(rmec_isr_diag_push(&queue, (rmec_isr_event_t){104U, 3U, 8U, RMEC_DIAG_ERROR}));
    for (unsigned int step = 0; step < 3U; ++step) {
        cycle_ms = 104U + step;
        log.blocked = false;
        rmec_infra_fault_output_step(&output, &fault, &queue, infra_now_ms,
                                     append_one_line, &log, &consumed, &recovered);
        CHECK(log.count == step + 1U && recovered == 1U);
        CHECK(consumed == RMEC_ISR_DIAG_CAPACITY + (step == 2U ? 1U : 0U));
    }
    CHECK(strcmp(log.lines[0], "00000002 00000009 00000007 fffffffb 00000002 00000008\r\n") == 0);
    CHECK(strcmp(log.lines[1], "recover 103 9\r\n") == 0);
    CHECK(strcmp(log.lines[2], "00000003 00000003 00000008 00000068 00000068 00000001\r\n") == 0);

    /* A producer publication during the task clock read extends this incident. */
    cycle_ms = 204U;
    queue_during_clock_read = &queue;
    log.blocked = false;
    rmec_infra_fault_output_step(&output, &fault, &queue, infra_now_ms_with_isr,
                                 append_one_line, &log, &consumed, &recovered);
    CHECK(fault.active && recovered == 1U && consumed == 9U && log.count == 3U);
    cycle_ms = 205U;
    rmec_infra_fault_output_step(&output, &fault, &queue, infra_now_ms,
                                 append_one_line, &log, &consumed, &recovered);
    CHECK(fault.active && fault.record.last_ms == 204U && fault.record.count == 2U);
    CHECK(recovered == 1U && consumed == 10U && log.count == 3U);
    cycle_ms = 304U;
    rmec_infra_fault_output_step(&output, &fault, &queue, infra_now_ms,
                                 append_one_line, &log, &consumed, &recovered);
    CHECK(!fault.active && recovered == 2U && log.count == 4U);
    CHECK(strcmp(log.lines[3], "00000003 00000003 00000008 00000068 000000cc 00000002\r\n") == 0);
    log.blocked = false;
    cycle_ms = 305U;
    rmec_infra_fault_output_step(&output, &fault, &queue, infra_now_ms,
                                 append_one_line, &log, &consumed, &recovered);
    CHECK(consumed == 10U && recovered == 2U && log.count == 5U);
    CHECK(strcmp(log.lines[4], "recover 304 3\r\n") == 0);
    return 0;
}

static int test_critical_history(void)
{
    volatile rmec_diag_critical_history_t history = {0};
    rmec_fault_t fault = {.level = RMEC_DIAG_FATAL, .source = 4U, .code = 7U,
                          .first_ms = UINT32_MAX - 1U, .last_ms = UINT32_MAX - 1U,
                          .count = 1U};
    rmec_diag_retain_critical(&history, &fault);
    fault.source = 6U;
    fault.code = 9U;
    fault.first_ms = fault.last_ms = 0U;
    rmec_diag_retain_critical(&history, &fault);
    fault.level = RMEC_DIAG_ERROR;
    for (uint32_t i = 1U; i <= 20U; ++i) {
        fault.last_ms = i;
        fault.count = i;
        rmec_diag_retain_critical(&history, &fault);
    }
    fault.level = RMEC_DIAG_WARNING;
    fault.source = 3U;
    rmec_diag_retain_critical(&history, &fault);
    CHECK(!history.writing);
    CHECK(history.first_fatal.source == 4U && history.first_fatal.code == 7U);
    CHECK(history.first_fatal.first_ms == UINT32_MAX - 1U);
    CHECK(history.latest_fatal.source == 6U && history.latest_fatal.code == 9U);
    CHECK(history.latest_fatal.last_ms == 0U && history.latest_fatal.count == 1U);
    CHECK(history.latest_error.source == 6U && history.latest_error.count == 20U);
    CHECK(history.latest_error.last_ms == 20U);
    return 0;
}

static int test_fault_latest_code(void)
{
    rmec_fault_slot_t fault = {0};
    CHECK(rmec_fault_report(&fault, 2, 3, RMEC_DIAG_ERROR, UINT32_MAX - 1U, 10));
    CHECK(!rmec_fault_report(&fault, 2, 7, RMEC_DIAG_ERROR, 1, 10));
    CHECK(fault.record.code == 7 && fault.record.emitted_ms == UINT32_MAX - 1U);
    CHECK(rmec_fault_report(&fault, 2, 7, RMEC_DIAG_ERROR, 8, 10));
    char expected[] = "00000003 00000002 00000007 fffffffe 00000008 00000003\r\n";
    CHECK(rmec_fault_write(&fault.record, capture, expected));
    CHECK(rmec_fault_recover(&fault, 9));
    CHECK(rmec_fault_report(&fault, 2, 3, RMEC_DIAG_WARNING, 10, 10));
    CHECK(fault.record.code == 3 && fault.record.count == 1 && fault.record.first_ms == 10);
    return 0;
}

int main(void)
{
    rmec_fault_slot_t fault = {0};
    CHECK(rmec_fault_report(&fault, 2, 3, RMEC_DIAG_WARNING, UINT32_MAX - 1U, 10));
    CHECK(!rmec_fault_report(&fault, 2, 3, RMEC_DIAG_WARNING, 1, 10));
    CHECK(rmec_fault_report(&fault, 2, 3, RMEC_DIAG_FATAL, 2, 10));
    CHECK(!rmec_fault_report(&fault, 2, 3, RMEC_DIAG_INFO, 3, 10));
    CHECK(rmec_fault_report(&fault, 2, 3, RMEC_DIAG_FATAL, 12, 10));
    CHECK(fault.record.count == 5 && fault.record.first_ms == UINT32_MAX - 1U && fault.record.last_ms == 12);
    rmec_task_stats_t stats = {0};
    const rmec_task_contract_t contract = {.period_ms = 3, .budget_ms = 2};
    rmec_task_begin(&stats, &contract, UINT32_MAX - 2U);
    rmec_task_end(&stats, &contract, 1, 40);
    rmec_task_begin(&stats, &contract, 3);
    rmec_task_end(&stats, &contract, 4, 39);
    CHECK(stats.runs == 2 && stats.max_execution_ms == 4 && stats.overruns == 1);
    CHECK(stats.max_jitter_ms == 3 && stats.elapsed_execution_ms == 5 && stats.stack_free_words == 39);
    char expected[] = "00000004 00000002 00000003 fffffffe 0000000c 00000005\r\n";
    CHECK(rmec_fault_write(&fault.record, capture, expected));
    CHECK(rmec_fault_recover(&fault, 13) && !rmec_fault_recover(&fault, 14));
    CHECK(!fault.active && fault.recovered_ms == 13 && fault.record.count == 5);
    rmec_isr_diag_t queue = {0};
    atomic_store(&queue.head, UINT32_MAX - 2U);
    atomic_store(&queue.tail, UINT32_MAX - 2U);
    for (uint32_t i = 0; i < RMEC_ISR_DIAG_CAPACITY; ++i) {
        CHECK(rmec_isr_diag_push(&queue, (rmec_isr_event_t){.ms = i}));
    }
    CHECK(!rmec_isr_diag_push(&queue, (rmec_isr_event_t){0}) && atomic_load(&queue.dropped) == 1);
    rmec_isr_event_t event;
    for (uint32_t i = 0; i < RMEC_ISR_DIAG_CAPACITY; ++i) {
        CHECK(rmec_isr_diag_pop(&queue, &event) && event.ms == i);
    }
    CHECK(!rmec_isr_diag_pop(&queue, &event));
    const int links = test_link_export();
    if (links != 0) { return links; }
    const int boundaries = test_diagnostic_text_boundaries();
    if (boundaries != 0) { return boundaries; }
    const int outbox = test_diagnostic_outbox();
    if (outbox != 0) { return outbox; }
    const int critical = test_critical_history();
    if (critical != 0) { return critical; }
    const int latest = test_fault_latest_code();
    if (latest != 0) { return latest; }
    const int retention = test_fault_retention_under_saturation();
    if (retention != 0) { return retention; }
    const int output = test_infra_fault_output();
    if (output != 0) { return output; }
    const int backlog = test_infra_recovery_with_backlog();
    return backlog != 0 ? backlog : test_infra_final_fault_summary();
}
