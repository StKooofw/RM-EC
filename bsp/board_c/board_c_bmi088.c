#include "rmec_bmi088_board.h"
#include "board_c_spi.h"

extern const rmec_time_source_t board_c_platform_time;

static rmec_status_t transfer(void *bus, const uint8_t *tx, uint8_t *rx,
                              size_t length, uint32_t timeout_ms)
{
    size_t completed;
    const rmec_status_t status = rmec_spi_transfer(bus, tx, rx, length, timeout_ms, &completed);
    return status == RMEC_OK && completed != length ? RMEC_ERROR_HARDWARE : status;
}

static rmec_status_t start(void)
{
    const rmec_spi_config_t config = {.mode = RMEC_SPI_MODE_3, .max_sck_hz = 1000000U};
    return rmec_spi_init(&board_c_spi1, &config);
}

static rmec_status_t stop(void)
{
    return rmec_spi_deinit(&board_c_spi1);
}

const rmec_bmi088_port_t rmec_board_bmi088 = {
    .sensor = {.context = &board_c_spi1, .transfer = transfer,
               .select_accel = board_c_spi1_select_acc, .select_gyro = board_c_spi1_select_gyro,
               .time = &board_c_platform_time},
    .start_bus = start, .stop_bus = stop,
    .mount = {{1, 2, 3}}, /* Sensor axes until installation is known. */
};
