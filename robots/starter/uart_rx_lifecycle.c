#include "FreeRTOS.h"
#include "task.h"

#include "rmec_system.h"
#include "rmec_uart_async.h"

#if defined(STM32F407xx)
#include "board_c/rmec_uart_async.h"
#elif defined(STM32H723xx)
#include "dmmc02/rmec_uart_async.h"
#else
#error "Provide an application UART binding for this board"
#endif

/* 115200 8N1 produces up to 116 bytes per 10 ms. Allow one late wakeup
 * without growing the task stack or draining indefinitely under load. */
enum { STACK_WORDS = 320U, READS = 50U, EVENT_CAPACITY = 16U, MAX_BATCHES = 16U };
static StaticTask_t task_storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t task_stack[STACK_WORDS];

volatile struct {
    rmec_status_t init_status, start_status, status_result, drain_status, stop_status,
        deinit_status;
    rmec_uart_async_state_t running_state;
    uint32_t run_generation, bytes, gaps;
    bool done;
    rmec_status_t final_status_result;
    uint32_t known_dropped, unknown_loss_events;
} rmec_starter_uart_rx_observation = {
    .init_status = RMEC_ERROR_NOT_INITIALIZED,
    .start_status = RMEC_ERROR_NOT_INITIALIZED,
    .status_result = RMEC_ERROR_NOT_INITIALIZED,
    .final_status_result = RMEC_ERROR_NOT_INITIALIZED,
    .drain_status = RMEC_ERROR_NOT_INITIALIZED,
    .stop_status = RMEC_ERROR_NOT_INITIALIZED,
    .deinit_status = RMEC_ERROR_NOT_INITIALIZED,
};

#ifdef RMEC_UART_PEER_CAPTURE
/* Wait for a separately started sender. Never overwrite a captured prefix. */
volatile uint8_t peer_bytes[256];
volatile bool peer_ready, peer_overflow, peer_complete;
#endif

static void observe(rmec_uart_async_t *port)
{
    rmec_uart_async_status_t status = {0};
    rmec_starter_uart_rx_observation.status_result = rmec_uart_async_get_status(port, &status);
    rmec_starter_uart_rx_observation.running_state = status.state;
    rmec_starter_uart_rx_observation.run_generation = status.run_generation;
    unsigned int remaining = READS;
#ifdef RMEC_UART_PEER_CAPTURE
    if (rmec_starter_uart_rx_observation.status_result != RMEC_OK ||
        status.state != RMEC_UART_ASYNC_RUNNING) { return; }
    peer_ready = true;
    remaining = 12000U;
    unsigned int quiet = 0U;
#endif
    while (remaining != 0U) {
        --remaining;
#ifdef RMEC_UART_PEER_CAPTURE
        const uint32_t before = rmec_starter_uart_rx_observation.bytes;
#endif
        rmec_uart_async_event_t events[EVENT_CAPACITY];
        size_t count;
        vTaskDelay(pdMS_TO_TICKS(10U));
        for (unsigned int batch = 0; batch < MAX_BATCHES; ++batch) {
            const rmec_status_t drained =
                rmec_uart_async_rx_drain(port, events, EVENT_CAPACITY, &count);
            rmec_starter_uart_rx_observation.drain_status = drained;
            for (size_t index = 0; index < count; ++index) {
                if (events[index].type == RMEC_UART_ASYNC_DATA) {
#ifdef RMEC_UART_PEER_CAPTURE
                    const uint32_t offset = rmec_starter_uart_rx_observation.bytes;
                    if (offset < sizeof peer_bytes) { peer_bytes[offset] = events[index].byte; }
                    else { peer_overflow = true; }
#endif
                    ++rmec_starter_uart_rx_observation.bytes;
                }
                rmec_starter_uart_rx_observation.gaps += events[index].type == RMEC_UART_ASYNC_GAP;
            }
            if (drained != RMEC_OK) { return; }
            if (count < EVENT_CAPACITY) { break; }
        }
#ifdef RMEC_UART_PEER_CAPTURE
        if (rmec_starter_uart_rx_observation.bytes != before) {
            if (before == 0U) { remaining = 2U * READS; }
            quiet = 0U;
        } else if (before != 0U && ++quiet == READS) {
            peer_complete = true;
            break;
        }
#endif
    }
}

static void run(void *context)
{
    rmec_uart_async_t *port = context;
    const rmec_uart_async_profile_t profile = {
        .baud_rate = 115200U,
        .directions = RMEC_UART_ASYNC_RX,
        .data_bits = 8U,
        .stop_bits = 1U,
        .parity = RMEC_UART_PARITY_NONE,
    };
    const rmec_status_t initialized = rmec_uart_async_init(port, &profile);
    rmec_starter_uart_rx_observation.init_status = initialized;
    if (initialized == RMEC_OK) {
        const rmec_status_t started = rmec_uart_async_start(port);
        rmec_starter_uart_rx_observation.start_status = started;
        if (started == RMEC_OK) {
            observe(port);
#ifdef RMEC_UART_PEER_CAPTURE
            peer_ready = false;
#endif
        }
    }
    if (initialized == RMEC_OK || initialized == RMEC_ERROR_HARDWARE) {
        /* A failed configure or stop can leave a faulted claim. Deinit
         * independently verifies isolation before releasing it. */
        rmec_starter_uart_rx_observation.stop_status = rmec_uart_async_stop(port);
        /* Stop accounts for unread data. Deinit resets these counters. */
        rmec_uart_async_status_t final_status;
        rmec_starter_uart_rx_observation.final_status_result = rmec_uart_async_get_status(port, &final_status);
        if (rmec_starter_uart_rx_observation.final_status_result == RMEC_OK) {
            rmec_starter_uart_rx_observation.known_dropped = final_status.rx_known_dropped;
            rmec_starter_uart_rx_observation.unknown_loss_events = final_status.rx_unknown_loss_events;
        }
        rmec_starter_uart_rx_observation.deinit_status = rmec_uart_async_deinit(port);
    }
    rmec_starter_uart_rx_observation.done = true;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000U));
    }
}

static rmec_status_t create_task(void *context)
{
    (void)context;
#if defined(STM32F407xx)
    rmec_uart_async_t *port = &rmec_board_c_referee_uart;
#else
    rmec_uart_async_t *port = dmmc02_uart_async_referee();
#endif
    return xTaskCreateStatic(run, "UART RX", STACK_WORDS, port, 1U, task_stack, &task_storage) !=
                   NULL
               ? RMEC_OK
               : RMEC_ERROR_INTERNAL;
}

const rmec_system_application_t rmec_application = {.create_task = create_task};
