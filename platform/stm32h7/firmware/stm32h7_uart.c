#include "stm32h7_uart.h"

#include "stm32h7xx_hal.h"

#ifdef RMEC_DMMC02_RTOS
#include "FreeRTOS.h"
#include "task.h"
#endif

enum {
    TIMER_HZ = 1000000U,
    INIT_TIMEOUT_US = 10000U,
    MAX_BAUD_ERROR_PERMILLE = 20U,
};

static rmec_status_t context_status(bool transfer)
{
    if (__get_IPSR() != 0U || __get_PRIMASK() != 0U || __get_BASEPRI() != 0U ||
        __get_FAULTMASK() != 0U) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
#ifdef RMEC_DMMC02_RTOS
    const BaseType_t scheduler = xTaskGetSchedulerState();
    if (scheduler == taskSCHEDULER_SUSPENDED) {
        return RMEC_ERROR_BUSY;
    }
    if (transfer && scheduler != taskSCHEDULER_RUNNING) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    if (transfer && (SysTick->CTRL & (SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk)) !=
                        (SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk)) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
#else
    (void)transfer;
#endif
    return RMEC_OK;
}

static rmec_status_t now_us(const void *binding, uint32_t *now)
{
    (void)binding;
    if (!__HAL_RCC_TIM5_IS_CLK_ENABLED() || (TIM5->CR1 & TIM_CR1_CEN) == 0U) {
        return RMEC_ERROR_HARDWARE;
    }
    *now = TIM5->CNT;
    return RMEC_OK;
}

static void wait_for_poll(void)
{
#ifdef RMEC_DMMC02_RTOS
    vTaskDelay(1U);
#endif
}

static void release_hardware(const stm32h7_uart_binding_t *binding)
{
    __HAL_RCC_USART1_FORCE_RESET();
    __HAL_RCC_USART1_RELEASE_RESET();
    __HAL_RCC_USART1_CLK_DISABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    HAL_GPIO_DeInit((GPIO_TypeDef *)binding->port, binding->tx_pin | binding->rx_pin);
    TIM5->CR1 = 0;
    __HAL_RCC_TIM5_CLK_DISABLE();
}

/* USART1 shares this selector with USART6/9/10. Only the board owns it. */
static bool uses_pclk2(void)
{
    return __HAL_RCC_GET_USART1_SOURCE() == RCC_USART16910CLKSOURCE_D2PCLK2;
}

/* A restored divider cannot make previously queued bytes trustworthy. */
static uint32_t line_clock, line_brr, line_format, line_stop;
static bool tx_submitted;
static uint32_t lost_pins;

/* A lost RX route must not abort a healthy TX tail while waiting for TC. */
static bool pin_ready(const stm32h7_uart_binding_t *binding, uint32_t mask)
{
    const GPIO_TypeDef *port = binding->port;
    const uint32_t pin = POSITION_VAL(mask);
    if (((port->MODER >> (2U * pin)) & 3U) != GPIO_MODE_AF_PP ||
        ((port->AFR[pin / 8U] >> (4U * (pin % 8U))) & 15U) != binding->alternate ||
        (mask == binding->tx_pin && (port->OTYPER & mask) != 0U)) {
        lost_pins |= mask;
    }
    return (lost_pins & mask) == 0U;
}

static bool transfer_line_valid(void)
{
    const uint32_t format = USART_CR1_M0 | USART_CR1_M1 | USART_CR1_PCE | USART_CR1_PS |
                            USART_CR1_OVER8 | USART_CR1_FIFOEN;
    if (!uses_pclk2() || !__HAL_RCC_USART1_IS_CLK_ENABLED() || !__HAL_RCC_GPIOA_IS_CLK_ENABLED() ||
        HAL_RCC_GetPCLK2Freq() != line_clock || USART1->BRR != line_brr ||
        USART1->PRESC != 0U || (USART1->CR1 & format) != (line_format & format) ||
        USART1->CR2 != line_stop || USART1->CR3 != 0U) {
        line_clock = 0U;
    }
    return line_clock != 0U;
}

static uint32_t tx_flags(const stm32h7_uart_binding_t *binding)
{
    const uint32_t required = USART_CR1_UE | USART_CR1_TE;
    if ((USART1->CR1 & required) != required || !pin_ready(binding, binding->tx_pin)) {
        return 0U;
    }
    return USART1->ISR;
}

static rmec_status_t stop(const void *context, bool faulted)
{
    /* All hardware failures in configure() already relinquish the binding. */
    if (faulted) { return RMEC_OK; }
    /* Deinit aborts a damaged transfer. A stopped kernel cannot finish TC. */
    const uint32_t flags = transfer_line_valid() ? tx_flags(context) : 0U;
    const bool enabled = (flags & USART_ISR_TEACK) != 0U;
    if (enabled && !(flags & USART_ISR_TC)) { return RMEC_ERROR_BUSY; }
    release_hardware(context);
    return tx_submitted && !enabled ? RMEC_ERROR_HARDWARE : RMEC_OK;
}

