#include "rmec_bmi088_port.h"
#include "dmmc02_spi.h"

extern const rmec_time_source_t dmmc02_platform_time;

static rmec_status_t transfer(void *bus, const uint8_t *tx, uint8_t *rx,
                              size_t length, uint32_t timeout_ms)
{
#ifdef RMEC_SPI2_DMA_BENCH
    extern rmec_status_t stm32h7_spi2_dma_exchange(const uint8_t *, uint8_t *, size_t, uint32_t);
    (void)bus;
    return stm32h7_spi2_dma_exchange(tx, rx, length, timeout_ms);
#else
    size_t completed;
    const rmec_status_t status = rmec_spi_transfer(bus, tx, rx, length, timeout_ms, &completed);
    return status == RMEC_OK && completed != length ? RMEC_ERROR_HARDWARE : status;
#endif
}

static rmec_status_t start(void)
{
    const rmec_spi_config_t config = {.mode = RMEC_SPI_MODE_3, .max_sck_hz = 1000000U};
    const rmec_status_t claimed = rmec_spi_init(&dmmc02_spi2, &config);
    if (claimed != RMEC_OK) { return claimed; }

    /* Configuration leaves SPI2 idle. Touch the dedicated selects after the
     * claim, before the first transfer. */
    const rmec_status_t prepared = dmmc02_spi2_prepare_selects();
    if (prepared == RMEC_OK) { return RMEC_OK; }
    const rmec_status_t released = rmec_spi_deinit(&dmmc02_spi2);
    return released == RMEC_OK ? prepared : released;
}

static void stop(void)
{
    (void)rmec_spi_deinit(&dmmc02_spi2);
}

const rmec_bmi088_port_t rmec_board_bmi088 = {
    .sensor = {.context = &dmmc02_spi2, .transfer = transfer,
               .select_accel = dmmc02_spi2_select_acc, .select_gyro = dmmc02_spi2_select_gyro,
               .time = &dmmc02_platform_time},
    .start_bus = start, .stop_bus = stop,
    .mount = {{1, 2, 3}}, /* Sensor axes until installation is known. */
};
