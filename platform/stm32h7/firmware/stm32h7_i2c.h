#ifndef STM32H7_I2C_H
#define STM32H7_I2C_H

#include "rmec_i2c_backend.h"
#include "stm32h7xx_hal.h"

typedef struct {
    I2C_TypeDef *instance;
    GPIO_TypeDef *port;
    uint32_t pin_mask;
    uint32_t mode_mask;
    uint32_t clock_mask;
    uint32_t reset_mask;
    uint32_t alternate;
} stm32h7_i2c_binding_t;

extern const rmec_i2c_backend_t stm32h7_i2c_backend;

#endif
