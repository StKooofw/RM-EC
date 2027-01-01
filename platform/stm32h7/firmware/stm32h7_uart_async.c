#include "stm32h7_uart_async.h"
#include "stm32h7xx_hal.h"

#ifdef RMEC_DMMC02_RTOS
#include "FreeRTOS.h"
#include "task.h"
#endif

enum {
  UART_IRQ_PRIORITY = 5U,
  RX_ACK_POLLS = 8192U,
  RX_FIFO_DEPTH = 16U,
  RX_FLAGS = USART_ISR_PE | USART_ISR_FE | USART_ISR_NE | USART_ISR_ORE,
  RX_CLEAR = USART_ICR_PECF | USART_ICR_FECF | USART_ICR_NECF |
             USART_ICR_ORECF | USART_ICR_IDLECF,
};

static rmec_status_t context_status(bool needs_active_scheduler) {
  if (__get_IPSR() != 0U || __get_PRIMASK() != 0U || __get_BASEPRI() != 0U ||
      __get_FAULTMASK() != 0U) {
    return RMEC_ERROR_NOT_SUPPORTED;
  }
#ifdef RMEC_DMMC02_RTOS
  const BaseType_t scheduler = xTaskGetSchedulerState();
  if (scheduler == taskSCHEDULER_SUSPENDED) {
    return RMEC_ERROR_BUSY;
  }
  if (needs_active_scheduler && scheduler != taskSCHEDULER_RUNNING) {
    return RMEC_ERROR_NOT_INITIALIZED;
  }
#else
  (void)needs_active_scheduler;
#endif
  return RMEC_OK;
}

static uintptr_t enter_critical(void) {
  const uint32_t previous = __get_PRIMASK();
  __disable_irq();
  return previous;
}

static void exit_critical(uintptr_t previous) {
  __set_PRIMASK((uint32_t)previous);
}

static uint32_t now_ms(const void *hardware) {
  (void)hardware;
  return HAL_GetTick();
}

static bool tick_ready(void) {
  if (HAL_GetTickPrio() >= (1U << __NVIC_PRIO_BITS)) {
    return false;
  }
#ifdef RMEC_DMMC02_RTOS
  return (RCC->APB1HENR & RCC_APB1HENR_TIM23EN) != 0U &&
         (TIM23->CR1 & TIM_CR1_CEN) != 0U &&
         (TIM23->DIER & TIM_DIER_UIE) != 0U &&
         NVIC_GetEnableIRQ(TIM23_IRQn) != 0U;
#else
  const uint32_t enabled = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk;
  return (SysTick->CTRL & enabled) == enabled;
#endif
}

static void reset_port(const stm32h7_uart_async_hw_t *hw) {
  *hw->reset |= hw->reset_mask;
  (void)*hw->reset;
  *hw->reset &= ~hw->reset_mask;
  (void)*hw->reset;
}

static uint32_t line_format(const stm32h7_uart_async_hw_t *hw) {
  if (hw->timing->fifo) {
    return USART_CR1_FIFOEN;
  }
  /* M0 counts the parity bit in the nine-bit wire word. */
  return hw->parity == RMEC_UART_PARITY_EVEN ? USART_CR1_M0 | USART_CR1_PCE : 0U;
}

/* RXFT at eight bytes amortizes the IRQ checks. IDLE services shorter tails. */
static uint32_t fifo_threshold(const stm32h7_uart_async_hw_t *hw) {
  return hw->timing->fifo ? USART_CR3_RXFTCFG_1 : 0U;
}

static uint32_t rx_control(const stm32h7_uart_async_hw_t *hw) {
  return USART_CR3_EIE | fifo_threshold(hw) | (hw->timing->fifo ? USART_CR3_RXFTIE : 0U);
}

static uint32_t stop_format(const stm32h7_uart_async_hw_t *hw) {
  return hw->stop_bits == 2U ? USART_CR2_STOP_1 : 0U;
}

