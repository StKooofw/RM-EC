#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>

#include "rmec_uart_async_backend.h"

#include "../../robots/starter/uart_rx_lifecycle.c"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static rmec_uart_async_claim_t claim;
static rmec_uart_async_rx_slot_t ring[16];
static rmec_status_t configure_result, stop_result, release_result;
static unsigned int stops, releases;
static bool inject_fault;
static jmp_buf done;
static void (*entry)(void *);
static void *task_context;

static rmec_status_t context_status(bool active) { (void)active; return RMEC_OK; }
static uintptr_t enter(void) { return 0U; }
static void leave(uintptr_t mask) { CHECK(mask == 0U); }
static uint32_t now(const void *hardware) { CHECK(hardware == &claim); return 10U; }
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
static rmec_uart_async_t uart = {.binding = &binding, .rx_slots = ring, .rx_capacity = 16U};

rmec_uart_async_t *dmmc02_uart_async_referee(void) { return &uart; }

TaskHandle_t xTaskCreateStatic(void (*task)(void *), const char *name,
                              configSTACK_DEPTH_TYPE words, void *context,
                              UBaseType_t priority, StackType_t *stack, StaticTask_t *storage)
{
    CHECK(task && name && words == 320U && context == &uart && priority == 1U && stack && storage);
    entry = task;
    task_context = context;
    return storage;
}

void vTaskDelay(TickType_t ticks)
{
    if (ticks == 1000U) { longjmp(done, 1); }
    CHECK(ticks == 10U);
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
    const bool acquired = configured == RMEC_OK || configured == RMEC_ERROR_HARDWARE;
    CHECK(rmec_starter_uart_rx_observation.done);
    CHECK(rmec_starter_uart_rx_observation.init_status == configured);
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
    }
}

int main(void)
{
    CHECK(rmec_application.create_task(NULL) == RMEC_OK);
    exercise(RMEC_ERROR_NOT_SUPPORTED, RMEC_OK, RMEC_OK, false);
    exercise(RMEC_ERROR_HARDWARE, RMEC_OK, RMEC_OK, false);
    exercise(RMEC_OK, RMEC_OK, RMEC_OK, false);
    exercise(RMEC_OK, RMEC_ERROR_HARDWARE, RMEC_OK, false);
    exercise(RMEC_OK, RMEC_ERROR_HARDWARE, RMEC_ERROR_HARDWARE, true);
    return 0;
}
