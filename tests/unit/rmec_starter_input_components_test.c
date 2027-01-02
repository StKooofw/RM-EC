#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); exit(1); } } while (0)

#include "../../robots/starter/input_components.c"
#include "starter_bus_task.h"

static TickType_t tick = UINT32_MAX - 49U;
TickType_t xTaskGetTickCount(void) { return tick; }

TickType_t xTaskPeriodicDelay(TickType_t *release, TickType_t period)
{
    CHECK(period == 100U && *release == tick);
    for (unsigned int i = 0; i < 4U; ++i) {
        CHECK(rmec_starter_input_observation.motor_rpm[i] == 15);
    }
    if (rmec_starter_input_observation.cycles == 2U) {
        CHECK(tick == 50U && rmec_starter_input_tasks.slots[0].stats.max_jitter_ms == 0U);
        longjmp(task_finished, 1);
    }
    *release += period;
    tick = *release;
    return 0U;
}

int main(void)
{
    exercise_task(&rmec_starter_input_tasks, RMEC_TASK_PERIODIC, 2U);
    return rmec_starter_input_observation.cycles != 2U ||
           rmec_starter_input_observation.dbus_valid != 1U ||
           rmec_starter_input_observation.referee_updates != RMEC_REFEREE_STATE ||
           rmec_starter_input_observation.referee_limit_w != 80U ||
           rmec_starter_input_observation.limited_result != 80.0f;
}
