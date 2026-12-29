#include "FreeRTOS.h"
#include "task.h"

#include "rmec_common_services.h"
#include "rmec_system.h"
#include "rmec_task_registry.h"

enum { STARTER_STACK_WORDS = 256U, STARTER_PERIOD_MS = 100U };

static const rmec_task_contract_t contract = {
    .name = "AppStarter", .period_ms = STARTER_PERIOD_MS, .budget_ms = 5U,
    .stack_words = STARTER_STACK_WORDS, .priority = 1U,
};
rmec_task_registry_t rmec_starter_tasks;
static StaticTask_t task_storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t task_stack[STARTER_STACK_WORDS];

/* Inspect after halting the debugger. Only the starter task writes this value. */
volatile uint32_t rmec_starter_observed_tick;

static void run(void *context)
{
    (void)context;
    uint32_t latest_tick;
    rmec_topic_t ticks = { .storage = &latest_tick, .size = sizeof latest_tick };
    rmec_subscription_t cursor = {0};
    TickType_t release = xTaskGetTickCount();

    for (;;) {
        const uint32_t tick = xTaskGetTickCount();
        (void)rmec_task_start(&rmec_starter_tasks, 0U, tick);
        uint32_t observed;
        rmec_topic_publish(&ticks, &tick, tick);
        if (rmec_topic_read(&ticks, &cursor, &observed, tick, 0U) == RMEC_TOPIC_NEW) {
            rmec_starter_observed_tick = observed;
        }
        const TickType_t finished = xTaskGetTickCount();
        (void)rmec_task_finish(&rmec_starter_tasks, 0U, finished, uxTaskGetStackHighWaterMark(NULL));
        (void)xTaskPeriodicDelay(&release, pdMS_TO_TICKS(STARTER_PERIOD_MS));
    }
}

static rmec_status_t create_task(void *context)
{
    if (!rmec_task_register(&rmec_starter_tasks, 0U, RMEC_TASK_PERIODIC, contract)) {
        return RMEC_ERROR_BUSY;
    }
    if (xTaskCreateStatic(run, contract.name, contract.stack_words, context, contract.priority,
                          task_stack, &task_storage) == NULL) {
        rmec_starter_tasks.slots[0] = (rmec_task_slot_t){0};
        return RMEC_ERROR_INTERNAL;
    }
    return RMEC_OK;
}

const rmec_system_application_t rmec_application = { .create_task = create_task };
