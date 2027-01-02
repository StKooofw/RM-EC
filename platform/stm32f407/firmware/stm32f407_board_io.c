#include "stm32f407_board_io.h"
#include "stm32f4xx_hal.h"

static bool foreground(void)
{
    return __get_IPSR() == 0U;
}

static void pin_mode(const stm32f407_io_pin_t *pin, uint32_t mode, uint32_t pull, uint32_t af)
{
    GPIO_InitTypeDef config = {.Pin = pin->mask, .Mode = mode, .Pull = pull, .Alternate = af};
    HAL_GPIO_Init(pin->gpio, &config);
}

static bool in_isr(void) { return !foreground(); }
static rmec_status_t key_restore(const void *binding)
{
    pin_mode(binding, GPIO_MODE_INPUT, GPIO_PULLUP, 0);
    return RMEC_OK;
}
static rmec_status_t key_configure(const void *binding, const rmec_gpio_config_t *config)
{
    if (config->direction != RMEC_GPIO_INPUT || config->pull != RMEC_GPIO_PULL_UP) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    __HAL_RCC_GPIOA_CLK_ENABLE();
    return key_restore(binding);
}
static bool key_read(const void *binding)
{
    const stm32f407_io_pin_t *pin = binding;
    return (pin->gpio->IDR & pin->mask) != 0U;
}
const rmec_gpio_backend_t stm32f407_key_backend = {
    .in_isr = in_isr, .configure = key_configure, .restore = key_restore, .read = key_read,
};

static rmec_status_t uart_context(bool transfer)
{
    return foreground() && (!transfer || (!__get_PRIMASK() && !__get_BASEPRI() && !__get_FAULTMASK()))
        ? RMEC_OK : RMEC_ERROR_NOT_SUPPORTED;
}

static bool console_submitted;
static uint32_t console_clock;

static bool uart_tx_enabled(const stm32f407_io_pin_t *tx)
{
    const uint32_t pin = POSITION_VAL(tx->mask);
    if (!(RCC->APB2ENR & RCC_APB2ENR_USART6EN) || !__HAL_RCC_GPIOG_IS_CLK_ENABLED() ||
        ((tx->gpio->MODER >> (2U * pin)) & 3U) != GPIO_MODE_AF_PP ||
        ((tx->gpio->AFR[pin / 8U] >> (4U * (pin % 8U))) & 15U) != GPIO_AF8_USART6 ||
        (tx->gpio->OTYPER & tx->mask) != 0U || USART6->CR3 != 0U ||
        USART6->CR1 != (USART_CR1_UE | USART_CR1_TE) || USART6->CR2 != 0U ||
        HAL_RCC_GetPCLK2Freq() != console_clock || USART6->BRR != (console_clock + 57600U) / 115200U) {
        console_clock = 0U;
    }
    return console_clock != 0U;
}

static void uart_release(const void *binding)
{
    __HAL_RCC_GPIOG_CLK_ENABLE();
    pin_mode(binding, GPIO_MODE_INPUT, GPIO_NOPULL, 0);
    if (RCC->APB2ENR & RCC_APB2ENR_USART6EN) { USART6->CR1 = 0; }
    __HAL_RCC_USART6_CLK_DISABLE();
}

static rmec_status_t uart_configure(const void *binding, const rmec_uart_config_t *config, bool reconfigure)
{
    if (!config->tx_enabled || config->rx_enabled || config->baud_rate != 115200U ||
        config->data_bits != 8U || config->stop_bits != 1U || config->parity != RMEC_UART_PARITY_NONE) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    if (reconfigure) {
        if (!uart_tx_enabled(binding)) {
            uart_release(binding);
            return RMEC_ERROR_HARDWARE;
        }
        if (!(USART6->SR & USART_SR_TC)) { return RMEC_ERROR_BUSY; }
        console_submitted = false;
        return RMEC_OK;
    }
    if ((RCC->APB2ENR & RCC_APB2ENR_USART6EN) || (RCC->APB2RSTR & RCC_APB2RSTR_USART6RST) ||
        NVIC_GetEnableIRQ(USART6_IRQn)) {
        return RMEC_ERROR_BUSY;
    }
    __HAL_RCC_GPIOG_CLK_ENABLE();
    __HAL_RCC_USART6_CLK_ENABLE();
    __HAL_RCC_USART6_FORCE_RESET();
    __HAL_RCC_USART6_RELEASE_RESET();
    console_submitted = false;
    console_clock = HAL_RCC_GetPCLK2Freq();
    USART6->BRR = (console_clock + 57600U) / 115200U;
    USART6->CR1 = USART_CR1_UE | USART_CR1_TE;
    pin_mode(binding, GPIO_MODE_AF_PP, GPIO_NOPULL, GPIO_AF8_USART6);
    if (uart_tx_enabled(binding)) { return RMEC_OK; }
    uart_release(binding);
    return RMEC_ERROR_HARDWARE;
}

