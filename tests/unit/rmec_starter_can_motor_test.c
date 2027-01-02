#include <setjmp.h>
#include <stdio.h>

#include "rmec_can_backend.h"
#include "../../robots/starter/can_motor_loopback.c"

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "failed at %d\n", __LINE__); return 1; } } while (0)

static jmp_buf finished;
static TickType_t tick;
static rmec_can_frame_t posted;
static bool pending, isolation_failed, delayed;
static rmec_can_claim_t claim;
static unsigned int posts, stops;

static rmec_status_t start(void *ctx, const rmec_can_config_t *cfg)
{
    (void)ctx;
    return cfg->mode == RMEC_CAN_INTERNAL_LOOPBACK ? RMEC_OK : RMEC_ERROR_INVALID_PARAM;
}

static bool quiet(void *ctx)
{
    (void)ctx;
    ++stops;
    return !isolation_failed;
}

static unsigned int events(void *ctx) { (void)ctx; return 0; }
static void cancel(void *ctx) { (void)ctx; }

static rmec_status_t receive(void *ctx, rmec_can_frame_t *frame)
{
    (void)ctx;
    *frame = posted;
    return RMEC_OK;
}

static rmec_status_t post(void *ctx, const rmec_can_frame_t *frame)
{
    (void)ctx;
    posted = *frame;
    ++posts;
    return RMEC_OK;
}

static rmec_can_hw_tx_t tx_state(void *ctx)
{
    (void)ctx;
    return pending ? RMEC_CAN_HW_PENDING : RMEC_CAN_HW_SENT;
}

static const rmec_can_backend_t backend = {start, quiet, events, receive, post, tx_state, cancel};
static const rmec_can_binding_t binding = {.claim = &claim, .backend = &backend};
const rmec_can_binding_t *const rmec_board_can1 = &binding;

static void (*worker)(void *);
static bool locked, reject = true;
void taskENTER_CRITICAL(void) { if (locked) { longjmp(finished, 2); } locked = true; }
void taskEXIT_CRITICAL(void) { if (!locked) { longjmp(finished, 2); } locked = false; }
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t task)
{
    return !locked && !task ? 96U : 0U;
}

BaseType_t xTaskGetSchedulerState(void) { return taskSCHEDULER_NOT_STARTED; }

TaskHandle_t xTaskCreateStatic(void (*entry)(void *), const char *name, configSTACK_DEPTH_TYPE words,
                              void *arg, UBaseType_t priority, StackType_t *stack, StaticTask_t *storage)
{
    if (reject || worker || !name || words != STACK_WORDS || arg || priority != 1U ||
        stack != task_stack || storage != &task_storage) { return NULL; }
    worker = entry;
    return storage;
}

TickType_t xTaskGetTickCount(void) { return tick; }
void vTaskDelay(TickType_t ticks)
{
    if (rmec_motor_example.done) { longjmp(finished, 1); }
    tick += delayed && ticks == 3U ? 50U : ticks;
}

int main(int argc, char **argv)
{
    delayed = argc > 1 && argv[1][0] == 'd';
    pending = argc > 1 && !delayed;
    isolation_failed = argc > 2;
    CHECK(rmec_application.create_task(NULL) == RMEC_ERROR_INTERNAL);
    CHECK(!worker && !rmec_motor_example_tasks.slots[0].occupied);
    reject = false;
    CHECK(rmec_application.create_task(NULL) == RMEC_OK && worker);
    CHECK(rmec_application.create_task(NULL) == RMEC_ERROR_BUSY);
    CHECK(!posts && !stops);
    switch (setjmp(finished)) {
    case 0: worker(NULL); return 1;
    case 1: break;
    default: return 1;
    }
    CHECK(rmec_motor_example.done && !locked);
    rmec_task_slot_t slot;
    CHECK(rmec_application_task_snapshot(&rmec_motor_example_tasks, 0U, &slot));
    CHECK(!slot.running && slot.kind == RMEC_TASK_BACKGROUND && slot.stats.runs == 1U);
    CHECK(slot.stats.stack_free_words == 96U && slot.stats.elapsed_execution_ms == tick);
    CHECK(stops == 1U && !motor.enabled);
    CHECK(rmec_motor_example.exercise_status ==
          (delayed ? RMEC_ERROR_TIMEOUT : pending ? RMEC_ERROR_BUSY : RMEC_OK));
    CHECK(posts == (pending || delayed ? 1U : 3U));
    if (isolation_failed) {
        CHECK(rmec_motor_example.stop_status == RMEC_ERROR_HARDWARE);
        CHECK(rmec_motor_example.release_status == RMEC_ERROR_NOT_INITIALIZED);
        CHECK(rmec_can_claim_owned(&claim, &instance));
    } else {
        CHECK(rmec_motor_example.stop_status == RMEC_OK && rmec_motor_example.release_status == RMEC_OK);
        CHECK(atomic_load(&claim.owner) == NULL);
    }
    if (delayed) {
        CHECK(!motor.online && rmec_motor_example.feedback_count == 0U);
        CHECK(rmec_motor_example.effort[0] == 0);
    } else if (!pending) {
        CHECK(rmec_motor_example.feedback_count == 3U && rmec_motor_example.blocked_count == 3U);
        CHECK(rmec_motor_example.timeout_count == 3U && !motor.position_zeroed);
        CHECK(rmec_motor_example.position_effort[0] == 16);
        CHECK(rmec_motor_example.position_effort[1] == -66);
        CHECK(rmec_motor_example.position_effort[2] == -28);
        for (int i = 0; i < 3; ++i) {
            CHECK(rmec_motor_example.effort[i] == 36 - 2 * i && rmec_motor_example.age_ms[i] == 58U);
        }
    }
    return 0;
}
