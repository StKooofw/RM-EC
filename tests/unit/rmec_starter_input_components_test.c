#include <setjmp.h>
#include <stddef.h>

#include "rmec_referee.h"
#include "rmec_system.h"
#include "task.h"

extern const rmec_system_application_t rmec_application;
extern volatile struct {
    uint32_t cycles, dbus_valid, referee_updates, referee_limit_w;
    float limited_result;
} rmec_starter_input_observation;

static jmp_buf finished;
static TickType_t delay_observed;

TaskHandle_t xTaskCreateStatic(void (*entry)(void *), const char *name,
                              configSTACK_DEPTH_TYPE words, void *context,
                              UBaseType_t priority, StackType_t *stack, StaticTask_t *storage)
{
    (void)name;
    if (words != 256U || priority != 1U || stack == NULL || storage == NULL) {
        return NULL;
    }
    entry(context);
    return NULL;
}

TickType_t xTaskGetTickCount(void)
{
    return 7U;
}

void vTaskDelay(TickType_t ticks)
{
    delay_observed = ticks;
    longjmp(finished, 1);
}

int main(void)
{
    if (setjmp(finished) == 0) {
        (void)rmec_application.create_task(NULL);
        return 1;
    }
    return delay_observed != 100U || rmec_starter_input_observation.cycles != 1U ||
           rmec_starter_input_observation.dbus_valid != 1U ||
           rmec_starter_input_observation.referee_updates != RMEC_REFEREE_STATE ||
           rmec_starter_input_observation.referee_limit_w != 80U ||
           rmec_starter_input_observation.limited_result != 80.0f;
}
