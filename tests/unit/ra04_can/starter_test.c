#include <setjmp.h>

#include "check.h"
#include "rmec_can_backend.h"
#include "../../../robots/starter/can_lifecycle.c"
#include "../starter_bus_task.h"

static rmec_can_claim_t claim;
static unsigned starts, stops;
static rmec_status_t start(void *ctx, const rmec_can_config_t *config)
{
    (void)ctx;
    CHECK(config->mode == RMEC_CAN_SILENT);
    ++starts;
    return RMEC_OK;
}
static bool stop(void *ctx) { (void)ctx; ++stops; return true; }
static unsigned events(void *ctx) { (void)ctx; return 0U; }
static rmec_status_t rx(void *ctx, rmec_can_frame_t *frame)
{
    (void)ctx; (void)frame;
    return RMEC_ERROR_BUSY;
}
static rmec_status_t tx(void *ctx, const rmec_can_frame_t *frame)
{
    (void)ctx; (void)frame;
    CHECK(false);
    return RMEC_ERROR_INTERNAL;
}
static rmec_can_hw_tx_t state(void *ctx) { (void)ctx; return RMEC_CAN_HW_SENT; }
static void cancel(void *ctx) { (void)ctx; CHECK(false); }
static const rmec_can_backend_t backend = {start, stop, events, rx, tx, state, cancel};
static const rmec_can_binding_t binding = {.claim = &claim, .backend = &backend};
const rmec_can_binding_t *const rmec_board_can1 = &binding;

TickType_t xTaskGetTickCount(void) { return starts + stops; }
void vTaskDelay(TickType_t ticks)
{
    CHECK(ticks == 1000U && rmec_starter_can_observation.done);
    longjmp(task_finished, 1);
}

int main(void)
{
    exercise_task(&rmec_starter_can_tasks, RMEC_TASK_BACKGROUND, 1U);
    CHECK(starts == 1U && stops == 1U && !atomic_load(&claim.owner));
    CHECK(rmec_starter_can_observation.running_state == RMEC_CAN_RUNNING);
    CHECK(rmec_starter_can_observation.deinit_status == RMEC_OK);
    return 0;
}
