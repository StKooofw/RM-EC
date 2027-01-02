#include "FreeRTOS.h"
#include "task.h"

#include "rmec_diagnostics.h"
#include "rmec_application_tasks.h"
#include "rmec_system.h"
#include "rmec_uart.h"

enum { STACK_WORDS = 256U, BYTE_BUDGET = 8U, STALL_MS = 10U, LOG_SOURCE = 1U, LOG_CODE = 1U };
rmec_task_registry_t rmec_starter_uart_diag_tasks;
static StaticTask_t task_storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t task_stack[STACK_WORDS];
static rmec_diag_outbox_t outbox;
static rmec_event_log_t transitions;

volatile struct {
    uint32_t bytes_accepted;
    rmec_status_t init_status;
    rmec_status_t write_status;
    bool done;
    bool stalled;
    rmec_status_t deinit_status;
} rmec_starter_uart_diag_observation = {
    .init_status = RMEC_ERROR_NOT_INITIALIZED,
    .write_status = RMEC_ERROR_NOT_INITIALIZED,
    .deinit_status = RMEC_ERROR_NOT_INITIALIZED,
};

static bool try_byte(void *context, uint8_t byte)
{
    TickType_t *progress = context;
    const TickType_t now = xTaskGetTickCount();
    if (now - *progress >= pdMS_TO_TICKS(STALL_MS)) {
        rmec_starter_uart_diag_observation.stalled = true;
        return false;
    }
    size_t accepted;
    rmec_starter_uart_diag_observation.write_status =
        rmec_uart_write(rmec_board_uart_console, &byte, 1U, 0U, &accepted);
    if (accepted == 1U) { *progress = now; }
    return accepted == 1U;
}

static bool drain(TickType_t *progress)
{
    while (outbox.offset != outbox.length) {
        const uint32_t accepted =
            rmec_diag_outbox_drain(&outbox, BYTE_BUDGET, try_byte, progress);
        rmec_starter_uart_diag_observation.bytes_accepted += accepted;
        const rmec_status_t status = rmec_starter_uart_diag_observation.write_status;
        if (rmec_starter_uart_diag_observation.stalled ||
            (status != RMEC_OK && status != RMEC_ERROR_TIMEOUT)) {
            return false;
        }
        vTaskDelay(pdMS_TO_TICKS(1U));
    }
    return true;
}

static rmec_status_t release_console(void)
{
    const TickType_t begin = xTaskGetTickCount();
    for (;;) {
        const rmec_status_t status = rmec_uart_deinit(rmec_board_uart_console);
        if (status != RMEC_ERROR_BUSY) { return status; }
        if (xTaskGetTickCount() - begin >= pdMS_TO_TICKS(STALL_MS)) {
            rmec_starter_uart_diag_observation.stalled = true;
            return status;
        }
        vTaskDelay(pdMS_TO_TICKS(1U));
    }
}

static void run(void *context)
{
    (void)context;
    rmec_application_task_begin(&rmec_starter_uart_diag_tasks, 0U);
    const rmec_uart_config_t config = {
        .baud_rate = 115200U, .data_bits = 8U, .stop_bits = 1U,
        .parity = RMEC_UART_PARITY_NONE, .tx_enabled = true,
    };
    bool drained = false;
    rmec_starter_uart_diag_observation.init_status = rmec_uart_init(rmec_board_uart_console, &config);
    if (rmec_starter_uart_diag_observation.init_status == RMEC_OK) {
        rmec_fault_slot_t example = {0};
        TickType_t progress = xTaskGetTickCount();
        const uint32_t now = (uint32_t)progress * portTICK_PERIOD_MS;
        rmec_daemon_t daemon = {0};
        transitions = (rmec_event_log_t){0};
        rmec_daemon_feed(&daemon, now, LOG_SOURCE, &transitions);
        (void)rmec_fault_report(&example, LOG_SOURCE, LOG_CODE, RMEC_DIAG_WARNING, now, 1000U);
        (void)rmec_fault_report(&example, LOG_SOURCE, LOG_CODE, RMEC_DIAG_WARNING, now, 1000U);
        if (rmec_fault_write(&example.record, rmec_diag_outbox_enqueue, &outbox) && drain(&progress)) {
            const uint32_t recovered = (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
            /* Exercise a simulated transport loss and a fresh sample. */
            rmec_daemon_poll(&daemon, recovered, 1000U, true, LOG_SOURCE, &transitions);
            rmec_daemon_feed(&daemon, recovered, LOG_SOURCE, &transitions);
            (void)rmec_fault_recover(&example, recovered);
            drained = rmec_diag_event_write(RMEC_EVENT_RECOVER, recovered, LOG_SOURCE,
                                            rmec_diag_outbox_enqueue, &outbox) && drain(&progress);
            for (unsigned int i = 0; drained && i < transitions.count; ++i) {
                drained = rmec_diag_link_write(&transitions, i, rmec_diag_outbox_enqueue, &outbox) &&
                          drain(&progress);
            }
        }
    }
    if (rmec_starter_uart_diag_observation.init_status == RMEC_OK ||
        rmec_starter_uart_diag_observation.init_status == RMEC_ERROR_HARDWARE) {
        rmec_starter_uart_diag_observation.deinit_status = release_console();
    }
    rmec_application_task_end(&rmec_starter_uart_diag_tasks, 0U);
    rmec_starter_uart_diag_observation.done =
        drained && rmec_starter_uart_diag_observation.deinit_status == RMEC_OK;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000U));
    }
}

static rmec_status_t create_task(void *context)
{
    const rmec_application_task_t task = {
        .entry = run, .kind = RMEC_TASK_BACKGROUND,
        .contract = {.name = "UART diagnostics", .stack_words = STACK_WORDS, .priority = 1U,
                     .budget_ms = 1000U},
        .stack = task_stack, .storage = &task_storage,
    };
    return rmec_application_tasks_create(&rmec_starter_uart_diag_tasks, &task, 1U, context);
}

const rmec_system_application_t rmec_application = {.create_task = create_task};
