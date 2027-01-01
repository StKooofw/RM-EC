#include "stm32f407_uart_async.h"
#include "FreeRTOS.h"
#include "task.h"

/* The register accessors also allow the host model to implement SR/DR side effects. */
#ifndef RMEC_F407_UART_READ_SR
#define RMEC_F407_UART_READ_SR(usart) ((usart)->SR)
#define RMEC_F407_UART_READ_DR(usart) ((usart)->DR)
#endif

#define RX_ERRORS (USART_SR_ORE | USART_SR_FE | USART_SR_NE | USART_SR_PE)

static rmec_status_t context_status(bool needs_active_scheduler)
{
    if (__get_IPSR() || __get_PRIMASK() || __get_BASEPRI() || __get_FAULTMASK()) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    const BaseType_t scheduler = xTaskGetSchedulerState();
    return scheduler != taskSCHEDULER_SUSPENDED &&
           (!needs_active_scheduler || scheduler == taskSCHEDULER_RUNNING)
        ? RMEC_OK : RMEC_ERROR_NOT_SUPPORTED;
}

static uintptr_t enter_critical(void)
{
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    __DMB();
    return mask;
}

static void exit_critical(uintptr_t mask)
{
    __DMB();
    __set_PRIMASK((uint32_t)mask);
}

static uint32_t now_ms(const void *hardware)
{
    (void)hardware;
    return HAL_GetTick();
}

static bool timebase_running(void)
{
    return (RCC->APB1ENR & RCC_APB1ENR_TIM7EN) && (TIM7->CR1 & TIM_CR1_CEN) &&
           (TIM7->DIER & TIM_DIER_UIE) && NVIC_GetEnableIRQ(TIM7_IRQn);
}

/* Call with interrupts masked for the shared RCC and GPIO register updates. */
static void configure_pin(const stm32f407_uart_async_hw_t *hw, bool alternate)
{
    RCC->AHB1ENR |= hw->gpio_enable;
    (void)RCC->AHB1ENR;

    GPIO_TypeDef *gpio = hw->gpio;
    const unsigned mode_shift = 2U * hw->pin;
    const unsigned af_shift = 4U * (hw->pin % 8U);
    gpio->MODER &= ~(3U << mode_shift);
    gpio->PUPDR &= ~(3U << mode_shift);
    uint32_t af = alternate ? hw->af : 0U;
    gpio->AFR[hw->pin / 8U] = (gpio->AFR[hw->pin / 8U] & ~(15U << af_shift)) |
                             (af << af_shift);
    if (alternate) {
        gpio->MODER |= 2U << mode_shift;
    }
}

static void reset_usart(const stm32f407_uart_async_hw_t *hw)
{
    *hw->reset_reg |= hw->reset;
    (void)*hw->reset_reg;
    *hw->reset_reg &= ~hw->reset;
}

static uint32_t line_format(const stm32f407_uart_async_hw_t *hw)
{
    /* RM0090 USART word length includes parity. 9-bit word + even parity is 8E1. */
    return hw->parity == RMEC_UART_PARITY_EVEN ? USART_CR1_M | USART_CR1_PCE : 0U;
}

static uint32_t baud_divider(const stm32f407_uart_async_hw_t *hw)
{
    return (hw->expected_pclk_hz + hw->baud_rate / 2U) / hw->baud_rate;
}

static rmec_status_t configure(const void *hardware, const rmec_uart_async_profile_t *profile)
{
    const stm32f407_uart_async_hw_t *hw = hardware;
    if (profile->baud_rate != hw->baud_rate || profile->parity != hw->parity ||
        profile->data_bits != 8U || profile->stop_bits != 1U || profile->rx_idle != hw->idle) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    if (hw->pclk_hz() != hw->expected_pclk_hz) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    const uintptr_t mask = enter_critical();
    /* The common claim covers async owners. A live clock, reset or NVIC lease
     * also excludes non-async owners such as the legacy console or Robot path. */
    if ((*hw->clock_enable_reg & hw->clock_enable) || (*hw->reset_reg & hw->reset) ||
        NVIC_GetEnableIRQ(hw->irqn)) {
        exit_critical(mask);
        return RMEC_ERROR_BUSY;
    }
    NVIC_DisableIRQ(hw->irqn);
    *hw->clock_enable_reg |= hw->clock_enable;
    (void)*hw->clock_enable_reg;
    reset_usart(hw);
    configure_pin(hw, true);
    exit_critical(mask);

    hw->usart->CR1 = line_format(hw);
    hw->usart->CR2 = 0U;
    hw->usart->CR3 = 0U;
    hw->usart->BRR = baud_divider(hw);
    HAL_NVIC_SetPriority(hw->irqn, 5U, 0U);
    NVIC_ClearPendingIRQ(hw->irqn);
    return RMEC_OK;
}

