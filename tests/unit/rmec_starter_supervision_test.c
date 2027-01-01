#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); exit(1); } } while (0)

#include "../../robots/starter/motor_supervision.c"
#include "starter_bus_task.h"

static TickType_t tick = UINT32_MAX - 25U;
TickType_t xTaskGetTickCount(void) { return tick; }

void vTaskDelay(TickType_t ticks)
{
    if (rmec_supervision_example.done) { longjmp(task_finished, 1); }
    CHECK(ticks == 51U);
    tick += ticks;
}

int main(void)
{
    exercise_task(&rmec_starter_supervision_tasks, RMEC_TASK_BACKGROUND, 1U);
    CHECK(rmec_supervision_example.status == RMEC_OK && !service.initialized);
    CHECK(rmec_supervision_example.offline.state == RMEC_MOTOR_SUPERVISION_OFFLINE);
    CHECK(rmec_supervision_example.offline.reason == RMEC_MOTOR_SUPERVISION_FEEDBACK_TIMEOUT);
    CHECK(rmec_supervision_example.offline.changed_ms == 24U);
    CHECK(rmec_supervision_example.offline.transitions == 2U);
    CHECK(rmec_supervision_example.stale_status == RMEC_ERROR_TIMEOUT);
    CHECK(rmec_supervision_example.recovered.state == RMEC_MOTOR_SUPERVISION_ONLINE);
    CHECK(rmec_supervision_example.recovered.last_valid_sample_ms == 25U);
    CHECK(rmec_supervision_example.recovered.transitions == 3U);
    return 0;
}
