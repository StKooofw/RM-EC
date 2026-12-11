#include "FreeRTOS.h"
#include "task.h"

#include "rmec_common_services.h"
#include "rmec_system.h"

enum { STARTER_STACK_WORDS = 256U, STARTER_PERIOD_MS = 100U };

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
        uint32_t observed;
        rmec_topic_publish(&ticks, &tick, tick);
        if (rmec_topic_read(&ticks, &cursor, &observed, tick, 0U) == RMEC_TOPIC_NEW) {
            rmec_starter_observed_tick = observed;
        }
        (void)xTaskPeriodicDelay(&release, pdMS_TO_TICKS(STARTER_PERIOD_MS));
    }
}

static rmec_status_t create_task(void *context)
{
    TaskHandle_t task = xTaskCreateStatic(run, "AppStarter", STARTER_STACK_WORDS, context, 1U,
                                         task_stack, &task_storage);
    return task != NULL ? RMEC_OK : RMEC_ERROR_INTERNAL;
}

const rmec_system_application_t rmec_application = { .create_task = create_task };