static rmec_status_t configure(const void *hardware,
                               const rmec_uart_async_profile_t *profile) {
  const stm32h7_uart_async_hw_t *hw = hardware;
  if (profile->data_bits != 8U || profile->stop_bits != hw->stop_bits ||
      profile->parity != hw->parity || profile->rx_idle != hw->rx_idle ||
      (profile->baud_rate != hw->baud_rate &&
       profile->baud_rate != hw->alternate_baud_rate)) {
    return RMEC_ERROR_NOT_SUPPORTED;
  }

  /* Both shared muxes must already select their APB clock. PRESC=0 and OVER8=0.
   */
  if ((RCC->D2CCIP2R & hw->mux_mask) != 0U) {
    return RMEC_ERROR_NOT_SUPPORTED;
  }
  const uint32_t apb_divider = RCC->D2CFGR & hw->apb_mask;
  const uint32_t input_hz = hw->clock_hz();
  if (input_hz > UINT32_MAX / 2U) {
    return RMEC_ERROR_NOT_SUPPORTED;
  }
  const uint32_t brr =
      (input_hz + profile->baud_rate / 2U) / profile->baud_rate;
  if (brr < 16U || brr > UINT16_MAX) {
    return RMEC_ERROR_NOT_SUPPORTED;
  }
  const uint32_t ideal_hz = brr * profile->baud_rate;
  const uint32_t error_hz =
      ideal_hz > input_hz ? ideal_hz - input_hz : input_hz - ideal_hz;
  if (error_hz > ideal_hz / 50U) {
    return RMEC_ERROR_NOT_SUPPORTED;
  }

  const uintptr_t mask = enter_critical();
  /* The enabled gate also detects an already active legacy owner. Image
   * composition must prevent a legacy owner from starting after this claim. */
  if ((*hw->clock_enable & hw->clock_mask) != 0U ||
      (*hw->reset & hw->reset_mask) != 0U || NVIC_GetEnableIRQ(hw->irq) != 0U) {
    exit_critical(mask);
    return RMEC_ERROR_BUSY;
  }
  *hw->clock_enable |= hw->clock_mask;
  (void)*hw->clock_enable;
  reset_port(hw);
  RCC->AHB4ENR |= hw->gpio_clock_mask;
  (void)RCC->AHB4ENR;
  GPIO_InitTypeDef pin = {
      .Pin = 1U << hw->pin_index,
      .Mode = GPIO_MODE_AF_PP,
      .Pull = hw->gpio_pull,
      .Speed = GPIO_SPEED_FREQ_LOW,
      .Alternate = hw->alternate,
  };
  HAL_GPIO_Init(hw->gpio, &pin);
  exit_critical(mask);

  USART_TypeDef *uart = hw->uart;
  uart->PRESC = 0U;
  uart->BRR = brr;
  *hw->timing = (stm32h7_uart_rx_timing_t){
      .brr = brr,
      .apb_divider = apb_divider,
      .fifo = profile->baud_rate == 921600U && !hw->rx_idle && hw->parity == RMEC_UART_PARITY_NONE,
  };
  uart->CR2 = stop_format(hw);
  uart->CR1 = line_format(hw);
  uart->CR3 = fifo_threshold(hw);
  NVIC_SetPriority(hw->irq, UART_IRQ_PRIORITY);
  NVIC_ClearPendingIRQ(hw->irq);
  return RMEC_OK;
}

static bool wait_rx_ack(const USART_TypeDef *uart, bool enabled) {
  for (uint32_t poll = 0U; poll < RX_ACK_POLLS; ++poll) {
    if (((uart->ISR & USART_ISR_REACK) != 0U) == enabled) {
      return true;
    }
  }
  return false;
}

static void clear_stale(const stm32h7_uart_async_hw_t *hw) {
  hw->uart->RQR = USART_RQR_RXFRQ;
  hw->uart->ICR = RX_CLEAR;
  NVIC_ClearPendingIRQ(hw->irq);
}

static rmec_status_t stop(const void *hardware) {
  const stm32h7_uart_async_hw_t *hw = hardware;
  NVIC_DisableIRQ(hw->irq);
  if ((*hw->clock_enable & hw->clock_mask) == 0U) {
    NVIC_ClearPendingIRQ(hw->irq);
    return RMEC_ERROR_HARDWARE;
  }
  USART_TypeDef *uart = hw->uart;
  uart->CR1 &= USART_CR1_UE | USART_CR1_M0 | USART_CR1_PCE | USART_CR1_FIFOEN;
  uart->CR3 = fifo_threshold(hw);
  const bool stopped = wait_rx_ack(uart, false);
  if (!stopped) {
    return RMEC_ERROR_HARDWARE;
  }
  clear_stale(hw);
  uart->CR1 &= ~USART_CR1_UE;
  return RMEC_OK;
}

static uint32_t rx_interrupts(const stm32h7_uart_async_hw_t *hw) {
  if (hw->timing->fifo) {
    return USART_CR1_IDLEIE;
  }
  return USART_CR1_RXNEIE_RXFNEIE |
         (hw->rx_idle ? USART_CR1_IDLEIE : 0U) |
         (hw->parity == RMEC_UART_PARITY_EVEN ? USART_CR1_PEIE : 0U);
}

