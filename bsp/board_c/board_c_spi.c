#include "board_c_spi.h"
#include "stm32f407_spi.h"

extern const rmec_time_source_t board_c_platform_time;

static stm32f407_spi1_binding_t spi1 = {
    .sck = {GPIOB, 3U}, .miso = {GPIOB, 4U}, .mosi = {GPIOA, 7U},
    .accel_cs = {GPIOA, 4U}, .gyro_cs = {GPIOB, 0U},
    .gpio_clock_mask = RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN, .alternate = 5U,
};

rmec_spi_t board_c_spi1 = {
    .backend = &stm32f407_spi1_backend, .binding = &spi1, .time = &board_c_platform_time,
};

const rmec_spi_device_port_t rmec_board_gyro_spi = {
    .bus = &board_c_spi1, .select = board_c_spi1_select_gyro,
};

void board_c_spi1_select_acc(bool selected)
{
    stm32f407_spi_select(spi1.accel_cs, selected);
}

void board_c_spi1_select_gyro(bool selected)
{
    stm32f407_spi_select(spi1.gyro_cs, selected);
}
