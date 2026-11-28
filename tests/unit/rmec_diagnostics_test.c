#include "rmec_isr_diagnostics.h"
#include <string.h>
#define CHECK(test) do { if (!(test)) { return __LINE__; } } while (0)
static bool capture(void *context, const char *data, uint32_t length)
{
    return length == 55U && memcmp(context, data, length) == 0;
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
    return 0;
}
