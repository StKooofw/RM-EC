#include "../../../bsp/dmmc02/rmec_uart_async.h"
#include "rmec_uart_async_backend.h"
#include "rmec_uart_inputs.h"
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
void uart_dmmc02_set_irq_pending(IRQn_Type irq);
uint32_t uart_dmmc02_irq_pending(IRQn_Type irq);
void uart_dmmc02_set_irq_enable_hook(void (*hook)(IRQn_Type irq));

void uart_dmmc02_set_refill_hook(void (*hook)(void));
static size_t next_byte, burst_size, bad_byte;

static void refill(void) {
  if (next_byte < burst_size) {
    mock_usart1.RDR = (uint32_t)next_byte;
    mock_usart1.ISR = USART_ISR_REACK | USART_ISR_RXNE_RXFNE;
    if (next_byte == bad_byte) { mock_usart1.ISR |= USART_ISR_FE; }
    ++next_byte;
  }
}

static void check_dbus_enable(IRQn_Type irq) {
  CHECK(irq == UART5_IRQn);
  CHECK(dmmc02_uart_async_dbus()->status.state == RMEC_UART_ASYNC_RUNNING);
  CHECK(uart_dmmc02_irq_pending(irq) == 0U);
  CHECK(mock_uart5.RQR == USART_RQR_RXFRQ);
  CHECK(mock_uart5.ICR == (USART_ICR_IDLECF | USART_ICR_PECF | USART_ICR_FECF |
                           USART_ICR_NECF | USART_ICR_ORECF));
  CHECK(mock_uart5.CR3 == USART_CR3_EIE);
}

const rmec_time_source_t dmmc02_platform_time = {.now_ms = HAL_GetTick};