static bool rx_format_ready(const stm32h7_uart_async_hw_t *hw, uint32_t required) {
  const uint32_t format = USART_CR1_M0 | USART_CR1_M1 | USART_CR1_PCE |
                          USART_CR1_PS | USART_CR1_OVER8 | USART_CR1_FIFOEN;
  const uint32_t controls = USART_CR1_UE | USART_CR1_RE | USART_CR1_TE |
                            USART_CR1_RXNEIE_RXFNEIE | USART_CR1_IDLEIE | USART_CR1_PEIE |
                            USART_CR1_TXEIE_TXFNFIE | USART_CR1_TCIE | USART_CR1_CMIE |
                            USART_CR1_RTOIE | USART_CR1_EOBIE | USART_CR1_TXFEIE | USART_CR1_RXFFIE;
  const uint32_t pin = hw->pin_index;
  return (RCC->AHB4ENR & hw->gpio_clock_mask) != 0U &&
         ((hw->gpio->MODER >> (2U * pin)) & 3U) == 2U &&
         ((hw->gpio->AFR[pin / 8U] >> (4U * (pin % 8U))) & 15U) == hw->alternate &&
         (RCC->D2CFGR & hw->apb_mask) == hw->timing->apb_divider &&
         hw->uart->BRR == hw->timing->brr && hw->uart->PRESC == 0U &&
         (hw->uart->CR1 & (controls | format)) == (required | line_format(hw)) &&
         hw->uart->CR2 == stop_format(hw);
}

static rmec_status_t prepare_rx(const void *hardware) {
  const stm32h7_uart_async_hw_t *hw = hardware;
  NVIC_DisableIRQ(hw->irq);
  if (!tick_ready()) {
    return RMEC_ERROR_NOT_INITIALIZED;
  }
  if ((*hw->clock_enable & hw->clock_mask) == 0U ||
      (RCC->D2CCIP2R & hw->mux_mask) != 0U || !rx_format_ready(hw, 0U) ||
      hw->uart->CR3 != fifo_threshold(hw)) {
    return RMEC_ERROR_HARDWARE;
  }

  USART_TypeDef *uart = hw->uart;
  uart->CR1 |= USART_CR1_UE;
  clear_stale(hw);
  uart->CR1 |= USART_CR1_RE;
  if (!wait_rx_ack(uart, true)) {
    (void)stop(hw);
    return RMEC_ERROR_HARDWARE;
  }
  uart->CR3 = rx_control(hw);
  uart->CR1 |= rx_interrupts(hw);
  return RMEC_OK;
}

static void enable_irq(const void *hardware) {
  const stm32h7_uart_async_hw_t *hw = hardware;
  NVIC_EnableIRQ(hw->irq);
}

static rmec_status_t release(const void *hardware) {
  const stm32h7_uart_async_hw_t *hw = hardware;
  const rmec_status_t stopped = stop(hw);
  if (stopped != RMEC_OK) {
    return stopped;
  }

  const uintptr_t mask = enter_critical();
  reset_port(hw);
  *hw->clock_enable &= ~hw->clock_mask;
  (void)*hw->clock_enable;
  /* The GPIO clock is shared. Isolate only the RX pin and keep the clock. */
  RCC->AHB4ENR |= hw->gpio_clock_mask;
  (void)RCC->AHB4ENR;
  HAL_GPIO_DeInit(hw->gpio, 1U << hw->pin_index);
  NVIC_ClearPendingIRQ(hw->irq);
  exit_critical(mask);
  return RMEC_OK;
}

static bool sample_rx(const void *hardware, uint32_t *fault_ms, uint32_t *flags) {
  const stm32h7_uart_async_hw_t *hw = hardware;
  const uint32_t required = USART_CR1_UE | USART_CR1_RE | rx_interrupts(hw);
  if (NVIC_GetEnableIRQ(hw->irq) && (*hw->clock_enable & hw->clock_mask) != 0U &&
      (RCC->D2CCIP2R & hw->mux_mask) == 0U && tick_ready() &&
      rx_format_ready(hw, required) &&
      hw->uart->CR3 == rx_control(hw)) {
    *flags = hw->uart->ISR;
    if (*flags & USART_ISR_REACK) { return true; }
  }
  NVIC_DisableIRQ(hw->irq);
  NVIC_ClearPendingIRQ(hw->irq);
  *fault_ms = now_ms(hw);
  return false;
}

