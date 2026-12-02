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
static uint32_t now_ms;
static uint32_t last_delay_ms;
static uint32_t last_kernel_delay;
static unsigned int receive_calls;
static bool saw_clean_timeout;
static jmp_buf task_exit;

extern rmec_dm_listen_t rmec_dm_listen_output;

static rmec_status_t start_listen(uint16_t feedback_id)
{
    ++listen_starts;
    return feedback_id == RMEC_DM_FEEDBACK_ID ? listen_start_status : RMEC_ERROR_INVALID_PARAM;
}

static rmec_status_t receive(rmec_can_frame_t *frame)
{
    (void)frame;
    ++receive_calls;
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
    if (duration_ms == RMEC_DM_LISTEN_START_RETRY_MS &&
        listen_start_status == RMEC_ERROR_TIMEOUT) {
        saw_clean_timeout = rmec_dm_listen_output.start_status == RMEC_ERROR_TIMEOUT &&
                            !rmec_dm_listen_output.supervision.initialized &&
                            receive_calls == 0U;
        listen_start_status = RMEC_OK;
        return;
    }
    longjmp(task_exit, 1);
}

void vTaskDelay(TickType_t ticks)
{
    last_kernel_delay = ticks;
    longjmp(task_exit, 1);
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

static void reset_fixture(rmec_status_t status)
{
    task_entry = NULL;
    task_creation_fails = false;
    listen_starts = 0U;
    listen_start_status = status;
    now_ms = 1234U;
    last_delay_ms = 0U;
    last_kernel_delay = 0U;
    receive_calls = 0U;
    saw_clean_timeout = false;
}

int main(void)
{
    reset_fixture(RMEC_OK);
    task_creation_fails = true;
    CHECK(rmec_can_bench_application.create_task(NULL) == RMEC_ERROR_INTERNAL);
    CHECK(task_entry == NULL && listen_starts == 0U);

    reset_fixture(RMEC_ERROR_TIMEOUT);
    CHECK(rmec_can_bench_application.create_task(NULL) == RMEC_OK);
    CHECK(task_entry != NULL && listen_starts == 0U);
    CHECK(rmec_dm_listen_output.start_status == RMEC_ERROR_NOT_INITIALIZED);

    if (setjmp(task_exit) == 0) {
        task_entry(NULL);
        CHECK(false);
    }
    CHECK(saw_clean_timeout && listen_starts == 2U && now_ms == 1336U);
    CHECK(last_delay_ms == 2U && last_kernel_delay == 0U && receive_calls == 1U);
    CHECK(rmec_dm_listen_output.start_status == RMEC_OK);
    CHECK(rmec_dm_listen_output.supervision.initialized);
    CHECK(rmec_dm_listen_output.supervision_state.state == RMEC_MOTOR_SUPERVISION_WAITING);
    CHECK(rmec_dm_listen_output.supervision_state.changed_ms == now_ms - 2U);

    reset_fixture(RMEC_ERROR_HARDWARE);
    CHECK(rmec_can_bench_application.create_task(NULL) == RMEC_OK);
    if (setjmp(task_exit) == 0) {
        task_entry(NULL);
        CHECK(false);
    }
    CHECK(listen_starts == 1U && last_kernel_delay == portMAX_DELAY);
    CHECK(last_delay_ms == 0U && receive_calls == 0U);
    CHECK(rmec_dm_listen_output.start_status == RMEC_ERROR_HARDWARE);
    CHECK(!rmec_dm_listen_output.supervision.initialized);
    return 0;
}
