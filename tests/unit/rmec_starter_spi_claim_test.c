#include <stdio.h>
#include <stdlib.h>

#include "rmec_spi_backend.h"

#include "../../robots/starter/spi_gyro_id.c"

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "line %d: %s\n", __LINE__, #condition);                                \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

static unsigned int prepares, releases;
static uint32_t last_sck;
static rmec_status_t prepare_status, release_status;
static uint32_t now(void)
{
    return 0U;
}
static const rmec_time_source_t clock_source = {.now_ms = now};
static char binding;

static rmec_status_t context_status(bool transfer)
{
    CHECK(!transfer);
    return RMEC_OK;
}

static rmec_status_t configure(void *hardware, const rmec_spi_config_t *config)
{
    CHECK(hardware == &binding && config->mode == RMEC_SPI_MODE_3);
    last_sck = config->max_sck_hz;
    return RMEC_OK;
}

static rmec_status_t stop(void *hardware)
{
    CHECK(hardware == &binding);
    ++releases;
    return release_status;
}

static const rmec_spi_backend_t backend = {
    .context_status = context_status,
    .configure = configure,
    .stop = stop,
};
static rmec_spi_t dmmc02_spi2 = {.backend = &backend, .binding = &binding, .time = &clock_source};

static rmec_status_t prepare_selects(void)
{
    CHECK(atomic_load(&dmmc02_spi2.state) == RMEC_SPI_READY && last_sck == 500000U);
    ++prepares;
    return prepare_status;
}

static void select_gyro(bool selected)
{
    (void)selected;
    CHECK(false);
}
const rmec_spi_device_port_t rmec_board_gyro_spi = {
    .bus = &dmmc02_spi2, .prepare = prepare_selects, .select = select_gyro,
};
#include "starter_bus_task.h"

TickType_t xTaskGetTickCount(void) { return 0U; }
void vTaskDelay(TickType_t ticks)
{
    CHECK(ticks == 1000U && rmec_starter_spi_observation.done);
    longjmp(task_finished, 1);
}
TickType_t xTaskPeriodicDelay(TickType_t *release, TickType_t period)
{
    (void)release;
    (void)period;
    CHECK(false);
    return pdFALSE;
}

int main(void)
{
    const rmec_spi_config_t peer = {.mode = RMEC_SPI_MODE_3, .max_sck_hz = 1000000U};
    CHECK(rmec_spi_init(&dmmc02_spi2, &peer) == RMEC_OK);
    exercise_task(&rmec_starter_spi_tasks, RMEC_TASK_BACKGROUND, 1U);
    CHECK(rmec_starter_spi_observation.start_status == RMEC_ERROR_BUSY);
    CHECK(prepares == 0U && releases == 0U && last_sck == 1000000U);
    CHECK(rmec_spi_deinit(&dmmc02_spi2) == RMEC_OK);

    prepare_status = RMEC_ERROR_HARDWARE;
    CHECK(start_bus() == RMEC_ERROR_HARDWARE && prepares == 1U && releases == 2U);
    CHECK(rmec_starter_spi_observation.release_status == RMEC_OK);
    CHECK(atomic_load(&dmmc02_spi2.state) == RMEC_SPI_UNINITIALIZED);

    release_status = RMEC_ERROR_TIMEOUT;
    CHECK(start_bus() == RMEC_ERROR_HARDWARE && prepares == 2U && releases == 3U);
    CHECK(rmec_starter_spi_observation.release_status == RMEC_ERROR_TIMEOUT);
    CHECK(atomic_load(&dmmc02_spi2.state) == RMEC_SPI_FAULTED);
    CHECK(start_bus() == RMEC_ERROR_BUSY && prepares == 2U && releases == 3U);
    return 0;
}