static rmec_status_t uart_stop(const void *binding, bool faulted)
{
    /* Failed setup already released USART6. Its next owner may be active. */
    if (faulted) { return console_submitted ? RMEC_ERROR_HARDWARE : RMEC_OK; }
    const bool enabled = uart_tx_enabled(binding);
    if (enabled && !(USART6->SR & USART_SR_TC)) { return RMEC_ERROR_BUSY; }
    uart_release(binding);
    return console_submitted && !enabled ? RMEC_ERROR_HARDWARE : RMEC_OK;
}

static rmec_status_t uart_now(const void *binding, uint32_t *now)
{
    (void)binding;
    if (!(TIM7->DIER & TIM_DIER_UIE) || !(TIM7->CR1 & TIM_CR1_CEN) || !NVIC_GetEnableIRQ(TIM7_IRQn)) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    *now = HAL_GetTick() * 1000U;
    return RMEC_OK;
}
static void uart_wait(void) { __NOP(); }
static rmec_status_t uart_write(const void *binding, uint8_t byte)
{
    if (!uart_tx_enabled(binding)) { return RMEC_ERROR_HARDWARE; }
    if (!(USART6->SR & USART_SR_TXE)) { return RMEC_ERROR_BUSY; }
    USART6->DR = byte;
    console_submitted = true;
    return RMEC_OK;
}
const rmec_uart_backend_t stm32f407_usart6_tx_backend = {
    .context_status = uart_context, .configure = uart_configure, .stop = uart_stop,
    .now_us = uart_now, .wait_for_poll = uart_wait, .stalled_wait_limit = 100000U,
    .try_write = uart_write,
};

/* The same foreground owner serializes every TIM5 PWM operation. */
static uint32_t tim5_claims;

static volatile uint32_t *pwm_compare(unsigned int channel)
{
    switch (channel) {
    case 0U: return &TIM5->CCR1;
    case 1U: return &TIM5->CCR2;
    default: return &TIM5->CCR3;
    }
}

static volatile uint32_t *pwm_mode(unsigned int channel)
{
    return channel < 2U ? &TIM5->CCMR1 : &TIM5->CCMR2;
}

static unsigned int pwm_mode_shift(unsigned int channel)
{
    return channel == 1U ? 8U : 0U;
}

static bool pwm_healthy(void *binding, bool enabled)
{
    if (!(RCC->APB1ENR & RCC_APB1ENR_TIM5EN)) { return false; }
    const stm32f407_tim5_pwm_binding_t *channel = binding;
    const unsigned int index = channel->channel_index;
    const uint32_t output = TIM_CCER_CC1E << (4U * index);
    if (!enabled) { return !(TIM5->CCER & output); }
    const unsigned int pin = 10U + index;
    return (TIM5->CR1 & TIM_CR1_CEN) && (TIM5->CCER & output) &&
           ((channel->pin.gpio->MODER >> (2U * pin)) & 3U) == GPIO_MODE_AF_PP &&
           ((channel->pin.gpio->AFR[1] >> (4U * (pin - 8U))) & 15U) == GPIO_AF2_TIM5;
}

