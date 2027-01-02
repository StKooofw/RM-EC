#include "dmmc02_spi.h"

#include "dmmc02_platform.h"
#include "stm32h723xx.h"
#include "stm32h7_spi.h"

enum {
    ACC_CS = 1U << 0, MOSI = 1U << 1, MISO = 1U << 2, GYRO_CS = 1U << 3,
    SCK = 1U << 13, SPI2_AF = 5,
};
_Static_assert((ACC_CS | MOSI | MISO | GYRO_CS) == 0xfU, "SPI2 GPIOC pad collision");

static stm32h7_spi2_binding_t spi2_binding = {
    .sck = {GPIOB, SCK},
    .mosi = {GPIOC, MOSI},
    .miso = {GPIOC, MISO},
    .alternate = SPI2_AF,
};
static const stm32h7_spi_pin_t acc_cs = {GPIOC, ACC_CS};
static const stm32h7_spi_pin_t gyro_cs = {GPIOC, GYRO_CS};

rmec_spi_t dmmc02_spi2 = {
    .backend = &stm32h7_spi2_backend,
    .binding = &spi2_binding,
    .time = &dmmc02_platform_time,
};

const rmec_spi_device_port_t rmec_board_gyro_spi = {
    .bus = &dmmc02_spi2, .prepare = dmmc02_spi2_prepare_selects, .select = dmmc02_spi2_select_gyro,
};

rmec_status_t dmmc02_spi2_prepare_selects(void)
{
    return stm32h7_spi2_prepare_selects(acc_cs, gyro_cs);
}

void dmmc02_spi2_select_gyro(bool selected)
{
    stm32h7_spi2_write_select(gyro_cs, !selected);
}

void dmmc02_spi2_select_acc(bool selected)
{
    stm32h7_spi2_write_select(acc_cs, !selected);
}