int main(void) {
  rmec_uart_async_t *dbus = dmmc02_uart_async_dbus();
  rmec_uart_async_t *referee = dmmc02_uart_async_referee();
  CHECK(rmec_board_uart_inputs.dbus == dbus && rmec_board_uart_inputs.referee == referee);
  CHECK(rmec_board_uart_inputs.time == &dmmc02_platform_time);
  CHECK(rmec_time_now_ms(rmec_board_uart_inputs.time) == HAL_GetTick());
  CHECK(dbus != referee);
  CHECK(dbus->binding->hardware != referee->binding->hardware);
  CHECK(dbus->binding->claim != referee->binding->claim);
  CHECK(dbus->rx_capacity == 63U);
  CHECK(referee->rx_capacity == 511U);

  const stm32h7_uart_async_hw_t *dbus_hw = dbus->binding->hardware;
  const stm32h7_uart_async_hw_t *referee_hw = referee->binding->hardware;
  CHECK(dbus_hw->uart == UART5 && dbus_hw->gpio == GPIOD &&
        dbus_hw->pin_index == 2U);
  CHECK(dbus_hw->alternate == 8U && dbus_hw->irq == UART5_IRQn);
  CHECK(dbus_hw->baud_rate == 100000U && dbus_hw->stop_bits == 2U);
  CHECK(dbus_hw->parity == RMEC_UART_PARITY_EVEN && dbus_hw->rx_idle);
  CHECK(dbus_hw->mux_mask == RCC_D2CCIP2R_USART28SEL);
  CHECK(referee_hw->uart == USART1 && referee_hw->gpio == GPIOA &&
        referee_hw->pin_index == 10U);
  CHECK(referee_hw->alternate == 7U && referee_hw->irq == USART1_IRQn);
  CHECK(referee_hw->mux_mask == RCC_D2CCIP2R_USART16910SEL);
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
  rmec_uart_async_profile_t dbus_profile = rmec_board_uart_inputs.dbus_profile;
  rmec_uart_async_profile_t referee_profile = rmec_board_uart_inputs.referee_profile;
  CHECK(dbus_profile.baud_rate == 100000U && dbus_profile.stop_bits == 2U && dbus_profile.rx_idle);
  CHECK(referee_profile.baud_rate == 115200U && referee_profile.stop_bits == 1U);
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
  uart_dmmc02_set_irq_pending(UART5_IRQn);
  uart_dmmc02_set_irq_enable_hook(check_dbus_enable);
  CHECK(rmec_uart_async_start(dbus) == RMEC_OK);
  uart_dmmc02_set_irq_enable_hook(NULL);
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
        event.byte == 0x5aU && event.timestamp_ms == 1234U);

  mock_uart5.ISR = USART_ISR_REACK | USART_ISR_IDLE;
  dmmc02_uart_async_dbus_irq();
  CHECK(rmec_uart_async_rx_drain(dbus, &event, 1U, &count) == RMEC_OK);
  CHECK(count == 1U && event.type == RMEC_UART_ASYNC_IDLE);

  mock_uart5.ISR = USART_ISR_REACK | USART_ISR_RXNE_RXFNE;
  dmmc02_uart_async_dbus_irq();
  mock_uart5.ISR = USART_ISR_REACK | USART_ISR_RXNE_RXFNE | USART_ISR_IDLE;
  dmmc02_uart_async_dbus_irq();
  CHECK(mock_uart5.RQR == USART_RQR_RXFRQ);
  CHECK(mock_uart5.ICR == USART_ICR_IDLECF);
  CHECK(rmec_uart_async_rx_drain(dbus, &event, 1U, &count) == RMEC_OK);
  CHECK(count == 1U && event.type == RMEC_UART_ASYNC_GAP);
  CHECK(event.gap_reasons == RMEC_UART_ASYNC_GAP_AMBIGUOUS);
  CHECK(event.known_dropped == 2U && !event.unknown_loss);

  mock_uart5.ISR |= USART_ISR_PE | USART_ISR_FE | USART_ISR_NE | USART_ISR_ORE;
  dmmc02_uart_async_dbus_irq();
  CHECK(mock_uart5.ICR == (USART_ICR_IDLECF | USART_ICR_PECF | USART_ICR_FECF |
                           USART_ICR_NECF | USART_ICR_ORECF));
  CHECK(rmec_uart_async_rx_drain(dbus, &event, 1U, &count) == RMEC_OK);
  CHECK(count == 1U && event.type == RMEC_UART_ASYNC_GAP);
  CHECK(event.gap_reasons == (RMEC_UART_ASYNC_GAP_AMBIGUOUS |
                              RMEC_UART_ASYNC_GAP_PARITY | RMEC_UART_ASYNC_GAP_FRAMING |
                              RMEC_UART_ASYNC_GAP_NOISE | RMEC_UART_ASYNC_GAP_OVERRUN));
  CHECK(event.known_dropped == 1U && event.unknown_loss);

  mock_usart1.RDR = 0xa5U;
  mock_usart1.ISR = USART_ISR_REACK | USART_ISR_RXNE_RXFNE | USART_ISR_IDLE;
  rmec_uart_async_t copy = *dmmc02_uart_async_referee();
  mock_usart1.ICR = 0U;
  mock_usart1.ISR |= USART_ISR_FE;
  stm32h7_uart_async_irq(&copy);
  CHECK(mock_usart1.ICR == 0U);
  mock_usart1.ISR &= ~USART_ISR_FE;
  dmmc02_uart_async_referee_irq();
  CHECK(rmec_uart_async_rx_drain(referee, &event, 1U, &count) == RMEC_OK);
  CHECK(count == 1U && event.type == RMEC_UART_ASYNC_DATA && event.byte == 0xa5U);
  CHECK(rmec_uart_async_rx_drain(dbus, &event, 1U, &count) == RMEC_OK && count == 0U);

  mock_usart1.ISR = USART_ISR_REACK | USART_ISR_FE | USART_ISR_RXNE_RXFNE;
  dmmc02_uart_async_referee_irq();
  CHECK(rmec_uart_async_rx_drain(referee, &event, 1U, &count) == RMEC_OK);
  CHECK(count == 1U && event.type == RMEC_UART_ASYNC_GAP);
  CHECK(event.gap_reasons == RMEC_UART_ASYNC_GAP_FRAMING);
  CHECK(event.known_dropped == 1U && !event.unknown_loss);

  mock_rcc.APB1LENR |= RCC_APB1LENR_USART2EN;
  mock_rcc.APB1LRSTR |= RCC_APB1LRSTR_USART2RST;
  CHECK(rmec_uart_async_stop(dbus) == RMEC_ERROR_HARDWARE);
  CHECK((mock_rcc.APB1LENR & RCC_APB1LENR_UART5EN) != 0U);
  CHECK((mock_uart5.CR1 & USART_CR1_UE) != 0U);
  CHECK(rmec_uart_async_deinit(dbus) == RMEC_ERROR_HARDWARE);
  CHECK((mock_rcc.APB1LENR & RCC_APB1LENR_UART5EN) != 0U);
  mock_uart5.ISR &= ~USART_ISR_REACK;
  CHECK(rmec_uart_async_deinit(dbus) == RMEC_OK);
  CHECK((mock_rcc.APB1LENR & RCC_APB1LENR_UART5EN) == 0U);
  CHECK(mock_rcc.APB1LENR == RCC_APB1LENR_USART2EN);
  CHECK(mock_rcc.APB1LRSTR == RCC_APB1LRSTR_USART2RST);
  CHECK((mock_rcc.AHB4ENR & RCC_AHB4ENR_GPIODEN) != 0U);
  CHECK(mock_rcc.D2CCIP2R == 0U && NVIC_GetEnableIRQ(UART5_IRQn) == 0U);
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

  mock_rcc.APB2ENR |= RCC_APB2ENR_USART1EN;
  CHECK(rmec_uart_async_init(referee, &referee_profile) == RMEC_ERROR_BUSY);
  CHECK(mock_rcc.APB2ENR == RCC_APB2ENR_USART1EN);
  mock_rcc.APB2ENR = 0U;
  referee_profile.baud_rate = 921600U;
  mock_usart1.ISR = USART_ISR_REACK;
  CHECK(rmec_uart_async_init(referee, &referee_profile) == RMEC_OK);
  CHECK(mock_usart1.BRR == 69U);
  mock_systick.CTRL = 0U;
  CHECK(rmec_uart_async_start(referee) == RMEC_ERROR_NOT_INITIALIZED);
  CHECK(mock_usart1.CR1 == USART_CR1_FIFOEN && NVIC_GetEnableIRQ(USART1_IRQn) == 0U);
  mock_systick.CTRL = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk;
  mock_usart1.ISR = 0U;
  CHECK(rmec_uart_async_start(referee) == RMEC_ERROR_HARDWARE);
  CHECK(mock_usart1.CR1 == USART_CR1_FIFOEN && NVIC_GetEnableIRQ(USART1_IRQn) == 0U);
  mock_usart1.ISR &= ~USART_ISR_REACK;
  CHECK(rmec_uart_async_deinit(referee) == RMEC_OK);

  /* Refill RDR after each read, including the last byte below the threshold. */
  mock_usart1.ISR = USART_ISR_REACK;
  CHECK(rmec_uart_async_init(referee, &referee_profile) == RMEC_OK);
  CHECK(rmec_uart_async_start(referee) == RMEC_OK);
  CHECK(mock_usart1.CR1 == (USART_CR1_FIFOEN | USART_CR1_UE | USART_CR1_RE | USART_CR1_IDLEIE));
  CHECK(mock_usart1.CR3 == (USART_CR3_RXFTCFG_1 | USART_CR3_RXFTIE | USART_CR3_EIE));
  rmec_uart_async_event_t burst[17];
  rmec_uart_async_status_t pending;
  const size_t sizes[] = {1U, 7U, 8U, 15U, 16U, 17U};
  uart_dmmc02_set_refill_hook(refill);
  bad_byte = SIZE_MAX;
  for (size_t i = 0U; i < sizeof sizes / sizeof sizes[0]; ++i) {
    next_byte = 0U;
    burst_size = sizes[i];
    refill();
    CHECK(rmec_uart_async_get_status(referee, &pending) == RMEC_OK);
    CHECK(pending.rx_fifo_pending && pending.rx_pending_bytes == 0U && next_byte == 1U);
    if (burst_size < 8U) { mock_usart1.ISR |= USART_ISR_IDLE; }
    mock_usart1.ICR = 0U;
    dmmc02_uart_async_referee_irq();
    if (burst_size < 8U) { CHECK(mock_usart1.ICR == USART_ICR_IDLECF); }
    if (burst_size > 16U) {
      CHECK(referee->rx_bytes == 16U && (mock_usart1.ISR & USART_ISR_RXNE_RXFNE));
      CHECK(rmec_uart_async_get_status(referee, &pending) == RMEC_OK);
      CHECK(pending.rx_fifo_pending && pending.rx_pending_bytes == 16U);
      CHECK(uart_dmmc02_irq_pending(USART1_IRQn) == 1U);
      NVIC_ClearPendingIRQ(USART1_IRQn);
      dmmc02_uart_async_referee_irq();
    }
    CHECK(rmec_uart_async_get_status(referee, &pending) == RMEC_OK);
    CHECK(!pending.rx_fifo_pending && pending.rx_pending_bytes == burst_size);
    CHECK(rmec_uart_async_rx_drain(referee, burst, 17U, &count) == RMEC_OK);
    CHECK(count == burst_size);
    for (size_t j = 0; j < count; ++j) {
      CHECK(burst[j].type == RMEC_UART_ASYNC_DATA && burst[j].byte == j &&
            burst[j].timestamp_ms == HAL_GetTick());
    }
  }
  mock_usart1.ISR = USART_ISR_REACK | USART_ISR_IDLE;
  mock_usart1.ICR = 0U;
  dmmc02_uart_async_referee_irq();
  CHECK(mock_usart1.ICR == USART_ICR_IDLECF);
  CHECK(rmec_uart_async_rx_drain(referee, burst, 17U, &count) == RMEC_OK && count == 0U);

  next_byte = 0U;
  bad_byte = 3U;
  burst_size = 8U;
  refill();
  mock_usart1.RQR = 0U;
  dmmc02_uart_async_referee_irq();
  CHECK(next_byte == 4U && mock_usart1.RQR == USART_RQR_RXFRQ);
  CHECK(mock_usart1.ICR == USART_ICR_FECF);
  CHECK(rmec_uart_async_rx_drain(referee, burst, 17U, &count) == RMEC_OK);
  CHECK(count == 1U && burst[0].type == RMEC_UART_ASYNC_GAP &&
        burst[0].gap_reasons == RMEC_UART_ASYNC_GAP_FRAMING && burst[0].known_dropped == 4U &&
        burst[0].unknown_loss);
  uart_dmmc02_set_refill_hook(NULL);
  mock_usart1.ISR = USART_ISR_REACK | USART_ISR_RXNE_RXFNE | USART_ISR_ORE | USART_ISR_IDLE;
  mock_usart1.RQR = 0U;
  dmmc02_uart_async_referee_irq();
  CHECK(mock_usart1.RQR == USART_RQR_RXFRQ);
  CHECK(rmec_uart_async_rx_drain(referee, &event, 1U, &count) == RMEC_OK);
  CHECK(count == 1U && event.type == RMEC_UART_ASYNC_GAP && event.unknown_loss &&
        event.known_dropped == 1U && event.gap_reasons == RMEC_UART_ASYNC_GAP_OVERRUN);
  mock_usart1.ISR = 0U;
  CHECK(rmec_uart_async_stop(referee) == RMEC_OK);
  CHECK(mock_usart1.CR1 == USART_CR1_FIFOEN && mock_usart1.CR3 == USART_CR3_RXFTCFG_1);
  mock_usart1.ISR = USART_ISR_REACK;
  CHECK(rmec_uart_async_start(referee) == RMEC_OK);
  mock_usart1.ISR |= USART_ISR_RXNE_RXFNE | USART_ISR_IDLE;
  mock_usart1.RDR = 0x95U;
  dmmc02_uart_async_referee_irq();
  CHECK(rmec_uart_async_rx_drain(referee, &event, 1U, &count) == RMEC_OK);
  CHECK(count == 1U && event.type == RMEC_UART_ASYNC_DATA && event.byte == 0x95U);
  mock_usart1.ISR = 0U;
  CHECK(rmec_uart_async_stop(referee) == RMEC_OK);
  CHECK(rmec_uart_async_deinit(referee) == RMEC_OK);

  const struct {
    uint32_t cr1, cr3, flags;
  } extra[] = {
      {USART_CR1_TXEIE_TXFNFIE, 0U, USART_ISR_TXE_TXFNF},
      {USART_CR1_TCIE, 0U, USART_ISR_TC},
      {USART_CR1_RXNEIE_RXFNEIE, 0U, USART_ISR_RXNE_RXFNE},
      {USART_CR1_PEIE, 0U, USART_ISR_RXNE_RXFNE},
      {USART_CR1_TE, 0U, USART_ISR_RXNE_RXFNE},
      {USART_CR1_CMIE, 0U, USART_ISR_RXNE_RXFNE},
      {USART_CR1_RTOIE, 0U, USART_ISR_RXNE_RXFNE},
      {USART_CR1_EOBIE, 0U, USART_ISR_RXNE_RXFNE},
      {USART_CR1_TXFEIE, 0U, USART_ISR_RXNE_RXFNE},
      {USART_CR1_RXFFIE, 0U, USART_ISR_RXNE_RXFNE},
      {0U, USART_CR3_DMAR, USART_ISR_RXNE_RXFNE},
      {0U, USART_CR3_DMAT, USART_ISR_RXNE_RXFNE},
  };
  for (size_t i = 0U; i < sizeof extra / sizeof extra[0]; ++i) {
    mock_usart1.ISR = USART_ISR_REACK;
    CHECK(rmec_uart_async_init(referee, &referee_profile) == RMEC_OK);
    CHECK(rmec_uart_async_start(referee) == RMEC_OK);
    mock_usart1.ISR |= USART_ISR_RXNE_RXFNE;
    dmmc02_uart_async_referee_irq();
    mock_usart1.CR1 |= extra[i].cr1;
    mock_usart1.CR3 |= extra[i].cr3;
    /* A DMA read may consume the byte without an RX interrupt. */
    if (!(extra[i].cr3 & USART_CR3_DMAR)) {
      mock_usart1.ISR = USART_ISR_REACK | extra[i].flags;
      dmmc02_uart_async_referee_irq();
      CHECK(!NVIC_GetEnableIRQ(USART1_IRQn));
    }
    CHECK(rmec_uart_async_rx_drain(referee, &event, 1U, &count) == RMEC_ERROR_HARDWARE);
    CHECK(!NVIC_GetEnableIRQ(USART1_IRQn));
    CHECK(count == 1U && event.type == RMEC_UART_ASYNC_GAP && event.unknown_loss &&
          event.gap_reasons == RMEC_UART_ASYNC_GAP_HARDWARE && event.known_dropped == 1U);
    mock_usart1.ISR = 0U;
    CHECK(rmec_uart_async_stop(referee) == RMEC_OK);
    CHECK(rmec_uart_async_deinit(referee) == RMEC_OK);

    mock_usart1.ISR = USART_ISR_REACK;
    CHECK(rmec_uart_async_init(referee, &referee_profile) == RMEC_OK);
    const uint32_t generation = referee->status.run_generation;
    mock_usart1.CR1 |= extra[i].cr1;
    mock_usart1.CR3 |= extra[i].cr3;
    CHECK(rmec_uart_async_start(referee) == RMEC_ERROR_HARDWARE);
    CHECK(!NVIC_GetEnableIRQ(USART1_IRQn) && referee->status.run_generation == generation);
    mock_usart1.ISR = 0U;
    CHECK(rmec_uart_async_deinit(referee) == RMEC_OK);
  }

  const uint32_t lost[] = {USART_CR1_RE, USART_CR1_IDLEIE};
  for (unsigned trial = 0; trial < 13U; ++trial) {
    mock_usart1.ISR = USART_ISR_REACK;
    CHECK(rmec_uart_async_init(referee, &referee_profile) == RMEC_OK);
    CHECK(rmec_uart_async_start(referee) == RMEC_OK);
    mock_usart1.ISR = USART_ISR_REACK | USART_ISR_RXNE_RXFNE;
    dmmc02_uart_async_referee_irq();
    if (trial == 12U) {
      mock_usart1.CR3 &= ~USART_CR3_RXFTCFG_1;
    } else if (trial == 11U) {
      mock_usart1.CR3 &= ~USART_CR3_RXFTIE;
    } else if (trial == 10U) {
      mock_usart1.CR1 &= ~USART_CR1_FIFOEN;
    } else if (trial == 7U) {
      mock_rcc.D2CFGR = 4U << 8; /* APB2 / 2 */
    } else if (trial >= 8U) {
      mock_usart1.BRR = 556U; /* Legal at 115200, invalid for this 921600 run. */
    } else if (trial >= 5U) {
      mock_usart1.ISR &= ~USART_ISR_REACK;
    } else if (trial == 4U) {
      NVIC_DisableIRQ(USART1_IRQn);
    } else {
      mock_usart1.CR1 &= ~lost[trial % 2U];
    }
    if (trial < 2U || trial == 5U || trial == 9U || trial == 10U) {
      mock_usart1.ISR |= USART_ISR_RXNE_RXFNE;
      dmmc02_uart_async_referee_irq();
      CHECK(NVIC_GetEnableIRQ(USART1_IRQn) == 0U);
    }
    CHECK(rmec_uart_async_rx_drain(referee, &event, 1U, &count) == RMEC_ERROR_HARDWARE);
    mock_rcc.D2CFGR = 0U;
    CHECK(NVIC_GetEnableIRQ(USART1_IRQn) == 0U);
    CHECK(count == 1U && event.type == RMEC_UART_ASYNC_GAP && event.unknown_loss &&
          event.gap_reasons == RMEC_UART_ASYNC_GAP_HARDWARE && event.known_dropped == 1U);
    mock_usart1.ISR = 0U;
    CHECK(rmec_uart_async_stop(referee) == RMEC_OK);
    CHECK(rmec_uart_async_deinit(referee) == RMEC_OK);
  }

  for (unsigned trial = 0; trial < 4U; ++trial) {
    mock_uart5.ISR = USART_ISR_REACK;
    CHECK(rmec_uart_async_init(dbus, &dbus_profile) == RMEC_OK);
    const uint32_t generation = dbus->status.run_generation;
    if (trial == 0U) {
      mock_uart5.CR2 = 0U;
    } else if (trial == 1U) {
      mock_uart5.CR1 |= USART_CR1_PS;
    } else if (trial == 2U) {
      mock_uart5.CR1 |= USART_CR1_M1;
    } else {
      mock_gpiod.MODER &= ~(3U << 4U);
    }
    CHECK(rmec_uart_async_start(dbus) == RMEC_ERROR_HARDWARE);
    CHECK(!NVIC_GetEnableIRQ(UART5_IRQn) && !(mock_uart5.CR1 & (USART_CR1_UE | USART_CR1_RE)));
    CHECK(dbus->status.state == RMEC_UART_ASYNC_FAULTED &&
          dbus->status.run_generation == generation);
    mock_uart5.ISR = 0U;
    CHECK(rmec_uart_async_deinit(dbus) == RMEC_OK);
  }

  for (unsigned trial = 0; trial < 13U; ++trial) {
    mock_uart5.ISR = USART_ISR_REACK;
    CHECK(rmec_uart_async_init(dbus, &dbus_profile) == RMEC_OK);
    CHECK(rmec_uart_async_start(dbus) == RMEC_OK);
    mock_uart5.ISR |= USART_ISR_RXNE_RXFNE;
    dmmc02_uart_async_dbus_irq();
    if (trial == 0U) {
      mock_uart5.CR1 &= ~USART_CR1_IDLEIE;
    } else if (trial == 1U) {
      mock_uart5.CR1 &= ~USART_CR1_PEIE;
      dmmc02_uart_async_dbus_irq();
      CHECK(!NVIC_GetEnableIRQ(UART5_IRQn));
    } else if (trial == 2U) {
      mock_uart5.CR3 &= ~USART_CR3_EIE;
    } else if (trial == 3U) {
      mock_uart5.ISR &= ~USART_ISR_REACK;
    } else if (trial == 4U) {
      mock_uart5.CR1 &= ~USART_CR1_PCE;
    } else if (trial == 5U) {
      mock_uart5.CR1 &= ~USART_CR1_M0;
      dmmc02_uart_async_dbus_irq();
      CHECK(!NVIC_GetEnableIRQ(UART5_IRQn));
    } else if (trial == 6U) {
      mock_uart5.CR2 = 0U;
    } else if (trial == 7U) {
      mock_uart5.CR1 |= USART_CR1_OVER8;
    } else if (trial == 8U) {
      mock_uart5.CR2 |= USART_CR2_MSBFIRST;
    } else if (trial == 9U) {
      mock_uart5.CR1 |= USART_CR1_FIFOEN;
    } else if (trial == 10U) {
      mock_uart5.CR3 |= USART_CR3_OVRDIS;
      dmmc02_uart_async_dbus_irq();
      CHECK(!NVIC_GetEnableIRQ(UART5_IRQn));
    } else {
      if (trial == 11U) { mock_uart5.PRESC = 1U; }
      else { mock_rcc.AHB4ENR &= ~RCC_AHB4ENR_GPIODEN; }
      dmmc02_uart_async_dbus_irq();
      CHECK(!NVIC_GetEnableIRQ(UART5_IRQn));
    }
    CHECK(rmec_uart_async_rx_drain(dbus, &event, 1U, &count) == RMEC_ERROR_HARDWARE);
    CHECK(!NVIC_GetEnableIRQ(UART5_IRQn));
    CHECK(count == 1U && event.type == RMEC_UART_ASYNC_GAP && event.unknown_loss &&
          event.gap_reasons == RMEC_UART_ASYNC_GAP_HARDWARE && event.known_dropped == 1U);
    mock_uart5.ISR = 0U;
    CHECK(rmec_uart_async_stop(dbus) == RMEC_OK);
    CHECK(rmec_uart_async_deinit(dbus) == RMEC_OK);
    CHECK(mock_rcc.AHB4ENR & RCC_AHB4ENR_GPIODEN);
  }

  /* Changing one kernel clock must not poison the other UART group. */
  for (unsigned trial = 0; trial < 4U; ++trial) {
    const bool use_dbus = (trial & 1U) != 0U;
    rmec_uart_async_t *port = use_dbus ? dbus : referee;
    const stm32h7_uart_async_hw_t *hw = port->binding->hardware;
    void (*irq)(void) =
        use_dbus ? dmmc02_uart_async_dbus_irq : dmmc02_uart_async_referee_irq;
    /* Select source 1 in just one of the two three-bit fields. */
    const uint32_t own = use_dbus ? (1U << 0) : (1U << 3);
    const uint32_t other = use_dbus ? (1U << 3) : (1U << 0);
    hw->uart->ISR = USART_ISR_REACK;
    CHECK(rmec_uart_async_init(port, use_dbus ? &dbus_profile : &referee_profile) == RMEC_OK);
    CHECK(rmec_uart_async_start(port) == RMEC_OK);
    mock_rcc.D2CCIP2R = other;
    mock_rcc.D2CFGR = use_dbus ? (4U << 8) : (4U << 4);
    hw->uart->ISR |= USART_ISR_RXNE_RXFNE;
    irq();
    CHECK(rmec_uart_async_rx_drain(port, &event, 1U, &count) == RMEC_OK);
    CHECK(count == 1U && event.type == RMEC_UART_ASYNC_DATA);
    hw->uart->ISR |= USART_ISR_RXNE_RXFNE;
    irq();
    mock_rcc.D2CCIP2R = own;
    if (trial < 2U) {
      irq();
      CHECK(!NVIC_GetEnableIRQ(hw->irq));
    }
    CHECK(rmec_uart_async_rx_drain(port, &event, 1U, &count) == RMEC_ERROR_HARDWARE);
    CHECK(count == 1U && event.type == RMEC_UART_ASYNC_GAP && event.unknown_loss &&
          event.gap_reasons == RMEC_UART_ASYNC_GAP_HARDWARE && event.known_dropped == 1U);
    CHECK(port->status.state == RMEC_UART_ASYNC_FAULTED && !NVIC_GetEnableIRQ(hw->irq));
    hw->uart->ISR = 0U;
    CHECK(rmec_uart_async_stop(port) == RMEC_OK);
    CHECK(rmec_uart_async_deinit(port) == RMEC_OK);
    CHECK(mock_rcc.D2CFGR == (use_dbus ? (4U << 8) : (4U << 4)));
    mock_rcc.D2CFGR = 0U;
    CHECK(mock_rcc.D2CCIP2R == own);
    mock_rcc.D2CCIP2R = 0U;
  }

  dbus_profile.directions |= RMEC_UART_ASYNC_TX;
  CHECK(rmec_uart_async_init(dbus, &dbus_profile) == RMEC_ERROR_NOT_SUPPORTED);

  mock_rcc.D2CCIP2R = 1U;
  dbus_profile.directions = RMEC_UART_ASYNC_RX;
  CHECK(rmec_uart_async_init(dbus, &dbus_profile) == RMEC_ERROR_NOT_SUPPORTED);
  CHECK(mock_rcc.D2CCIP2R == 1U && mock_rcc.APB1LENR == RCC_APB1LENR_USART2EN);
  CHECK((mock_rcc.APB1LENR & RCC_APB1LENR_UART5EN) == 0U);
  puts("DM-MC02 UART async adapter checks passed");
  return EXIT_SUCCESS;
}
