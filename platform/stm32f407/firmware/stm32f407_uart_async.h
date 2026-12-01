#ifndef RMEC_STM32F407_UART_ASYNC_H
#define RMEC_STM32F407_UART_ASYNC_H

#include "rmec_uart_async_backend.h"
#include "stm32f4xx_hal.h"

typedef struct {
    USART_TypeDef *usart;
    GPIO_TypeDef *gpio;
    unsigned pin;
    unsigned af;
    IRQn_Type irqn;
    uint32_t gpio_enable;
    volatile uint32_t *clock_enable_reg;
    uint32_t clock_enable;
    volatile uint32_t *reset_reg;
    uint32_t reset;
    uint32_t (*pclk_hz)(void);
    uint32_t expected_pclk_hz;
    uint32_t baud_rate;
    rmec_uart_parity_t parity;
    bool idle;
} stm32f407_uart_async_hw_t;

extern const rmec_uart_async_backend_t stm32f407_uart_async_backend;
void stm32f407_uart_async_irq(rmec_uart_async_t *uart);

#endif