static rmec_status_t configure(const void *context, const rmec_uart_config_t *config,
                               bool reconfigure)
{
    const stm32h7_uart_binding_t *binding = context;
    const uint32_t uart_clock = HAL_RCC_GetPCLK2Freq();
    const uint32_t timer_clock = HAL_RCC_GetPCLK1Freq();
    const uint32_t timer_div = timer_clock / TIMER_HZ;
    /* Only the current APB1 /1 clock tree is qualified for this time source. */
    if ((RCC->D2CFGR & RCC_D2CFGR_D2PPRE1_2) != 0U || timer_div == 0U ||
        timer_div > UINT16_MAX + 1U || timer_clock % TIMER_HZ != 0U || uart_clock == 0U) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    /* Bound both the rounded numerator and rounded BRR product. */
    if (uart_clock > UINT32_MAX / 2U || config->baud_rate > uart_clock / 16U) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    const uint32_t brr = (uart_clock + config->baud_rate / 2U) / config->baud_rate;
    const uint32_t requested_clock = brr * config->baud_rate;
    const uint32_t error =
        requested_clock > uart_clock ? requested_clock - uart_clock : uart_clock - requested_clock;
    if (brr > UINT16_MAX || error > requested_clock / (1000U / MAX_BAUD_ERROR_PERMILLE)) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    /* A gated clock does not release another owner's reset or IRQ. */
    if (!reconfigure && (__HAL_RCC_USART1_IS_CLK_ENABLED() || __HAL_RCC_TIM5_IS_CLK_ENABLED() ||
                         (RCC->APB2RSTR & RCC_APB2RSTR_USART1RST) || (RCC->APB1LRSTR & RCC_APB1LRSTR_TIM5RST) ||
                         NVIC_GetEnableIRQ(USART1_IRQn) || NVIC_GetEnableIRQ(TIM5_IRQn))) {
        return RMEC_ERROR_BUSY;
    }
    if (!(reconfigure ? transfer_line_valid() : uses_pclk2())) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    if (reconfigure) {
        const uint32_t flags = tx_flags(binding);
        if (flags & USART_ISR_TEACK) {
            if (!(flags & USART_ISR_TC)) { return RMEC_ERROR_BUSY; }
        } else if (tx_submitted) {
            release_hardware(binding);
            return RMEC_ERROR_HARDWARE;
        }
    }

    __HAL_RCC_TIM5_CLK_ENABLE();
    __HAL_RCC_TIM5_FORCE_RESET();
    __HAL_RCC_TIM5_RELEASE_RESET();
    /* Flush the reset release before the first APB timer write. */
    (void)RCC->APB1LRSTR;
    TIM5->PSC = timer_div - 1U;
    TIM5->ARR = UINT32_MAX;
    if (TIM5->PSC != timer_div - 1U) {
        if (reconfigure) {
            release_hardware(binding);
            return RMEC_ERROR_HARDWARE;
        }
        __HAL_RCC_TIM5_CLK_DISABLE();
        return RMEC_ERROR_HARDWARE;
    }
    TIM5->EGR = TIM_EGR_UG;
    TIM5->SR = 0;
    TIM5->CR1 = TIM_CR1_CEN;

    __HAL_RCC_USART1_CLK_ENABLE();
    __HAL_RCC_USART1_FORCE_RESET();
    __HAL_RCC_USART1_RELEASE_RESET();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    GPIO_TypeDef *port = (GPIO_TypeDef *)binding->port;
    HAL_GPIO_DeInit(port, binding->tx_pin | binding->rx_pin);
    GPIO_InitTypeDef pins = {
        .Mode = GPIO_MODE_AF_PP,
        .Speed = GPIO_SPEED_FREQ_LOW,
        .Alternate = binding->alternate,
    };
    if (config->tx_enabled) {
        pins.Pin = binding->tx_pin;
        pins.Pull = GPIO_NOPULL;
        HAL_GPIO_Init(port, &pins);
    }
    if (config->rx_enabled) {
        pins.Pin = binding->rx_pin;
        pins.Pull = GPIO_PULLUP;
        HAL_GPIO_Init(port, &pins);
    }

    /* H7 M encodes data plus parity. The public size is payload bits. */
    const uint32_t frame_bits = config->data_bits + (config->parity != RMEC_UART_PARITY_NONE);
    const uint32_t word = frame_bits == 7U ? USART_CR1_M1 : (frame_bits == 9U ? USART_CR1_M0 : 0U);
    uint32_t cr1 = USART_CR1_FIFOEN | word;
    uint32_t ack = 0;
    if (config->parity != RMEC_UART_PARITY_NONE) {
        cr1 |= USART_CR1_PCE | (config->parity == RMEC_UART_PARITY_ODD ? USART_CR1_PS : 0U);
    }
    if (config->tx_enabled) {
        cr1 |= USART_CR1_TE;
        ack |= USART_ISR_TEACK;
    }
    if (config->rx_enabled) {
        cr1 |= USART_CR1_RE;
        ack |= USART_ISR_REACK;
    }
    USART_TypeDef *uart = (USART_TypeDef *)binding->instance;
    uart->BRR = brr;
    line_stop = config->stop_bits == 2U ? USART_CR2_STOP_1 : 0U;
    uart->CR2 = line_stop;
    uart->CR1 = cr1 | USART_CR1_UE;
    const uint32_t start = TIM5->CNT;
    /* The repetition cap also protects initialization if the timer fails to start. */
    for (uint32_t poll = 0; poll < SystemCoreClock / 100U; ++poll) {
        if ((uart->ISR & ack) == ack && TIM5->CNT != start) {
            line_clock = uart_clock;
            line_brr = brr;
            line_format = cr1;
            lost_pins = 0U;
            if (!transfer_line_valid() ||
                (config->tx_enabled && !pin_ready(binding, binding->tx_pin)) ||
                (config->rx_enabled && !pin_ready(binding, binding->rx_pin))) {
                break;
            }
            tx_submitted = false;
            return RMEC_OK;
        }
        if (TIM5->CNT - start >= INIT_TIMEOUT_US) {
            break;
        }
    }
    release_hardware(binding);
    return RMEC_ERROR_HARDWARE;
}

