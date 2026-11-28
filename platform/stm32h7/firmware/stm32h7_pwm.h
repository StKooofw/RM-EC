#ifndef STM32H7_PWM_H
#define STM32H7_PWM_H

#include "rmec_pwm_backend.h"
#include "stm32h723xx.h"

typedef struct {
    TIM_TypeDef *timer;
    GPIO_TypeDef *port;
    uint16_t pin;
    uint8_t alternate;
    uint32_t minimum_hz;
    uint32_t maximum_hz;
} stm32h7_pwm_binding_t;

extern const rmec_pwm_backend_t stm32h7_tim12_ch2_backend;

#endif
