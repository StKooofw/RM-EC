#include <setjmp.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "rmec_uart_backend.h"
#include "../../robots/starter/uart_diagnostics.c"

#define CHECK(expr)                                                        \
    do {                                                                   \
        if (!(expr)) {                                                     \
            fprintf(stderr, "%d: %s\n", __LINE__, #expr);                  \
            exit(1);                                                       \
        }                                                                  \
    } while (0)

static TickType_t tick, delay_extra, tx_pause;
static unsigned delays, sent, busy;
static char wire[256];
static rmec_status_t failure;
static bool lifecycle, pause_after_line;
static jmp_buf idle;
static unsigned stop_calls, busy_stops;
static rmec_status_t init_result, stop_result;

TickType_t xTaskGetTickCount(void) { return tick; }

void vTaskDelay(TickType_t ticks)
{
    if (ticks == 1000U) { longjmp(idle, 1); }
    CHECK(++delays <= 100U);
    if (pause_after_line && outbox.offset == outbox.length) {
        delay_extra = 9U;
        pause_after_line = false;
    }
    tick += ticks + delay_extra;
    delay_extra = 0U;
}

static bool locked;
void taskENTER_CRITICAL(void) { CHECK(!locked); locked = true; }
void taskEXIT_CRITICAL(void) { CHECK(locked); locked = false; }
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t task)
{
    CHECK(!task && !locked);
    return 96U;
}
static unsigned int creations;
BaseType_t xTaskGetSchedulerState(void) { return taskSCHEDULER_NOT_STARTED; }

TaskHandle_t xTaskCreateStatic(void (*entry)(void *), const char *name, configSTACK_DEPTH_TYPE words,
                              void *arg, UBaseType_t priority, StackType_t *stack, StaticTask_t *storage)
{
    (void)entry; (void)name; (void)words; (void)arg; (void)priority; (void)stack;
    return ++creations == 1U ? NULL : storage;
}

static rmec_status_t context(bool transfer)
{
    CHECK(transfer || lifecycle);
    return RMEC_OK;
}

static rmec_status_t transmit(const void *binding, uint8_t byte)
{
    (void)binding;
    if (!lifecycle) { CHECK(byte == 'a' + sent); }
    if (sent > 0 && busy > 0) {
        --busy;
        return failure;
    }
    CHECK(sent + 1U < sizeof wire);
    wire[sent++] = (char)byte;
    wire[sent] = '\0';
    tick += tx_pause;
    tx_pause = 0U;
    return RMEC_OK;
}

static rmec_status_t configure(const void *binding, const rmec_uart_config_t *config, bool reconfigure)
{
    (void)binding;
    CHECK(!reconfigure && config->tx_enabled && !config->rx_enabled);
    return init_result;
}

static rmec_status_t stop(const void *binding, bool faulted)
{
    (void)binding;
    CHECK(faulted == (init_result == RMEC_ERROR_HARDWARE));
    return ++stop_calls <= busy_stops ? RMEC_ERROR_BUSY : stop_result;
}

static const rmec_uart_backend_t backend = {
    .context_status = context, .try_write = transmit, .configure = configure, .stop = stop,
};
static rmec_uart_t mock_console = {
    .backend = &backend, .config = {.tx_enabled = true, .data_bits = 8}, .status = {.state = RMEC_UART_READY},
};
rmec_uart_t *const rmec_board_uart_console = &mock_console;

static void exercise(rmec_status_t init, unsigned waits, unsigned write_failures)
{
    lifecycle = true;
    init_result = init;
    busy_stops = waits;
    busy = write_failures;
    stop_calls = sent = delays = 0U;
    tick = UINT32_MAX - 10U;
    outbox = (rmec_diag_outbox_t){0};
    mock_console.status = (rmec_uart_status_t){0};
    rmec_starter_uart_diag_observation.done = false;
    rmec_starter_uart_diag_observation.stalled = false;
    if (setjmp(idle) == 0) { run(NULL); CHECK(false); }
    rmec_task_slot_t slot;
    CHECK(rmec_application_task_snapshot(&rmec_starter_uart_diag_tasks, 0U, &slot));
    CHECK(!slot.running && slot.kind == RMEC_TASK_BACKGROUND && slot.stats.runs != 0U);
    CHECK(slot.stats.stack_free_words == 96U && !locked);
    CHECK(rmec_starter_uart_diag_observation.init_status == init);
}

