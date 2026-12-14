#include "FreeRTOS.h"
#include "task.h"

#include "rmec_rs485.h"
#include "rmec_system.h"

enum { STACK_WORDS = 256U };
static StaticTask_t task_storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t task_stack[STACK_WORDS];
static rmec_rs485_async_t port;

volatile struct {
    rmec_status_t init_status, start_status, receive_status, stop_status, deinit_status;
    uint32_t first_gap, generation;
    bool done;
    rmec_status_t isolation_status;
} rmec_starter_rs485_observation = {
    .init_status = RMEC_ERROR_NOT_INITIALIZED,
    .start_status = RMEC_ERROR_NOT_INITIALIZED,
    .receive_status = RMEC_ERROR_NOT_INITIALIZED,
    .stop_status = RMEC_ERROR_NOT_INITIALIZED,
    .deinit_status = RMEC_ERROR_NOT_INITIALIZED,
    .isolation_status = RMEC_ERROR_NOT_INITIALIZED,
};

static void run(void *context)
{
    (void)context;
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
        }
        const rmec_status_t stopped =
            rmec_rs485_async_stop(&port, (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS);
        rmec_starter_rs485_observation.stop_status = stopped;
        if (stopped == RMEC_ERROR_HARDWARE) {
            rmec_starter_rs485_observation.isolation_status = rmec_rs485_async_recover_quiesce(&port);
        }
        rmec_starter_rs485_observation.deinit_status = rmec_rs485_async_deinit(&port);
    }
    rmec_starter_rs485_observation.done = true;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000U));
    }
}

static rmec_status_t create_task(void *context)
{
    return xTaskCreateStatic(run, "P4 RS485 RX", STACK_WORDS, context, 1U, task_stack,
                             &task_storage) != NULL
               ? RMEC_OK
               : RMEC_ERROR_INTERNAL;
}

const rmec_system_application_t rmec_application = {.create_task = create_task};
