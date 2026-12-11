#include <setjmp.h>
#include <stddef.h>
#include <stdlib.h>

#include "rmec_system.h"
#include "task.h"

extern const rmec_system_application_t rmec_application;
extern volatile uint32_t rmec_starter_observed_tick;

static jmp_buf finished;
static void (*starter)(void *);
static TickType_t tick = UINT32_MAX - 49U;
static unsigned int cycle;

TaskHandle_t xTaskCreateStatic(void (*entry)(void *), const char *name,
                              configSTACK_DEPTH_TYPE words, void *context,
                              UBaseType_t priority, StackType_t *stack, StaticTask_t *storage)
{
    (void)name;
    (void)context;
    if (words != 256U || priority != 1U || stack == NULL || storage == NULL) {
        return NULL;
    }
    starter = entry;
    return storage;
}

TickType_t xTaskGetTickCount(void)
{
    return tick;
}

void vTaskDelay(TickType_t period)
{
    (void)period;
    longjmp(finished, 2);
}

TickType_t xTaskPeriodicDelay(TickType_t *release, TickType_t period)
{
    static const TickType_t expected[] = {UINT32_MAX - 49U, 50U, 150U, 450U};
    static const TickType_t work[] = {12U, 25U, 210U};
    if (period != 100U || tick != expected[cycle] || rmec_starter_observed_tick != tick) {
        longjmp(finished, 2);
    }
    if (cycle == sizeof work / sizeof work[0]) {
        longjmp(finished, 1);
    }
    tick += work[cycle++];
    const TickType_t elapsed = tick - *release;
    const TickType_t increments = elapsed / period;
    *release += increments * period;
    tick = *release + period;
    return increments;
}

int main(void)
{
    if (rmec_application.create_task(NULL) != RMEC_OK || starter == NULL) {
        return EXIT_FAILURE;
    }
    switch (setjmp(finished)) {
    case 0:
        starter(NULL);
        return EXIT_FAILURE;
    case 1:
        return EXIT_SUCCESS;
    default:
        return EXIT_FAILURE;
    }
}