int main(void)
{
    CHECK(rmec_application.create_task(NULL) == RMEC_ERROR_INTERNAL);
    CHECK(rmec_application.create_task(NULL) == RMEC_OK);
    CHECK(rmec_application.create_task(NULL) == RMEC_ERROR_BUSY);
    CHECK(creations == 2U);
    CHECK(rmec_diag_outbox_enqueue(&outbox, "abc", 3));
    failure = RMEC_ERROR_BUSY;
    busy = 3;
    TickType_t progress = tick;
    CHECK(drain(&progress) && sent == 3 && rmec_starter_uart_diag_observation.bytes_accepted == 3);
    CHECK(rmec_starter_uart_diag_observation.write_status == RMEC_OK);
    CHECK(!rmec_starter_uart_diag_observation.stalled);

    CHECK(rmec_diag_outbox_enqueue(&outbox, "abc", 3));
    sent = delays = 0;
    tick = UINT32_MAX - 4U;
    busy = 1000;
    progress = tick;
    CHECK(!drain(&progress));
    CHECK(delays == 10U && rmec_starter_uart_diag_observation.stalled);
    CHECK(sent == 1 && outbox.offset == 1 && rmec_starter_uart_diag_observation.bytes_accepted == 4);
    CHECK(rmec_starter_uart_diag_observation.write_status == RMEC_ERROR_TIMEOUT);
    failure = RMEC_ERROR_HARDWARE;
    delays = 0;
    progress = tick;
    rmec_starter_uart_diag_observation.stalled = false;
    CHECK(!drain(&progress) && sent == 1 && outbox.offset == 1);
    CHECK(delays == 0);
    CHECK(rmec_starter_uart_diag_observation.write_status == RMEC_ERROR_HARDWARE);
    /* A failed setup still belongs to its original owner. */
    lifecycle = true;
    init_result = RMEC_ERROR_HARDWARE;
    mock_console.status = (rmec_uart_status_t){0};
    const rmec_uart_config_t config = {
        .baud_rate = 115200U, .data_bits = 8U, .stop_bits = 1U, .tx_enabled = true,
    };
    CHECK(rmec_uart_init(&mock_console, &config) == RMEC_ERROR_HARDWARE);
    if (setjmp(idle) == 0) { run(NULL); CHECK(false); }
    CHECK(stop_calls == 0U && mock_console.status.state == RMEC_UART_FAULTED);
    CHECK(rmec_starter_uart_diag_observation.init_status == RMEC_ERROR_BUSY);
    CHECK(rmec_uart_deinit(&mock_console) == RMEC_OK && stop_calls == 1U);
    exercise(RMEC_OK, 2U, 0U);
    CHECK(stop_calls == 3U && mock_console.status.state == RMEC_UART_UNINITIALIZED);
    CHECK(rmec_starter_uart_diag_observation.done);
    CHECK(strstr(wire, "\r\nlink 4294967285 1 1\r\n") != NULL);
    CHECK(strstr(wire, "\r\nlink 4294967292 1 2\r\nlink 4294967292 1 1\r\n") != NULL);
    /* The first byte progresses at t=0. A retry at t=9 is timely, t=10 is not. */
    failure = RMEC_ERROR_BUSY;
    exercise(RMEC_OK, 0U, 9U);
    CHECK(rmec_starter_uart_diag_observation.done && !rmec_starter_uart_diag_observation.stalled);
    CHECK(sent > 1U && stop_calls == 1U);
    exercise(RMEC_OK, 0U, 10U);
    CHECK(!rmec_starter_uart_diag_observation.done && rmec_starter_uart_diag_observation.stalled);
    CHECK(delays == 10U && sent == 1U && outbox.offset == 1U && stop_calls == 1U);
    CHECK(mock_console.status.state == RMEC_UART_UNINITIALIZED);
    /* A late wake spans tick wrap even if TX is ready on the next call. */
    delay_extra = 13U;
    exercise(RMEC_OK, 0U, 1U);
    CHECK(!rmec_starter_uart_diag_observation.done && rmec_starter_uart_diag_observation.stalled);
    CHECK(delays == 1U && tick == 3U && sent == 1U && stop_calls == 1U);
    /* A new outbox line must not rearm the deadline for a stalled task. */
    pause_after_line = true;
    exercise(RMEC_OK, 0U, 0U);
    CHECK(!pause_after_line && !rmec_starter_uart_diag_observation.done);
    CHECK(rmec_starter_uart_diag_observation.stalled && stop_calls == 1U);
    CHECK(sent != 0U && strchr(wire, '\n') == wire + sent - 1U && outbox.offset == 0U);
    /* Preemption between bytes can also exhaust the budget within one batch. */
    tx_pause = 10U;
    exercise(RMEC_OK, 0U, 0U);
    CHECK(!rmec_starter_uart_diag_observation.done && rmec_starter_uart_diag_observation.stalled);
    CHECK(delays == 0U && sent == 1U && outbox.offset == 1U && stop_calls == 1U);
    failure = RMEC_ERROR_HARDWARE;
    stop_result = RMEC_ERROR_HARDWARE;
    exercise(RMEC_OK, 1U, 0U);
    CHECK(stop_calls == 2U && mock_console.status.state == RMEC_UART_UNINITIALIZED);
    CHECK(!rmec_starter_uart_diag_observation.done);
    CHECK(rmec_starter_uart_diag_observation.deinit_status == RMEC_ERROR_HARDWARE);
    stop_result = RMEC_OK;
    exercise(RMEC_ERROR_BUSY, 0U, 0U);
    CHECK(stop_calls == 0U && !rmec_starter_uart_diag_observation.done);
    exercise(RMEC_ERROR_HARDWARE, 0U, 0U);
    CHECK(stop_calls == 1U && mock_console.status.state == RMEC_UART_UNINITIALIZED);
    exercise(RMEC_OK, 0U, 1U);
    CHECK(stop_calls == 1U && !rmec_starter_uart_diag_observation.done);
    exercise(RMEC_OK, 100U, 0U);
    CHECK(stop_calls == 11U && mock_console.status.state == RMEC_UART_READY);
    CHECK(rmec_starter_uart_diag_observation.deinit_status == RMEC_ERROR_BUSY);
    CHECK(!rmec_starter_uart_diag_observation.done && rmec_starter_uart_diag_observation.stalled);
    return 0;
}
