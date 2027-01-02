#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>

#include "rmec_uart_async_backend.h"

#include "../../robots/starter/uart_rx_lifecycle.c"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static rmec_uart_async_claim_t claim;
static rmec_uart_async_rx_slot_t ring[511];
static rmec_status_t configure_result, stop_result, release_result;
static unsigned int stops, releases;
static bool inject_fault, stream;

static unsigned int intervals;
#ifdef RMEC_UART_PEER_CAPTURE
static unsigned int first, length;
#else
static unsigned int extra_bytes;
#endif
static jmp_buf done;
static void (*entry)(void *);
static void *task_context;

static rmec_status_t context_status(bool active) { (void)active; return RMEC_OK; }
static uintptr_t enter(void) { return 0U; }
static void leave(uintptr_t mask) { CHECK(mask == 0U); }
/* UART time wraps during a batch and is independent of scheduler ticks. */
static uint32_t event_clock(void) { return UINT32_MAX - 7U + intervals * 10U; }
static uint32_t now(const void *hardware) { CHECK(hardware == &claim); return event_clock(); }
static rmec_status_t configure(const void *hardware, const rmec_uart_async_profile_t *profile)
{
    CHECK(hardware == &claim && profile->baud_rate == 115200U);
    return configure_result;
}
static rmec_status_t prepare(const void *hardware) { CHECK(hardware == &claim); return RMEC_OK; }
static void enable(const void *hardware) { CHECK(hardware == &claim); }
static rmec_status_t stop(const void *hardware)
{
    CHECK(hardware == &claim && claim.owner != NULL);
    ++stops;
    return stop_result;
}
static rmec_status_t release(const void *hardware)
{
    CHECK(hardware == &claim && claim.owner != NULL && stops == 1U);
    ++releases;
    return release_result;
}
static const rmec_uart_async_backend_t backend = {
    .context_status = context_status, .enter_critical = enter, .exit_critical = leave,
    .now_ms = now, .configure = configure, .prepare_rx = prepare, .enable_irq = enable,
    .stop = stop, .release = release,
};
static const rmec_uart_async_binding_t binding = {
    .backend = &backend, .hardware = &claim, .claim = &claim,
    .capabilities = {.directions = RMEC_UART_ASYNC_RX},
};
static rmec_uart_async_t uart = {.binding = &binding, .rx_slots = ring, .rx_capacity = sizeof ring / sizeof ring[0]};

static const rmec_time_source_t clock_source = {.now_ms = event_clock};
const rmec_uart_inputs_t rmec_board_uart_inputs = {
    .time = &clock_source,
    .referee = &uart,
    .referee_profile = {
        .baud_rate = 115200U, .directions = RMEC_UART_ASYNC_RX,
        .data_bits = 8U, .stop_bits = 1U, .parity = RMEC_UART_PARITY_NONE,
    },
};

TickType_t xTaskGetTickCount(void) { return intervals * 10U; }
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

TaskHandle_t xTaskCreateStatic(void (*task)(void *), const char *name,
                              configSTACK_DEPTH_TYPE words, void *context,
                              UBaseType_t priority, StackType_t *stack, StaticTask_t *storage)
{
    CHECK(task && name && words == 320U && context == &uart && priority == 1U && stack && storage);
    entry = task;
    task_context = context;
    return ++creations == 1U ? NULL : storage;
}

void vTaskDelay(TickType_t ticks)
{
    if (ticks == 1000U) { longjmp(done, 1); }
    CHECK(ticks == 10U);
    if (stream) {
#ifdef RMEC_UART_PEER_CAPTURE
        CHECK(peer_ready);
        ++intervals;
        if (intervals >= first && length != 0U) {
            const unsigned int n = length > 115U ? 115U : length;
            for (unsigned int i = 0; i < n; ++i) {
                rmec_uart_async_isr_data(&uart, (uint8_t)(length - i), event_clock() - 7U);
            }
            length -= n;
        }
#else
        /* 115200 8N1 delivers 576 bytes every five 10 ms intervals. */
        ++intervals;
        unsigned int bytes = intervals % 5U == 0U ? 116U : 115U;
        if (intervals == 50U) { bytes += extra_bytes; }
        for (unsigned int i = 0; i < bytes; ++i) {
            /* Only the first byte is nine ms old, across the clock wrap. */
            const uint32_t age = intervals == 1U && i == 0U ? 9U : 7U;
            rmec_uart_async_isr_data(&uart, (uint8_t)i, event_clock() - age);
        }
#endif
    }
    if (inject_fault) {
        rmec_uart_async_isr_fault(&uart, 0U, 0U, true, 10U);
        inject_fault = false;
    }
}

