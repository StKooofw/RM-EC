#ifndef STM32F407_BOARD_IO_H
#define STM32F407_BOARD_IO_H
#include "stm32f4xx.h"
#include "rmec_gpio_backend.h"
#include "rmec_pwm_backend.h"
#include "rmec_uart_backend.h"

typedef struct {
    GPIO_TypeDef *gpio;
    uint16_t mask;
} stm32f407_io_pin_t;
typedef struct {
    stm32f407_io_pin_t pin;
    uint8_t channel_index; /* TIM5 CH1..CH3, zero-based. */
} stm32f407_tim5_pwm_binding_t;
extern const rmec_gpio_backend_t stm32f407_key_backend;
extern const rmec_pwm_backend_t stm32f407_tim5_pwm_backend;
extern const rmec_uart_backend_t stm32f407_usart6_tx_backend;
#endif
