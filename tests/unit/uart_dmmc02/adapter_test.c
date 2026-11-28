#include "../../../bsp/dmmc02/rmec_uart_async.h"
#include "rmec_uart_async.h"
#include "rmec_uart_async_backend.h"
#include "stm32h7_uart_async.h"
#include "stm32h7xx_hal.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expression)                                                      \
  do {                                                                         \
    if (!(expression)) {                                                       \
      fprintf(stderr, "line %d: %s\n", __LINE__, #expression);                 \
      exit(EXIT_FAILURE);                                                      \
    }                                                                          \
  } while (0)

GPIO_TypeDef *uart_dmmc02_last_gpio_port(void);
const GPIO_InitTypeDef *uart_dmmc02_last_gpio_config(void);
uint32_t uart_dmmc02_irq_priority(IRQn_Type irq);

static rmec_uart_async_profile_t profile(uint32_t baud, uint8_t stops,
                                         rmec_uart_parity_t parity, bool idle) {
  return (rmec_uart_async_profile_t){
      .baud_rate = baud,
      .directions = RMEC_UART_ASYNC_RX,
      .data_bits = 8U,
      .stop_bits = stops,
      .parity = parity,
      .rx_idle = idle,
  };
}

int main(void) {
  rmec_uart_async_t *dbus = dmmc02_uart_async_dbus();
  rmec_uart_async_t *referee = dmmc02_uart_async_referee();
  CHECK(dbus != referee);
  CHECK(dbus->binding->hardware != referee->binding->hardware);
  CHECK(dbus->binding->claim != referee->binding->claim);
  CHECK(dbus->rx_capacity == 63U);
  CHECK(referee->rx_capacity == 511U);

  const stm32h7_uart_async_hw_t *dbus_hw = dbus->binding->hardware;
  const stm32h7_uart_async_hw_t *referee_hw = referee->binding->hardware;
  CHECK(dbus_hw->uart == UART5 && dbus_hw->gpio == GPIOD &&
        dbus_hw->pin == GPIO_PIN_2);
  CHECK(dbus_hw->alternate == 8U && dbus_hw->irq == UART5_IRQn);
  CHECK(dbus_hw->baud_rate == 100000U && dbus_hw->stop_bits == 2U);
  CHECK(dbus_hw->parity == RMEC_UART_PARITY_EVEN && dbus_hw->rx_idle);
  CHECK(dbus_hw->mux_mask == RCC_D2CCIP2R_USART28SEL);
  CHECK(referee_hw->uart == USART1 && referee_hw->gpio == GPIOA &&
        referee_hw->pin == GPIO_PIN_10);
  CHECK(referee_hw->alternate == 7U && referee_hw->irq == USART1_IRQn);
  CHECK(referee_hw->baud_rate == 115200U &&
        referee_hw->alternate_baud_rate == 921600U);
  CHECK(referee_hw->stop_bits == 1U &&
        referee_hw->parity == RMEC_UART_PARITY_NONE);

  mock_systick.CTRL = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk;
  mock_gpiod.MODER = 3U;
  mock_gpiod.PUPDR = 2U;
  mock_gpiod.AFR[0] = 5U;
  mock_gpioa.MODER = 3U << 18U;
  mock_gpioa.PUPDR = 2U << 18U;
  mock_gpioa.AFR[1] = 5U;
  mock_uart5.ISR = USART_ISR_REACK;
  mock_usart1.ISR = USART_ISR_REACK;
  rmec_uart_async_profile_t dbus_profile =
      profile(100000U, 2U, RMEC_UART_PARITY_EVEN, true);
  rmec_uart_async_profile_t referee_profile =
      profile(115200U, 1U, RMEC_UART_PARITY_NONE, false);
  CHECK(rmec_uart_async_init(dbus, &dbus_profile) == RMEC_OK);
  CHECK((mock_rcc.APB1LENR & RCC_APB1LENR_UART5EN) != 0U);
  CHECK(mock_uart5.PRESC == 0U && mock_uart5.BRR == 640U);
  CHECK(mock_uart5.CR1 == (USART_CR1_M0 | USART_CR1_PCE));
  CHECK(mock_uart5.CR2 == USART_CR2_STOP_1 && mock_uart5.CR3 == 0U);
  CHECK(uart_dmmc02_last_gpio_port() == GPIOD);
  CHECK(uart_dmmc02_last_gpio_config()->Pin == GPIO_PIN_2);
  CHECK(uart_dmmc02_last_gpio_config()->Alternate == 8U);
  CHECK(uart_dmmc02_last_gpio_config()->Pull == GPIO_NOPULL);
  CHECK(uart_dmmc02_irq_priority(UART5_IRQn) == 5U);
  CHECK(rmec_uart_async_init(dbus, &dbus_profile) == RMEC_ERROR_BUSY);
  CHECK(rmec_uart_async_init(referee, &referee_profile) == RMEC_OK);
  CHECK(mock_usart1.BRR == 556U && mock_usart1.PRESC == 0U);
  CHECK(mock_usart1.CR1 == 0U && mock_usart1.CR2 == 0U &&
        mock_usart1.CR3 == 0U);
  CHECK(uart_dmmc02_last_gpio_port() == GPIOA);
  CHECK(uart_dmmc02_last_gpio_config()->Pin == GPIO_PIN_10);
  CHECK(uart_dmmc02_last_gpio_config()->Alternate == 7U);
  CHECK(uart_dmmc02_last_gpio_config()->Pull == GPIO_NOPULL);
  CHECK(rmec_uart_async_start(dbus) == RMEC_OK);
  CHECK(rmec_uart_async_start(referee) == RMEC_OK);
  CHECK((mock_uart5.CR1 &
         (USART_CR1_UE | USART_CR1_RE | USART_CR1_RXNEIE_RXFNEIE |
          USART_CR1_IDLEIE | USART_CR1_PEIE)) ==
        (USART_CR1_UE | USART_CR1_RE | USART_CR1_RXNEIE_RXFNEIE |
         USART_CR1_IDLEIE | USART_CR1_PEIE));
  CHECK(NVIC_GetEnableIRQ(UART5_IRQn) != 0U);
  CHECK(NVIC_GetEnableIRQ(USART1_IRQn) != 0U);
  mock_uart5.RDR = 0x5aU;
  mock_uart5.ISR |= USART_ISR_RXNE_RXFNE;

  dmmc02_uart_async_dbus_irq();
  rmec_uart_async_event_t event;
  size_t count;
  CHECK(rmec_uart_async_rx_drain(dbus, &event, 1U, &count) == RMEC_OK);
  CHECK(count == 1U && event.type == RMEC_UART_ASYNC_DATA &&
        event.byte == 0x5aU);

  mock_uart5.ISR = USART_ISR_REACK | USART_ISR_RXNE_RXFNE | USART_ISR_IDLE;
  dmmc02_uart_async_dbus_irq();
  CHECK(mock_uart5.RQR == USART_RQR_RXFRQ);
  CHECK(mock_uart5.ICR == USART_ICR_IDLECF);
  CHECK(rmec_uart_async_rx_drain(dbus, &event, 1U, &count) == RMEC_OK);
  CHECK(count == 1U && event.type == RMEC_UART_ASYNC_GAP);
  CHECK((event.gap_reasons & RMEC_UART_ASYNC_GAP_AMBIGUOUS) != 0U);
  CHECK(event.known_dropped == 1U && !event.unknown_loss);
  dmmc02_uart_async_referee_irq();

  CHECK(rmec_uart_async_stop(dbus) == RMEC_ERROR_HARDWARE);
  CHECK((mock_rcc.APB1LENR & RCC_APB1LENR_UART5EN) != 0U);
  CHECK((mock_uart5.CR1 & USART_CR1_UE) != 0U);
  CHECK(rmec_uart_async_deinit(dbus) == RMEC_ERROR_HARDWARE);
  CHECK((mock_rcc.APB1LENR & RCC_APB1LENR_UART5EN) != 0U);
  mock_uart5.ISR &= ~USART_ISR_REACK;
  CHECK(rmec_uart_async_deinit(dbus) == RMEC_OK);
  CHECK((mock_rcc.APB1LENR & RCC_APB1LENR_UART5EN) == 0U);
  CHECK((mock_gpiod.MODER & (3U << 4U)) == 0U && (mock_gpiod.MODER & 3U) == 3U);
  CHECK((mock_gpiod.PUPDR & (3U << 4U)) == 0U && (mock_gpiod.PUPDR & 3U) == 2U);
  CHECK((mock_gpiod.AFR[0] & (15U << 8U)) == 0U &&
        (mock_gpiod.AFR[0] & 15U) == 5U);

  mock_usart1.ISR &= ~USART_ISR_REACK;
  CHECK(rmec_uart_async_stop(referee) == RMEC_OK);
  CHECK(rmec_uart_async_deinit(referee) == RMEC_OK);
  CHECK((mock_rcc.APB2ENR & RCC_APB2ENR_USART1EN) == 0U);
  CHECK((mock_gpioa.MODER & (3U << 20U)) == 0U &&
        (mock_gpioa.MODER & (3U << 18U)) == (3U << 18U));
  CHECK((mock_gpioa.PUPDR & (3U << 20U)) == 0U &&
        (mock_gpioa.PUPDR & (3U << 18U)) == (2U << 18U));

  referee_profile.baud_rate = 921600U;
  mock_usart1.ISR = USART_ISR_REACK;
  CHECK(rmec_uart_async_init(referee, &referee_profile) == RMEC_OK);
  CHECK(mock_usart1.BRR == 69U);
  mock_usart1.ISR &= ~USART_ISR_REACK;
  CHECK(rmec_uart_async_deinit(referee) == RMEC_OK);

  dbus_profile.directions |= RMEC_UART_ASYNC_TX;
  CHECK(rmec_uart_async_init(dbus, &dbus_profile) == RMEC_ERROR_NOT_SUPPORTED);

  mock_rcc.D2CCIP2R = 1U;
  CHECK(rmec_uart_async_init(dbus, &(rmec_uart_async_profile_t){
                                       .baud_rate = 100000U,
                                       .directions = RMEC_UART_ASYNC_RX,
                                       .data_bits = 8U,
                                       .stop_bits = 2U,
                                       .parity = RMEC_UART_PARITY_EVEN,
                                       .rx_idle = true,
                                   }) == RMEC_ERROR_NOT_SUPPORTED);
  CHECK((mock_rcc.APB1LENR & RCC_APB1LENR_UART5EN) == 0U);
  puts("DM-MC02 UART async adapter checks passed");
  return EXIT_SUCCESS;
}