static void exercise(rmec_status_t configured, rmec_status_t stopped,
                     rmec_status_t released, bool rx_fault)
{
    CHECK(!claim.owner);
    configure_result = configured;
    stop_result = stopped;
    release_result = released;
    inject_fault = rx_fault;
    stops = releases = 0U;
    if (setjmp(done) == 0) { entry(task_context); CHECK(false); }
    rmec_task_slot_t slot;
    CHECK(rmec_application_task_snapshot(&rmec_starter_uart_rx_tasks, 0U, &slot));
    CHECK(!slot.running && slot.kind == RMEC_TASK_BACKGROUND && slot.stats.runs != 0U);
    CHECK(slot.stats.stack_free_words == 96U && !locked);
    const bool acquired = configured == RMEC_OK || configured == RMEC_ERROR_HARDWARE;
    CHECK(rmec_starter_uart_rx_observation.done);
    CHECK(rmec_starter_uart_rx_observation.init_status == configured);
    if (stream && rmec_starter_uart_rx_observation.bytes != 0U) {
#ifdef RMEC_UART_PEER_CAPTURE
        CHECK(rmec_starter_uart_rx_observation.max_age_ms == 7U);
#else
        CHECK(rmec_starter_uart_rx_observation.max_age_ms == 9U);
#endif
    }
    CHECK(stops == acquired && releases == acquired);
    if (acquired) {
        CHECK(rmec_starter_uart_rx_observation.stop_status == stopped);
        CHECK(rmec_starter_uart_rx_observation.deinit_status == released);
        CHECK(claim.owner == (released == RMEC_OK ? NULL : &uart));
    } else {
        CHECK(claim.owner == NULL);
    }
    if (rx_fault) {
        CHECK(rmec_starter_uart_rx_observation.drain_status == RMEC_ERROR_HARDWARE);
        CHECK(rmec_starter_uart_rx_observation.gaps == 1U);
        CHECK(rmec_starter_uart_rx_observation.unknown_loss_events == 1U);
    }
}

int main(void)
{
    CHECK(rmec_application.create_task(NULL) == RMEC_ERROR_INTERNAL);
    CHECK(rmec_application.create_task(NULL) == RMEC_OK);
    CHECK(rmec_application.create_task(NULL) == RMEC_ERROR_BUSY);
    CHECK(creations == 2U);
#ifdef RMEC_UART_PEER_CAPTURE
    stream = true;
    first = 12000U;
    exercise(RMEC_OK, RMEC_OK, RMEC_OK, false);
    CHECK(intervals == 12000U && !peer_ready && !peer_complete && !peer_overflow);
    intervals = 0U;
    length = 256U;
    exercise(RMEC_OK, RMEC_OK, RMEC_OK, false);
    CHECK(intervals == 12052U && !peer_ready && peer_complete && !peer_overflow);
    CHECK(rmec_starter_uart_rx_observation.bytes == 256U);
    for (unsigned int i = 0; i < 256U; ++i) { CHECK(peer_bytes[i] == (uint8_t)(256U - i)); }
    first = 1U;
    intervals = 0U;
    length = 12000U;
    peer_complete = false;
    rmec_starter_uart_rx_observation.bytes = 0U;
    exercise(RMEC_OK, RMEC_OK, RMEC_OK, false);
    CHECK(intervals == 101U && !peer_ready && !peer_complete && peer_overflow);
    CHECK(rmec_starter_uart_rx_observation.bytes == 101U * 115U);
    for (unsigned int i = 0; i < 256U; ++i) { CHECK(peer_bytes[i] == (uint8_t)(12000U - i)); }
    stream = false;
    exercise(RMEC_OK, RMEC_OK, RMEC_OK, true);
    CHECK(!peer_ready && !peer_complete);
#else
    exercise(RMEC_ERROR_NOT_SUPPORTED, RMEC_OK, RMEC_OK, false);
    exercise(RMEC_ERROR_HARDWARE, RMEC_OK, RMEC_OK, false);
    stream = true;
    exercise(RMEC_OK, RMEC_OK, RMEC_OK, false);
    CHECK(intervals == 50U && rmec_starter_uart_rx_observation.bytes == 5760U);
    CHECK(rmec_starter_uart_rx_observation.gaps == 0U);
    CHECK(rmec_starter_uart_rx_observation.known_dropped == 0U);
    extra_bytes = 115U;
    intervals = 0U;
    const uint32_t previous_bytes = rmec_starter_uart_rx_observation.bytes;
    exercise(RMEC_OK, RMEC_OK, RMEC_OK, false);
    CHECK(intervals == 50U && rmec_starter_uart_rx_observation.bytes - previous_bytes == 5875U);
    CHECK(rmec_starter_uart_rx_observation.gaps == 0U);
    CHECK(rmec_starter_uart_rx_observation.known_dropped == 0U);
    extra_bytes = 230U;
    intervals = 0U;
    const uint32_t before_overload = rmec_starter_uart_rx_observation.bytes;
    exercise(RMEC_OK, RMEC_OK, RMEC_OK, false);
    CHECK(rmec_starter_uart_rx_observation.final_status_result == RMEC_OK);
    CHECK(rmec_starter_uart_rx_observation.bytes - before_overload == 5900U);
    CHECK(rmec_starter_uart_rx_observation.gaps == 0U);
    CHECK(rmec_starter_uart_rx_observation.known_dropped == 90U);
    CHECK(rmec_starter_uart_rx_observation.unknown_loss_events == 0U);
    stream = false;
    exercise(RMEC_OK, RMEC_ERROR_HARDWARE, RMEC_OK, false);
    exercise(RMEC_OK, RMEC_ERROR_HARDWARE, RMEC_ERROR_HARDWARE, true);
    /* The previous owner still holds the faulted instance. */
    stops = releases = 0U;
    if (setjmp(done) == 0) { entry(task_context); CHECK(false); }
    CHECK(rmec_starter_uart_rx_observation.init_status == RMEC_ERROR_BUSY);
    CHECK(stops == 0U && releases == 0U && claim.owner == &uart);
#endif
    return 0;
}
