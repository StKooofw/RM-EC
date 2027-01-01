#include "rmec_application_tasks.h"
#include "rmec_rs485.h"
#include "rmec_rs485_rx.h"
#include "rmec_system.h"

static rmec_task_registry_t tasks;
static StaticTask_t storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t stack[256];
static volatile struct {
    rmec_status_t status;
    uint32_t bytes, gaps;
    uint8_t last_byte;
} observation = {.status = RMEC_ERROR_NOT_INITIALIZED};

static void on_byte(void *context, uint8_t byte)
{
    (void)context;
    observation.last_byte = byte;
    ++observation.bytes;
}

static void on_gap(void *context)
{
    (void)context;
    ++observation.gaps;
}

static void receive(void *context)
{
    const rmec_rs485_rx_sink_t sink = {on_byte, on_gap, context};
    rmec_application_task_begin(&tasks, 0U);
    observation.status = dmmc02_rs485.start(false);
    if (observation.status == RMEC_OK) {
        observation.status = rmec_rs485_rx_poll(&dmmc02_rs485, &sink, 32U);
        dmmc02_rs485.stop();
    }
    rmec_application_task_end(&tasks, 0U);
    for (;;) { vTaskDelay(pdMS_TO_TICKS(1000U)); }
}

static rmec_status_t create(void *context)
{
    const rmec_application_task_t task = {
        .entry = receive, .kind = RMEC_TASK_BACKGROUND,
        .contract = {.name = "P4 poll", .stack_words = 256U, .priority = 1U, .budget_ms = 100U},
        .stack = stack, .storage = &storage,
    };
    return rmec_application_tasks_create(&tasks, &task, 1U, context);
}

const rmec_system_application_t rmec_application = {.create_task = create};
