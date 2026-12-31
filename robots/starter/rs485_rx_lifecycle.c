#include "FreeRTOS.h"
#include "task.h"

#include "rmec_rs485.h"
#include "rmec_application_tasks.h"
#include "rmec_system.h"

enum { STACK_WORDS = 256U, LISTEN_MS = 5000U };
rmec_task_registry_t rmec_starter_rs485_tasks;
static StaticTask_t task_storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t task_stack[STACK_WORDS];
static rmec_rs485_async_t port;

volatile struct {
    rmec_status_t init_status, start_status, receive_status, stop_status, deinit_status;
    uint32_t first_gap, generation;
    bool done;
    rmec_status_t isolation_status;
    rmec_status_t byte_status;
    uint32_t line_gaps;
    uint8_t first_byte;
} rmec_starter_rs485_observation = {
    .byte_status = RMEC_ERROR_NOT_INITIALIZED,
    .init_status = RMEC_ERROR_NOT_INITIALIZED,
    .start_status = RMEC_ERROR_NOT_INITIALIZED,
    .receive_status = RMEC_ERROR_NOT_INITIALIZED,
    .stop_status = RMEC_ERROR_NOT_INITIALIZED,
    .deinit_status = RMEC_ERROR_NOT_INITIALIZED,
    .isolation_status = RMEC_ERROR_NOT_INITIALIZED,
};

static rmec_status_t listen_for_byte(void)
{
    const TickType_t begin = xTaskGetTickCount();
    while ((TickType_t)(xTaskGetTickCount() - begin) < pdMS_TO_TICKS(LISTEN_MS)) {
        rmec_rs485_rx_event_t event;
        const rmec_status_t status = rmec_rs485_async_receive(&port, &event);
        if (status == RMEC_OK) {
            if (event.gap == 0U) {
                rmec_starter_rs485_observation.first_byte = event.byte;
                return RMEC_OK;
            }
            rmec_starter_rs485_observation.line_gaps |= event.gap;
        } else if (status != RMEC_ERROR_BUSY) {
            return status;
        }
        vTaskDelay(1U);
    }
    return RMEC_ERROR_TIMEOUT;
}

static void run(void *context)
{
    (void)context;
    rmec_application_task_begin(&rmec_starter_rs485_tasks, 0U);
    const rmec_status_t initialized = dmmc02_rs485_p4_init(&port);
    rmec_starter_rs485_observation.init_status = initialized;
    if (initialized == RMEC_OK) {
        const rmec_status_t started = rmec_rs485_async_start(&port, false);
        rmec_starter_rs485_observation.start_status = started;
        if (started == RMEC_OK) {
            rmec_rs485_rx_event_t event = {0};
            rmec_starter_rs485_observation.receive_status = rmec_rs485_async_receive(&port, &event);
            rmec_starter_rs485_observation.first_gap = event.gap;
            rmec_starter_rs485_observation.generation = event.generation;
            if (rmec_starter_rs485_observation.receive_status == RMEC_OK) {
                rmec_starter_rs485_observation.byte_status = listen_for_byte();
            }
        }
        const rmec_status_t stopped =
            rmec_rs485_async_stop(&port, (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS);
        rmec_starter_rs485_observation.stop_status = stopped;
        if (stopped == RMEC_ERROR_HARDWARE) {
            rmec_starter_rs485_observation.isolation_status = rmec_rs485_async_recover_quiesce(&port);
        }
        rmec_starter_rs485_observation.deinit_status = rmec_rs485_async_deinit(&port);
    }
    rmec_application_task_end(&rmec_starter_rs485_tasks, 0U);
    rmec_starter_rs485_observation.done = true;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000U));
    }
}

static rmec_status_t create_task(void *context)
{
    const rmec_application_task_t task = {
        .entry = run, .kind = RMEC_TASK_BACKGROUND,
        .contract = {.name = "P4 RS485 RX", .stack_words = STACK_WORDS, .priority = 1U,
                     .budget_ms = LISTEN_MS},
        .stack = task_stack, .storage = &task_storage,
    };
    return rmec_application_tasks_create(&rmec_starter_rs485_tasks, &task, 1U, context);
}

const rmec_system_application_t rmec_application = {.create_task = create_task};