static void clear_rx(USART_TypeDef *usart)
{
    /* RM0090 USART_SR: read SR, then read DR. */
    (void)RMEC_F407_UART_READ_SR(usart);
    (void)RMEC_F407_UART_READ_DR(usart);
}

static uint32_t dbus_interrupts(const stm32f407_uart_async_hw_t *hw)
{
    return hw->idle ? USART_CR1_IDLEIE | USART_CR1_PEIE : 0U;
}

static bool rx_pin_ready(const stm32f407_uart_async_hw_t *hw)
{
    return (RCC->AHB1ENR & hw->gpio_enable) != 0U &&
           ((hw->gpio->MODER >> (2U * hw->pin)) & 3U) == 2U &&
           ((hw->gpio->AFR[hw->pin / 8U] >> (4U * (hw->pin % 8U))) & 15U) == hw->af;
}

static bool rx_controls_ready(const stm32f407_uart_async_hw_t *hw, bool running)
{
    const uint32_t controls = USART_CR1_UE | USART_CR1_RE | USART_CR1_TE | USART_CR1_M |
                              USART_CR1_PCE | USART_CR1_PS | USART_CR1_OVER8 | USART_CR1_RXNEIE |
                              USART_CR1_PEIE | USART_CR1_IDLEIE | USART_CR1_TXEIE | USART_CR1_TCIE;
    const uint32_t requests = USART_CR3_EIE | USART_CR3_DMAR | USART_CR3_DMAT | USART_CR3_CTSIE;
    const uint32_t cr1 = hw->usart->CR1 & controls;
    const uint32_t required = line_format(hw) |
        (running ? USART_CR1_UE | USART_CR1_RE | USART_CR1_RXNEIE : 0U);
    if ((hw->usart->CR2 & (USART_CR2_STOP | USART_CR2_LBDIE)) != 0U ||
        (hw->usart->CR3 & requests) != (running ? USART_CR3_EIE : 0U)) {
        return false;
    }
    const uint32_t boundary = running ? dbus_interrupts(hw) : 0U;
    if (cr1 == (required | boundary)) { return true; }
    /* Only early PE masks both boundary interrupts until the RXNE read clears PE. */
    return boundary && cr1 == required && (RMEC_F407_UART_READ_SR(hw->usart) & USART_SR_PE);
}

static rmec_status_t prepare_rx(const void *hardware)
{
    const stm32f407_uart_async_hw_t *hw = hardware;
    NVIC_DisableIRQ(hw->irqn);
    if (!(*hw->clock_enable_reg & hw->clock_enable)) {
        return RMEC_ERROR_HARDWARE;
    }
    if (!timebase_running()) { return RMEC_ERROR_NOT_INITIALIZED; }
    if (hw->pclk_hz() != hw->expected_pclk_hz) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    if (!rx_pin_ready(hw) || hw->usart->BRR != baud_divider(hw) ||
        !rx_controls_ready(hw, false)) {
        return RMEC_ERROR_HARDWARE;
    }
    clear_rx(hw->usart);
    NVIC_ClearPendingIRQ(hw->irqn);
    hw->usart->CR3 = USART_CR3_EIE;
    hw->usart->CR1 = line_format(hw) | USART_CR1_UE | USART_CR1_RE |
                    USART_CR1_RXNEIE | dbus_interrupts(hw);
    return RMEC_OK;
}

static void enable_irq(const void *hardware)
{
    const stm32f407_uart_async_hw_t *hw = hardware;
    NVIC_EnableIRQ(hw->irqn);
}

static rmec_status_t stop(const void *hardware)
{
    const stm32f407_uart_async_hw_t *hw = hardware;
    NVIC_DisableIRQ(hw->irqn);
    if (!(*hw->clock_enable_reg & hw->clock_enable)) {
        NVIC_ClearPendingIRQ(hw->irqn);
        return RMEC_ERROR_HARDWARE;
    }
    hw->usart->CR1 = line_format(hw);
    hw->usart->CR3 = 0U;
    clear_rx(hw->usart);
    NVIC_ClearPendingIRQ(hw->irqn);
    return RMEC_OK;
}

static rmec_status_t release(const void *hardware)
{
    const stm32f407_uart_async_hw_t *hw = hardware;
    (void)stop(hw);
    const uintptr_t mask = enter_critical();
    configure_pin(hw, false);
    reset_usart(hw);
    *hw->clock_enable_reg &= ~hw->clock_enable;
    NVIC_ClearPendingIRQ(hw->irqn);
    /* The GPIO bank is shared with other pins. Keep its clock enabled. */
    exit_critical(mask);
    return RMEC_OK;
}

