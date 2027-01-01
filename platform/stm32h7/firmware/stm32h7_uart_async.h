#ifndef RMEC_STM32H7_UART_ASYNC_H
#define RMEC_STM32H7_UART_ASYNC_H

#include "rmec_uart_async_backend.h"
#include "stm32h723xx.h"

typedef struct {
  uint32_t brr;
  uint32_t apb_divider;
  bool fifo;
} stm32h7_uart_rx_timing_t;

typedef struct {
  USART_TypeDef *uart;
  GPIO_TypeDef *gpio;
  uint32_t pin_index;
  uint32_t alternate;
  uint32_t gpio_clock_mask;
  uint32_t gpio_pull;
  IRQn_Type irq;
  volatile uint32_t *clock_enable;
  volatile uint32_t *reset;
  uint32_t clock_mask;
  uint32_t reset_mask;
  uint32_t mux_mask;
  uint32_t apb_mask;
  stm32h7_uart_rx_timing_t *timing;
  uint32_t (*clock_hz)(void);
  uint32_t baud_rate;
  uint32_t alternate_baud_rate;
  uint8_t stop_bits;
  rmec_uart_parity_t parity;
  bool rx_idle;
} stm32h7_uart_async_hw_t;

extern const rmec_uart_async_backend_t stm32h7_uart_async_backend;
void stm32h7_uart_async_irq(rmec_uart_async_t *instance);

#endif