static rmec_status_t try_write(const void *context, uint8_t value)
{
    const stm32h7_uart_binding_t *binding = context;
    USART_TypeDef *uart = (USART_TypeDef *)binding->instance;
    const uint32_t flags = transfer_line_valid() ? tx_flags(binding) : 0U;
    if ((flags & USART_ISR_TEACK) == 0U) {
        return RMEC_ERROR_HARDWARE;
    }
    if ((flags & USART_ISR_TXE_TXFNF) == 0U) {
        return RMEC_ERROR_BUSY;
    }
    uart->TDR = value;
    tx_submitted = true;
    return RMEC_OK;
}

static rmec_status_t try_read(const void *context, uint8_t *value, uint32_t *faults)
{
    const stm32h7_uart_binding_t *binding = context;
    USART_TypeDef *uart = (USART_TypeDef *)binding->instance;
    const uint32_t required = USART_CR1_UE | USART_CR1_RE;
    if (!transfer_line_valid() || (uart->CR1 & required) != required ||
        !pin_ready(binding, binding->rx_pin)) {
        return RMEC_ERROR_HARDWARE;
    }
    const uint32_t flags = uart->ISR;
    if ((flags & USART_ISR_REACK) == 0U) {
        return RMEC_ERROR_HARDWARE;
    }
    uint32_t clear = 0;
    if ((flags & USART_ISR_ORE) != 0U) {
        *faults |= RMEC_UART_RX_OVERRUN;
        clear |= USART_ICR_ORECF;
    }
    if ((flags & USART_ISR_FE) != 0U) {
        *faults |= RMEC_UART_RX_FRAMING;
        clear |= USART_ICR_FECF;
    }
    if ((flags & USART_ISR_NE) != 0U) {
        *faults |= RMEC_UART_RX_NOISE;
        clear |= USART_ICR_NECF;
    }
    if ((flags & USART_ISR_PE) != 0U) {
        *faults |= RMEC_UART_RX_PARITY;
        clear |= USART_ICR_PECF;
    }
    if (clear != 0U) {
        uart->ICR = clear;
        uart->RQR = USART_RQR_RXFRQ;
        return RMEC_ERROR_HARDWARE;
    }
    if ((flags & USART_ISR_RXNE_RXFNE) == 0U) {
        return RMEC_ERROR_BUSY;
    }
    *value = (uint8_t)uart->RDR;
    return RMEC_OK;
}

const rmec_uart_backend_t stm32h7_uart_backend = {
    .context_status = context_status,
    .configure = configure,
    .stop = stop,
    .now_us = now_us,
    .wait_for_poll = wait_for_poll,
#ifdef RMEC_DMMC02_RTOS
    /* One delay can straddle a tick edge. Two must advance the 1 MHz clock. */
    .stalled_wait_limit = 2U,
#else
    .stalled_wait_limit = 100000U,
#endif
    .try_write = try_write,
    .try_read = try_read,
};
