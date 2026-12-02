#include "assembly.h"
#include "dm_listen.h"
#include "rmec_time.h"
#include "task.h"

#include <setjmp.h>
#include <stdio.h>

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
            return 1; \
        } \
    } while (0)

static TaskFunction_t task_entry;
static bool task_creation_fails;
static unsigned int listen_starts;
static rmec_status_t listen_start_status;
static uint32_t now_ms = 1234U;
static uint32_t last_delay_ms;
static bool stop_on_delay;
static jmp_buf task_exit;

rmec_dm_listen_t rmec_dm_listen_output;

static rmec_status_t start_listen(uint16_t feedback_id)
{
    ++listen_starts;
    return feedback_id == RMEC_DM_FEEDBACK_ID ? listen_start_status : RMEC_ERROR_INVALID_PARAM;
}

static rmec_status_t receive(rmec_can_frame_t *frame)
{
    (void)frame;
    return RMEC_ERROR_BUSY;
}

const rmec_can_port_t rmec_bench_can = {
    .receive = receive,
    .start_listen = start_listen,
};

static uint32_t read_time(void)
{
    return now_ms;
}

static void delay_time(uint32_t duration_ms)
{
    last_delay_ms = duration_ms;
    now_ms += duration_ms;
    if (stop_on_delay) {
        longjmp(task_exit, 1);
    }
}

const rmec_time_source_t board_c_platform_time = {
    .now_ms = read_time,
    .delay_ms = delay_time,
};

uint32_t rmec_time_now_ms(const rmec_time_source_t *source)
{
    return source->now_ms();
}

void rmec_delay_ms(const rmec_time_source_t *source, uint32_t duration_ms)
{
    source->delay_ms(duration_ms);
}

StaticTask_t *xTaskCreateStatic(TaskFunction_t function, const char *name, uint32_t stack_depth,
                                void *argument, unsigned int priority, StackType_t *stack,
                                StaticTask_t *storage)
{
    if (name == NULL || stack_depth != 256U || argument != NULL || priority != 1U ||
        stack == NULL || storage == NULL || task_creation_fails) {
        return NULL;
    }
    task_entry = function;
    return storage;
}

static void reset_fixture(void)
{
    task_entry = NULL;
    task_creation_fails = false;
    listen_starts = 0U;
    listen_start_status = RMEC_OK;
    last_delay_ms = 0U;
    stop_on_delay = false;
}

int main(void)
{
    reset_fixture();
    task_creation_fails = true;
    CHECK(rmec_can_bench_application.create_task(NULL) == RMEC_ERROR_INTERNAL);
    CHECK(task_entry == NULL && listen_starts == 0U);

    reset_fixture();
    CHECK(rmec_can_bench_application.create_task(NULL) == RMEC_OK);
    CHECK(task_entry != NULL && listen_starts == 0U);
    CHECK(rmec_dm_listen_output.start_status == RMEC_ERROR_NOT_INITIALIZED);

    listen_start_status = RMEC_ERROR_HARDWARE;
    stop_on_delay = true;
    if (setjmp(task_exit) == 0) {
        task_entry(NULL);
        CHECK(false);
    }
    stop_on_delay = false;
    CHECK(listen_starts == 1U && last_delay_ms == RMEC_DM_LISTEN_START_RETRY_MS);
    CHECK(rmec_dm_listen_output.start_status == RMEC_ERROR_HARDWARE);
    CHECK(!rmec_dm_listen_output.supervision.initialized);

    listen_start_status = RMEC_OK;
    stop_on_delay = true;
    if (setjmp(task_exit) == 0) {
        task_entry(NULL);
        CHECK(false);
    }
    stop_on_delay = false;
    CHECK(listen_starts == 2U && last_delay_ms == 2U);
    CHECK(rmec_dm_listen_output.start_status == RMEC_OK);
    CHECK(rmec_dm_listen_output.supervision.initialized);
    CHECK(rmec_dm_listen_output.supervision_state.state == RMEC_MOTOR_SUPERVISION_WAITING);
    CHECK(rmec_dm_listen_output.supervision_state.changed_ms == now_ms - 2U);
    return 0;
}
