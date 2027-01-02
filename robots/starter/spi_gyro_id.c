#include "FreeRTOS.h"
#include "task.h"

#include "rmec_spi.h"
#include "rmec_application_tasks.h"
#include "rmec_system.h"

enum { STACK_WORDS = 256U, ROUNDS = 32U, PERIOD_MS = 10U, GYRO_ID = 0x0FU };
rmec_task_registry_t rmec_starter_spi_tasks;
static StaticTask_t task_storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t task_stack[STACK_WORDS];

volatile struct {
    uint32_t start_status, transfer_status, release_status, valid_reads, last_id, done;
} rmec_starter_spi_observation = {
    .start_status = RMEC_ERROR_NOT_INITIALIZED,
    .transfer_status = RMEC_ERROR_NOT_INITIALIZED,
    .release_status = RMEC_ERROR_NOT_INITIALIZED,
};

static rmec_status_t start_bus(void)
{
    const rmec_spi_config_t config = {.mode = RMEC_SPI_MODE_3, .max_sck_hz = 500000U};
    rmec_status_t status = rmec_spi_init(rmec_board_gyro_spi.bus, &config);
    if (status == RMEC_OK && rmec_board_gyro_spi.prepare != NULL) {
        status = rmec_board_gyro_spi.prepare();
        if (status != RMEC_OK) {
            rmec_starter_spi_observation.release_status = rmec_spi_deinit(rmec_board_gyro_spi.bus);
        }
    }
    return status;
}

static rmec_status_t read_id(void)
{
    const uint8_t tx[] = {0x80U, 0U}; /* Read GYRO_CHIP_ID (register 0). */
    uint8_t rx[sizeof tx];
    size_t completed;
    rmec_board_gyro_spi.select(true);
    const rmec_status_t status =
        rmec_spi_transfer(rmec_board_gyro_spi.bus, tx, rx, sizeof tx, 10U, &completed);
    rmec_board_gyro_spi.select(false);
    if (status != RMEC_OK) {
        return status;
    }
    if (completed != sizeof tx) {
        return RMEC_ERROR_HARDWARE;
    }
    rmec_starter_spi_observation.last_id = rx[1];
    return rx[1] == GYRO_ID ? RMEC_OK : RMEC_ERROR_NOT_SUPPORTED;
}

static void run(void *context)
{
    (void)context;
    rmec_application_task_begin(&rmec_starter_spi_tasks, 0U);
    const rmec_status_t started = start_bus();
    rmec_starter_spi_observation.start_status = started;
    if (started == RMEC_OK) {
        TickType_t release = xTaskGetTickCount();
        for (unsigned int i = 0; i < ROUNDS; ++i) {
            const rmec_status_t status = read_id();
            rmec_starter_spi_observation.transfer_status = status;
            if (status != RMEC_OK) {
                break;
            }
            ++rmec_starter_spi_observation.valid_reads;
            (void)xTaskPeriodicDelay(&release, pdMS_TO_TICKS(PERIOD_MS));
        }
        rmec_starter_spi_observation.release_status = rmec_spi_deinit(rmec_board_gyro_spi.bus);
    }
    rmec_application_task_end(&rmec_starter_spi_tasks, 0U);
    rmec_starter_spi_observation.done = 1U;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000U));
    }
}

static rmec_status_t create_task(void *context)
{
    const rmec_application_task_t task = {
        .entry = run, .kind = RMEC_TASK_BACKGROUND,
        .contract = {.name = "SPI device ID", .stack_words = STACK_WORDS, .priority = 1U,
                     .budget_ms = ROUNDS * PERIOD_MS},
        .stack = task_stack, .storage = &task_storage,
    };
    return rmec_application_tasks_create(&rmec_starter_spi_tasks, &task, 1U, context);
}

const rmec_system_application_t rmec_application = {.create_task = create_task};
