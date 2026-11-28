#ifndef STM32H7_UART_H
#define STM32H7_UART_H

#include "rmec_uart_backend.h"

/* Private H723 binding. V1 owns the USART and a dedicated TIM5 time source. */
typedef struct {
    const void *instance;
    const void *port;
    uint32_t tx_pin;
    uint32_t rx_pin;
    uint32_t alternate;
} stm32h7_uart_binding_t;

extern const rmec_uart_backend_t stm32h7_uart_backend;

#endif