static bool check_rx(const void *hardware, uint32_t *fault_ms) {
  uint32_t flags;
  return sample_rx(hardware, fault_ms, &flags);
}

static bool rx_fifo_pending(const void *hardware) {
  const stm32h7_uart_async_hw_t *hw = hardware;
  return hw->timing->fifo && (*hw->clock_enable & hw->clock_mask) != 0U &&
         (hw->uart->ISR & USART_ISR_RXNE_RXFNE) != 0U;
}

const rmec_uart_async_backend_t stm32h7_uart_async_backend = {
    .context_status = context_status,
    .enter_critical = enter_critical,
    .exit_critical = exit_critical,
    .now_ms = now_ms,
    .configure = configure,
    .prepare_rx = prepare_rx,
    .enable_irq = enable_irq,
    .check_rx = check_rx,
    .rx_fifo_pending = rx_fifo_pending,
    .stop = stop,
    .release = release,
};

void stm32h7_uart_async_irq(rmec_uart_async_t *instance) {
  if (instance->status.state != RMEC_UART_ASYNC_RUNNING ||
      instance->binding->claim->owner != instance) {
    return;
  }
  const stm32h7_uart_async_hw_t *hw = instance->binding->hardware;
  uint32_t fault_ms;
  uint32_t flags;
  if (!sample_rx(hw, &fault_ms, &flags)) {
    rmec_uart_async_isr_fault(instance, 0U, 0U, true, fault_ms);
    return;
  }

  USART_TypeDef *uart = hw->uart;
  if (hw->timing->fifo) {
    /* IDLE is a service trigger only, never a protocol event on this port. */
    if (flags & USART_ISR_IDLE) {
      uart->ICR = USART_ICR_IDLECF;
    }
    for (unsigned i = 0; i < RX_FIFO_DEPTH; ++i) {
      if (flags & RX_FLAGS) {
        break;
      }
      if (!(flags & USART_ISR_RXNE_RXFNE)) {
        return;
      }
      const uint8_t byte = (uint8_t)READ_REG(uart->RDR);
      rmec_uart_async_isr_data(instance, byte, HAL_GetTick());
      flags = uart->ISR;
    }
    if (!(flags & RX_FLAGS)) {
      if (flags & USART_ISR_RXNE_RXFNE) {
        NVIC_SetPendingIRQ(hw->irq);
      }
      return;
    }
  }

  const bool data = (flags & USART_ISR_RXNE_RXFNE) != 0U;
  const bool idle = hw->rx_idle && (flags & USART_ISR_IDLE) != 0U;
  const bool ambiguous = data && idle;
  if ((flags & RX_FLAGS) == 0U && !ambiguous) {
    if (data) {
      const uint8_t byte = (uint8_t)uart->RDR;
      rmec_uart_async_isr_data(instance, byte, HAL_GetTick());
    } else if (idle) {
      uart->ICR = USART_ICR_IDLECF;
      rmec_uart_async_isr_idle(instance, HAL_GetTick());
    }
    return;
  }

  uint32_t reasons = 0U;
  uint32_t clear = idle ? USART_ICR_IDLECF : 0U;
  if ((flags & USART_ISR_ORE) != 0U) {
    reasons |= RMEC_UART_ASYNC_GAP_OVERRUN;
    clear |= USART_ICR_ORECF;
  }
  if ((flags & USART_ISR_FE) != 0U) {
    reasons |= RMEC_UART_ASYNC_GAP_FRAMING;
    clear |= USART_ICR_FECF;
  }
  if ((flags & USART_ISR_NE) != 0U) {
    reasons |= RMEC_UART_ASYNC_GAP_NOISE;
    clear |= USART_ICR_NECF;
  }
  if ((flags & USART_ISR_PE) != 0U) {
    reasons |= RMEC_UART_ASYNC_GAP_PARITY;
    clear |= USART_ICR_PECF;
  }
  uart->ICR = clear;
  if (data) {
    /* Clear old error flags before making RDR available for a new byte. */
    uart->RQR = USART_RQR_RXFRQ;
  }
  if (ambiguous) {
    reasons |= RMEC_UART_ASYNC_GAP_AMBIGUOUS;
  }
  /* RXFRQ flushes the whole FIFO. Only its head is known to be present. */
  const bool unknown_loss = hw->timing->fifo || (flags & USART_ISR_ORE) != 0U || !data;
  rmec_uart_async_isr_gap(instance, reasons, data ? 1U : 0U, unknown_loss,
                          HAL_GetTick());
}
