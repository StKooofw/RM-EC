#include "board_c_i2c.h"

#include "stm32f407_i2c.h"

/* Supplied by the Board C platform. */
extern const rmec_time_source_t board_c_platform_time;

static const stm32f407_i2c_binding_t i2c3_binding = {
    .instance = I2C3,
    .enable_mask = RCC_APB1ENR_I2C3EN,
    .reset_mask = RCC_APB1RSTR_I2C3RST,
    .scl = { GPIOA, RCC_AHB1ENR_GPIOAEN, 8U },
    .sda = { GPIOC, RCC_AHB1ENR_GPIOCEN, 9U },
    .alternate = 4U,
    .pclk_hz = 42000000U,
    .scl_hz = 400000U,
};

rmec_i2c_t board_c_i2c3 = {
    .backend = &stm32f407_i2c_backend,
    .binding = &i2c3_binding,
    .time = &board_c_platform_time,
};
