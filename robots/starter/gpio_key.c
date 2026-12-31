#include "FreeRTOS.h"
#include "task.h"

#include "rmec_gpio.h"
#include "rmec_system.h"

enum { STACK_WORDS = 256U, PERIOD_MS = 20U };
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
        bool high;
        const rmec_status_t status = rmec_gpio_read_user_key(&high);
        rmec_starter_gpio_key.status = status;
        if (status == RMEC_OK) {
            rmec_starter_gpio_key.high = high;
            ++rmec_starter_gpio_key.samples;
        }
        (void)xTaskPeriodicDelay(&release, pdMS_TO_TICKS(PERIOD_MS));
    }
}

static rmec_status_t create_task(void *context)
{
    return xTaskCreateStatic(run, "GPIO user key", STACK_WORDS, context, 1U, task_stack,
                             &task_storage) != NULL
               ? RMEC_OK
               : RMEC_ERROR_INTERNAL;
}

const rmec_system_application_t rmec_application = {.create_task = create_task};
