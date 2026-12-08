#include "dmmc02_spi.h"
#include "rmec_bmi088_port.h"
#include "rmec_spi_backend.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); exit(1); } } while (0)

static unsigned int configs, prepares, releases;
static rmec_status_t config_result, prepare_result, release_result;
static uint32_t now(void) { return 0U; }
static void delay(uint32_t duration_ms)
{
    (void)duration_ms;
    CHECK(false); /* This claim fixture must not reach sensor transfers. */
}
const rmec_time_source_t dmmc02_platform_time = {.now_ms = now, .delay_ms = delay};

static rmec_status_t context_status(bool transfer)
{
    return transfer ? RMEC_ERROR_NOT_SUPPORTED : RMEC_OK;
}

static rmec_status_t configure(void *binding, const rmec_spi_config_t *config)
{
    CHECK(binding != NULL && config->mode == RMEC_SPI_MODE_3 && config->max_sck_hz == 1000000U);
    CHECK(atomic_load(&dmmc02_spi2.state) == RMEC_SPI_ACTIVE);
    ++configs;
    return config_result;
}

static rmec_status_t stop(void *binding)
{
    CHECK(binding != NULL && atomic_load(&dmmc02_spi2.state) == RMEC_SPI_ACTIVE);
    ++releases;
    return release_result;
}

static const rmec_spi_backend_t backend = {.context_status = context_status, .configure = configure, .stop = stop};
static char binding;
rmec_spi_t dmmc02_spi2 = {.backend = &backend, .binding = &binding, .time = &dmmc02_platform_time};

rmec_status_t dmmc02_spi2_prepare_selects(void)
{
    CHECK(atomic_load(&dmmc02_spi2.state) == RMEC_SPI_READY);
    ++prepares;
    return prepare_result;
}

void dmmc02_spi2_select_acc(bool selected) { (void)selected; }
void dmmc02_spi2_select_gyro(bool selected) { (void)selected; }

int main(void)
{
    const rmec_spi_config_t config = {.mode = RMEC_SPI_MODE_3, .max_sck_hz = 1000000U};
    rmec_bmi088_device_t device = {0};
    CHECK(rmec_spi_init(&dmmc02_spi2, &config) == RMEC_OK);
    for (unsigned int retry = 0; retry < 3U; ++retry) {
        CHECK(rmec_bmi088_device_start(&device, &rmec_board_bmi088) == RMEC_ERROR_BUSY);
        CHECK(configs == 1U && prepares == 0U && releases == 0U);
    }
    CHECK(rmec_spi_deinit(&dmmc02_spi2) == RMEC_OK);
    config_result = RMEC_ERROR_BUSY; /* SPI123 currently owned by a peer. */
    CHECK(rmec_bmi088_device_start(&device, &rmec_board_bmi088) == RMEC_ERROR_BUSY);
    CHECK(configs == 2U && prepares == 0U && releases == 1U);

    config_result = RMEC_OK;
    prepare_result = RMEC_ERROR_HARDWARE;
    CHECK(rmec_bmi088_device_start(&device, &rmec_board_bmi088) == RMEC_ERROR_HARDWARE);
    CHECK(device.port == NULL);
    CHECK(prepares == 1U && releases == 2U);
    CHECK(atomic_load(&dmmc02_spi2.state) == RMEC_SPI_UNINITIALIZED);

    prepare_result = RMEC_OK;
    CHECK(rmec_board_bmi088.start_bus() == RMEC_OK && prepares == 1U);
    CHECK(rmec_board_bmi088.prepare_bus() == RMEC_OK && prepares == 2U);
    CHECK(atomic_load(&dmmc02_spi2.state) == RMEC_SPI_READY);
    CHECK(rmec_board_bmi088.stop_bus() == RMEC_OK);
    CHECK(releases == 3U && atomic_load(&dmmc02_spi2.state) == RMEC_SPI_UNINITIALIZED);

    prepare_result = RMEC_ERROR_HARDWARE;
    release_result = RMEC_ERROR_TIMEOUT;
    CHECK(rmec_bmi088_device_start(&device, &rmec_board_bmi088) == RMEC_ERROR_HARDWARE);
    CHECK(device.port == &rmec_board_bmi088 && device.sensor.binding == NULL);
    CHECK(atomic_load(&dmmc02_spi2.state) == RMEC_SPI_FAULTED);
    CHECK(rmec_bmi088_device_start(&device, &rmec_board_bmi088) == RMEC_ERROR_BUSY);
    CHECK(prepares == 3U && releases == 4U);
    CHECK(rmec_bmi088_device_stop(&device) == RMEC_ERROR_TIMEOUT && device.port != NULL);
    release_result = RMEC_OK;
    CHECK(rmec_bmi088_device_stop(&device) == RMEC_OK && device.port == NULL);
    CHECK(releases == 6U && atomic_load(&dmmc02_spi2.state) == RMEC_SPI_UNINITIALIZED);
    return 0;
}
