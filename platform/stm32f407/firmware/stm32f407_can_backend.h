#ifndef STM32F407_CAN_BACKEND_H
#define STM32F407_CAN_BACKEND_H

#include "rmec_can_backend.h"
#include "stm32f4xx_hal.h"

typedef struct {
    GPIO_TypeDef *gpio;
    uint32_t af;
    uint32_t tx_mailbox;
    bool abort_requested;
    bool clocked;
} stm32f407_can1_context_t;

extern const rmec_can_backend_t stm32f407_can1_backend;

#endif