static rmec_status_t pwm_enable(void *binding, bool enabled)
{
    const stm32f407_tim5_pwm_binding_t *channel = binding;
    const unsigned int index = channel->channel_index;
    const uint32_t output = TIM_CCER_CC1E << (4U * index);
    const stm32f407_io_pin_t *pin = &channel->pin;
    if (enabled) {
        if ((TIM5->CR1 & TIM_CR1_CEN) == 0U) {
            TIM5->EGR = TIM_EGR_UG;
        } else {
            /* Load only this channel's compare while its output is disconnected. */
            volatile uint32_t *mode = pwm_mode(index);
            volatile uint32_t *compare = pwm_compare(index);
            const uint32_t preload = TIM_CCMR1_OC1PE << pwm_mode_shift(index);
            const uint32_t duty = *compare;
            *mode &= ~preload;
            *compare = duty;
            *mode |= preload;
        }
        TIM5->CCER |= output;
        pin_mode(pin, GPIO_MODE_AF_PP, GPIO_NOPULL, GPIO_AF2_TIM5);
        TIM5->CR1 |= TIM_CR1_CEN;
    } else {
        pin->gpio->BSRR = (uint32_t)pin->mask << 16;
        pin_mode(pin, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL, 0);
        if (RCC->APB1ENR & RCC_APB1ENR_TIM5EN) {
            TIM5->CCER &= ~output;
            if ((TIM5->CCER & (TIM_CCER_CC1E | TIM_CCER_CC2E | TIM_CCER_CC3E)) == 0U) {
                TIM5->CR1 &= ~TIM_CR1_CEN;
            }
        }
        /* The RGB channels use PH10, PH11 and PH12 in channel order. */
        const unsigned int shift = 2U * (10U + index);
        if (((pin->gpio->MODER >> shift) & 3U) != GPIO_MODE_OUTPUT_PP ||
            ((pin->gpio->ODR | pin->gpio->IDR) & pin->mask) != 0U) {
            return RMEC_ERROR_HARDWARE;
        }
    }
    return RMEC_OK;
}
static rmec_status_t pwm_duty(void *binding, uint16_t duty)
{
    const stm32f407_tim5_pwm_binding_t *channel = binding;
    *pwm_compare(channel->channel_index) =
        (uint32_t)(((uint64_t)(TIM5->ARR + 1U) * duty + 5000U) / 10000U);
    return RMEC_OK;
}
static rmec_status_t pwm_configure(void *binding, const rmec_pwm_config_t *config, bool acquire,
                                  rmec_pwm_rate_t *rate)
{
    const stm32f407_tim5_pwm_binding_t *channel = binding;
    const unsigned int index = channel->channel_index;
    const uint32_t claim = 1U << index;
    if (acquire && ((tim5_claims & claim) ||
                    (tim5_claims == 0U && (RCC->APB1ENR & RCC_APB1ENR_TIM5EN)))) {
        return RMEC_ERROR_BUSY;
    }
    const uint32_t clock = 84000000U;
    if (HAL_RCC_GetPCLK1Freq() != clock / 2U || config->frequency_hz > clock / 2U ||
        clock % config->frequency_hz != 0U) { return RMEC_ERROR_NOT_SUPPORTED; }
    const uint32_t period = clock / config->frequency_hz;
    const uint32_t peers = tim5_claims & ~claim;
    if (peers && !(RCC->APB1ENR & RCC_APB1ENR_TIM5EN)) { return RMEC_ERROR_BUSY; }
    if (peers && (TIM5->PSC != 0U || TIM5->ARR != period - 1U)) { return RMEC_ERROR_BUSY; }

    if (tim5_claims == 0U) {
        __HAL_RCC_GPIOH_CLK_ENABLE();
        __HAL_RCC_TIM5_CLK_ENABLE();
        __HAL_RCC_TIM5_FORCE_RESET();
        __HAL_RCC_TIM5_RELEASE_RESET();
    }
    /* A failed hold-low still owns the channel so deinit can recheck it. */
    tim5_claims |= claim;
    const rmec_status_t status = pwm_enable(binding, false);
    if (status != RMEC_OK) { return status; }
    if (!peers) {
        TIM5->PSC = 0;
        TIM5->CR1 = TIM_CR1_ARPE;
        TIM5->ARR = period - 1U;
    }
    volatile uint32_t *mode = pwm_mode(index);
    const unsigned int shift = pwm_mode_shift(index);
    const uint32_t pwm1 = (6U << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE;
    *mode = (*mode & ~(0xffU << shift)) | (pwm1 << shift);
    pwm_duty(binding, config->duty_permyriad);
    if (!peers) { TIM5->EGR = TIM_EGR_UG; }
    *rate = (rmec_pwm_rate_t){clock, period};
    return RMEC_OK;
}
static rmec_status_t pwm_release(void *binding)
{
    const stm32f407_tim5_pwm_binding_t *channel = binding;
    const unsigned int index = channel->channel_index;
    const rmec_status_t status = pwm_enable(binding, false);
    if (status != RMEC_OK) { return status; }
    if (RCC->APB1ENR & RCC_APB1ENR_TIM5EN) {
        *pwm_mode(index) &= ~(0xffU << pwm_mode_shift(index));
        *pwm_compare(index) = 0U;
    }
    tim5_claims &= ~(1U << index);
    if (tim5_claims == 0U) { __HAL_RCC_TIM5_CLK_DISABLE(); }
    return RMEC_OK;
}
const rmec_pwm_backend_t stm32f407_tim5_pwm_backend = {
    .foreground = foreground, .configure = pwm_configure, .set_duty = pwm_duty,
    .set_enabled = pwm_enable, .release = pwm_release, .healthy = pwm_healthy,
};
