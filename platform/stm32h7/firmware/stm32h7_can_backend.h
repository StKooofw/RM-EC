#ifndef STM32H7_CAN_BACKEND_H
#define STM32H7_CAN_BACKEND_H

#include "rmec_can_backend.h"
#include "stm32h7xx_hal.h"

typedef struct {
    GPIO_TypeDef *gpio;
    uint32_t af;
    bool clocked;
} stm32h7_fdcan1_context_t;

extern const rmec_can_backend_t stm32h7_fdcan1_backend;

#endif
