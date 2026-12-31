#ifndef RMEC_APPLICATION_TASKS_H
#define RMEC_APPLICATION_TASKS_H

#include <stdint.h>

#include "FreeRTOS.h"
#include "task.h"
#include "rmec_status.h"
#include "rmec_task_registry.h"

typedef struct {
    void (*entry)(void *);
    rmec_task_kind_t kind;
    rmec_task_contract_t contract;
    StackType_t *stack;
    StaticTask_t *storage;
    TaskHandle_t *handle;
} rmec_application_task_t;

/* Before scheduler startup only. The group owns slots [0, count) in its own
 * zeroed registry. Supply distinct static buffers of contract.stack_words
 * each (at least configMINIMAL_STACK_SIZE), and zeroed handle destinations
 * where needed. On failure the caller
 * must propagate the error to System Core and leave the scheduler stopped. */
static inline rmec_status_t rmec_application_tasks_create(
    rmec_task_registry_t *registry, const rmec_application_task_t *tasks,
    unsigned int count, void *context)
{
    if (!registry || !tasks || count == 0U || count > RMEC_TASK_CAPACITY) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    /* A new task could run before its group and handle are published. */
    if (xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    unsigned int registered = 0U;
    unsigned int created = 0U;
    rmec_status_t status = RMEC_ERROR_INVALID_PARAM;
    for (; registered < count; ++registered) {
        const rmec_application_task_t *task = &tasks[registered];
        if (registry->slots[registered].occupied || (task->handle && *task->handle)) {
            status = RMEC_ERROR_BUSY;
            goto rollback;
        }
        if (!task->entry || !task->stack || !task->storage ||
            task->contract.stack_words < configMINIMAL_STACK_SIZE ||
            task->contract.priority >= configMAX_PRIORITIES) {
            goto rollback;
        }
        for (unsigned int i = 0U; i < registered; ++i) {
            const uintptr_t a = (uintptr_t)tasks[i].stack;
            const uintptr_t b = (uintptr_t)task->stack;
            /* Compare word distances without forming an overflowing end address. */
            const bool overlap = a <= b
                ? (b - a) / sizeof(StackType_t) < tasks[i].contract.stack_words
                : (a - b) / sizeof(StackType_t) < task->contract.stack_words;
            if (tasks[i].storage == task->storage || overlap ||
                (task->handle && tasks[i].handle == task->handle)) {
                goto rollback;
            }
        }
        if (!rmec_task_register(registry, registered, task->kind, task->contract)) {
            goto rollback;
        }
    }
    for (; created < count; ++created) {
        const rmec_application_task_t *task = &tasks[created];
        TaskHandle_t handle = xTaskCreateStatic(task->entry, task->contract.name,
            task->contract.stack_words, context, task->contract.priority, task->stack, task->storage);
        if (!handle) {
            status = RMEC_ERROR_INTERNAL;
            goto rollback;
        }
        if (task->handle) { *task->handle = handle; }
    }
    return RMEC_OK;

rollback:
    /* FreeRTOS owns each successfully created TCB until reset. */
    while (registered > created) {
        registry->slots[--registered] = (rmec_task_slot_t){0};
    }
    return status;
}
/* Task context only. Bracket work, excluding the wait for the next release.
 * Both board ports use a millisecond tick. Keep the stack scan outside the lock. */
static inline void rmec_application_task_begin(rmec_task_registry_t *registry, unsigned int slot)
{
    taskENTER_CRITICAL();
    (void)rmec_task_start(registry, slot, xTaskGetTickCount() * portTICK_PERIOD_MS);
    taskEXIT_CRITICAL();
}

static inline void rmec_application_task_end(rmec_task_registry_t *registry, unsigned int slot)
{
    const uint32_t finished = xTaskGetTickCount() * portTICK_PERIOD_MS;
    const UBaseType_t stack_words = uxTaskGetStackHighWaterMark(NULL);
    taskENTER_CRITICAL();
    (void)rmec_task_finish(registry, slot, finished, stack_words);
    taskEXIT_CRITICAL();
}

/* Task context only. Writers must use the same begin/end helpers.
 * On failure the caller's snapshot remains unchanged. */
static inline bool rmec_application_task_snapshot(const rmec_task_registry_t *registry,
                                                  unsigned int slot, rmec_task_slot_t *out)
{
    if (!registry || !out) { return false; }
    taskENTER_CRITICAL();
    const bool found = rmec_task_snapshot(registry, slot, out);
    taskEXIT_CRITICAL();
    return found;
}
#endif