static bool check_rx(const void *hardware, uint32_t *fault_ms)
{
    const stm32f407_uart_async_hw_t *hw = hardware;
    if (!NVIC_GetEnableIRQ(hw->irqn) || !(*hw->clock_enable_reg & hw->clock_enable) || !timebase_running() ||
        hw->pclk_hz() != hw->expected_pclk_hz || hw->usart->BRR != baud_divider(hw) ||
        !rx_pin_ready(hw) || !rx_controls_ready(hw, true)) {
        NVIC_DisableIRQ(hw->irqn);
        *fault_ms = now_ms(hw);
        return false;
    }
    return true;
}

const rmec_uart_async_backend_t stm32f407_uart_async_backend = {
    .context_status = context_status,
    .enter_critical = enter_critical,
    .exit_critical = exit_critical,
    .now_ms = now_ms,
    .configure = configure,
    .prepare_rx = prepare_rx,
    .enable_irq = enable_irq,
    .check_rx = check_rx,
    .stop = stop,
    .release = release,
};

static uint32_t gap_reasons(uint32_t status)
{
    uint32_t reasons = 0U;
    if (status & USART_SR_ORE) { reasons |= RMEC_UART_ASYNC_GAP_OVERRUN; }
    if (status & USART_SR_FE) { reasons |= RMEC_UART_ASYNC_GAP_FRAMING; }
    if (status & USART_SR_NE) { reasons |= RMEC_UART_ASYNC_GAP_NOISE; }
    if (status & USART_SR_PE) { reasons |= RMEC_UART_ASYNC_GAP_PARITY; }
    if ((status & (USART_SR_RXNE | USART_SR_IDLE)) == (USART_SR_RXNE | USART_SR_IDLE)) {
        reasons |= RMEC_UART_ASYNC_GAP_AMBIGUOUS;
    }
    return reasons;
}

void stm32f407_uart_async_irq(rmec_uart_async_t *uart)
{
    const stm32f407_uart_async_hw_t *hw = uart->binding->hardware;
    if (uart->binding->claim->owner != uart || !NVIC_GetEnableIRQ(hw->irqn)) {
        return;
    }
    uint32_t fault_ms;
    if (!check_rx(hw, &fault_ms)) {
        rmec_uart_async_isr_fault(uart, 0U, 0U, true, fault_ms);
        return;
    }

    USART_TypeDef *usart = hw->usart;
    const uint32_t idle_mask = hw->idle ? USART_SR_IDLE : 0U;
    const uintptr_t mask = enter_critical();
    const uint32_t pending = RMEC_F407_UART_READ_SR(usart);
    if (!(pending & (RX_ERRORS | USART_SR_RXNE | idle_mask))) {
        exit_critical(mask);
        return;
    }

    /* Resample immediately before DR with core IRQs masked. A byte arriving
     * after the final SR read cannot be identified by DR alone. */
    const uint32_t status = RMEC_F407_UART_READ_SR(usart) & (RX_ERRORS | USART_SR_RXNE | idle_mask);
    /* RM0090 USART_SR PE: wait for RXNE before clearing an early parity error.
     * Temporarily mask boundary IRQs and leave RXNEIE armed for that byte. */
    if ((status & (USART_SR_PE | USART_SR_RXNE)) == USART_SR_PE) {
        if (status & (USART_SR_ORE | USART_SR_FE | USART_SR_NE)) {
            /* Another error source can keep the IRQ asserted before RXNE. */
            NVIC_DisableIRQ(hw->irqn);
            exit_critical(mask);
            rmec_uart_async_isr_fault(uart, gap_reasons(status), 0U, true, now_ms(hw));
            return;
        }
        usart->CR1 &= ~(USART_CR1_PEIE | USART_CR1_IDLEIE);
        exit_critical(mask);
        return;
    }
    const uint8_t byte = (uint8_t)RMEC_F407_UART_READ_DR(usart);
    if (status & USART_SR_PE) {
        usart->CR1 |= dbus_interrupts(hw);
    }
    exit_critical(mask);

    const uint32_t timestamp_ms = now_ms(hw);
    const bool has_byte = (status & USART_SR_RXNE) != 0U;
    const uint32_t reasons = gap_reasons(status);
    if (reasons) {
        rmec_uart_async_isr_gap(uart, reasons, has_byte, !has_byte || (status & USART_SR_ORE),
                              timestamp_ms);
    } else if (has_byte) {
        rmec_uart_async_isr_data(uart, byte, timestamp_ms);
    } else if (status & USART_SR_IDLE) {
        rmec_uart_async_isr_idle(uart, timestamp_ms);
    }
}
