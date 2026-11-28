#include "FreeRTOS.h"
#include "task.h"

enum {
    FPU_TASK_A,
    FPU_TASK_B,
    FPU_TASK_COUNT,
};

enum {
    FPU_A_PRIORITY = 2U,
    FPU_B_PRIORITY = 1U,
    FPU_STACK_WORDS = 256U,
    FPU_ROUND_INTERVAL_MS = 10U,
    FPU_HANDOFF_TIMEOUT_MS = 1000U,
};

typedef enum {
    FPU_PENDING,
    FPU_PASSED,
    FPU_REGISTER_MISMATCH,
    FPU_HANDOFF_FAILED,
} fpu_result_t;

_Alignas(portBYTE_ALIGNMENT) static StackType_t fpu_stacks[FPU_TASK_COUNT][FPU_STACK_WORDS];
_Alignas(portBYTE_ALIGNMENT) static StaticTask_t fpu_tcb_a;
_Alignas(portBYTE_ALIGNMENT) static StaticTask_t fpu_tcb_b;
static TaskHandle_t fpu_tasks[FPU_TASK_COUNT];
static unsigned int fpu_task_ids[FPU_TASK_COUNT] = {FPU_TASK_A, FPU_TASK_B};

typedef struct {
    uint64_t last_d8;
    uint32_t iterations;
    uint32_t passed;
    uint32_t failed;
    UBaseType_t stack_free_words;
    fpu_result_t result;
} fpu_diagnostic_t;

/* Each task owns its result. PendSV owns the separate dispatch counters after startup. */
static volatile fpu_diagnostic_t rmec_fpu_diagnostics[FPU_TASK_COUNT];
static volatile uint32_t rmec_fpu_switch_ins[FPU_TASK_COUNT];

unsigned int dmmc02_fpu_register_matches(unsigned int task_id, volatile uint64_t *last_d8);

void dmmc02_fpu_trace_switch_in(const void *task)
{
    if (task == &fpu_tcb_a) {
        ++rmec_fpu_switch_ins[FPU_TASK_A];
    } else if (task == &fpu_tcb_b) {
        ++rmec_fpu_switch_ins[FPU_TASK_B];
    }
}

/* Called from assembly while d8 holds this task's test value. */
void dmmc02_fpu_handoff(unsigned int task_id)
{
    if (task_id == FPU_TASK_B) {
        (void)xTaskNotifyGive(fpu_tasks[FPU_TASK_A]);
    }
    if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(FPU_HANDOFF_TIMEOUT_MS)) == 0U) {
        rmec_fpu_diagnostics[task_id].result = FPU_HANDOFF_FAILED;
    }
}

static void fpu_run(void *argument)
{
    const unsigned int task_id = *(const unsigned int *)argument;
    volatile fpu_diagnostic_t *const diag = &rmec_fpu_diagnostics[task_id];
    for (;;) {
        ++diag->iterations;
        const unsigned int matches = dmmc02_fpu_register_matches(task_id, &diag->last_d8);
        diag->stack_free_words = uxTaskGetStackHighWaterMark(NULL);
        if (diag->result == FPU_HANDOFF_FAILED || matches == 0U) {
            if (diag->result != FPU_HANDOFF_FAILED) {
                diag->result = FPU_REGISTER_MISMATCH;
            }
            ++diag->failed;
            vTaskSuspend(NULL);
            dmmc02_rtos_assert(__FILE_NAME__, __LINE__);
        }
        ++diag->passed;
        diag->result = FPU_PASSED;
        if (task_id == FPU_TASK_A) {
            (void)xTaskNotifyGive(fpu_tasks[FPU_TASK_B]);
        } else {
            /* A has higher priority and waits for B before the next round. */
            vTaskDelay(pdMS_TO_TICKS(FPU_ROUND_INTERVAL_MS));
        }
    }
}

BaseType_t dmmc02_fpu_create_tasks(void)
{
    fpu_tasks[FPU_TASK_A] =
        xTaskCreateStatic(fpu_run, "FPU-A", FPU_STACK_WORDS, &fpu_task_ids[FPU_TASK_A],
                          FPU_A_PRIORITY, fpu_stacks[FPU_TASK_A], &fpu_tcb_a);
    fpu_tasks[FPU_TASK_B] =
        xTaskCreateStatic(fpu_run, "FPU-B", FPU_STACK_WORDS, &fpu_task_ids[FPU_TASK_B],
                          FPU_B_PRIORITY, fpu_stacks[FPU_TASK_B], &fpu_tcb_b);
    return fpu_tasks[FPU_TASK_A] != NULL && fpu_tasks[FPU_TASK_B] != NULL ? pdPASS : pdFAIL;
}
