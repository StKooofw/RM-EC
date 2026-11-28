#ifndef STM32F407_I2C_H
#define STM32F407_I2C_H

#include "rmec_i2c_backend.h"
#include "stm32f407xx.h"

typedef struct {
    GPIO_TypeDef *port;
    uint32_t gpio_clock;
    unsigned int pin;
} stm32f407_i2c_pin_t;

typedef struct {
    I2C_TypeDef *instance;
    uint32_t enable_mask;
    uint32_t reset_mask;
    stm32f407_i2c_pin_t scl;
    stm32f407_i2c_pin_t sda;
    unsigned int alternate;
    uint32_t pclk_hz;
    uint32_t scl_hz;
} stm32f407_i2c_binding_t;

extern const rmec_i2c_backend_t stm32f407_i2c_backend;

#endif
