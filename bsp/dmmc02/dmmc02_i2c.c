#include "dmmc02_i2c.h"

#include "dmmc02_platform.h"
#include "stm32h7_i2c.h"

static const stm32h7_i2c_binding_t i2c1_binding = {
    .instance = I2C1,
    .port = GPIOB,
    .pin_mask = GPIO_PIN_8 | GPIO_PIN_9,
    .mode_mask = (3U << 16) | (3U << 18),
    .clock_mask = RCC_APB1LENR_I2C1EN,
    .reset_mask = RCC_APB1LRSTR_I2C1RST,
    .alternate = GPIO_AF4_I2C1,
};

rmec_i2c_t dmmc02_i2c1 = {
    .backend = &stm32h7_i2c_backend,
    .binding = &i2c1_binding,
    .time = &dmmc02_platform_time,
};

const rmec_i2c_port_t rmec_board_i2c_default = {
    .bus = &dmmc02_i2c1, .config = {.scl_hz = 100000U},
};

static const stm32h7_i2c_binding_t i2c2_binding = {
    .instance = I2C2,
    .port = GPIOB,
    .pin_mask = GPIO_PIN_10 | GPIO_PIN_11,
    .mode_mask = (3U << 20) | (3U << 22),
    .clock_mask = RCC_APB1LENR_I2C2EN,
    .reset_mask = RCC_APB1LRSTR_I2C2RST,
    .alternate = GPIO_AF4_I2C2,
};

rmec_i2c_t dmmc02_i2c2 = {
    .backend = &stm32h7_i2c_backend,
    .binding = &i2c2_binding,
    .time = &dmmc02_platform_time,
};
