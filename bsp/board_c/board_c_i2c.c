#include "board_c_i2c.h"

#include "stm32f407_i2c.h"

/* Supplied by the Board C platform. */
extern const rmec_time_source_t board_c_platform_time;

enum { I2C3_SCL_HZ = 400000U };

static const stm32f407_i2c_binding_t i2c3_binding = {
    .instance = I2C3,
    .enable_mask = RCC_APB1ENR_I2C3EN,
    .reset_mask = RCC_APB1RSTR_I2C3RST,
    .scl = { GPIOA, RCC_AHB1ENR_GPIOAEN, 8U },
    .sda = { GPIOC, RCC_AHB1ENR_GPIOCEN, 9U },
    .alternate = 4U,
    .pclk_hz = 42000000U,
    .scl_hz = I2C3_SCL_HZ,
};

rmec_i2c_t board_c_i2c3 = {
    .backend = &stm32f407_i2c_backend,
    .binding = &i2c3_binding,
    .time = &board_c_platform_time,
};

const rmec_i2c_port_t rmec_board_i2c_default = {
    .bus = &board_c_i2c3, .config = {.scl_hz = I2C3_SCL_HZ},
};
