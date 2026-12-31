#include "FreeRTOS.h"
#include "task.h"

#include "rmec_gpio.h"
#include "rmec_application_tasks.h"
#include "rmec_system.h"

enum { STACK_WORDS = 256U, PERIOD_MS = 20U };
rmec_task_registry_t rmec_starter_gpio_tasks;
static StaticTask_t task_storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t task_stack[STACK_WORDS];

volatile struct {
    rmec_status_t status;
    uint32_t samples;
    bool high;
} rmec_starter_gpio_key = {.status = RMEC_ERROR_NOT_INITIALIZED};

static void run(void *context)
{
    (void)context;
    TickType_t release = xTaskGetTickCount();
    for (;;) {
        rmec_application_task_begin(&rmec_starter_gpio_tasks, 0U);
        bool high;
        const rmec_status_t status = rmec_gpio_read_user_key(&high);
        rmec_starter_gpio_key.status = status;
        if (status == RMEC_OK) {
            rmec_starter_gpio_key.high = high;
            ++rmec_starter_gpio_key.samples;
        }
        rmec_application_task_end(&rmec_starter_gpio_tasks, 0U);
        (void)xTaskPeriodicDelay(&release, pdMS_TO_TICKS(PERIOD_MS));
    }
}

static rmec_status_t create_task(void *context)
{
    const rmec_application_task_t task = {
        .entry = run, .kind = RMEC_TASK_PERIODIC,
        .contract = {.name = "GPIO user key", .stack_words = STACK_WORDS, .priority = 1U,
                     .period_ms = PERIOD_MS, .budget_ms = PERIOD_MS},
        .stack = task_stack, .storage = &task_storage,
    };
    return rmec_application_tasks_create(&rmec_starter_gpio_tasks, &task, 1U, context);
}

const rmec_system_application_t rmec_application = {.create_task = create_task};
