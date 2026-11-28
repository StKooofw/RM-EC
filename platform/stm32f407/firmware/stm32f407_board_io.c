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

static rmec_status_t uart_configure(const void *binding, const rmec_uart_config_t *config, bool reconfigure)
{
    if (!config->tx_enabled || config->rx_enabled || config->baud_rate != 115200U ||
        config->data_bits != 8U || config->stop_bits != 1U || config->parity != RMEC_UART_PARITY_NONE) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    if (reconfigure) { return (USART6->SR & USART_SR_TC) ? RMEC_OK : RMEC_ERROR_BUSY; }
    if (RCC->APB2ENR & RCC_APB2ENR_USART6EN) { return RMEC_ERROR_BUSY; }
    __HAL_RCC_GPIOG_CLK_ENABLE();
    __HAL_RCC_USART6_CLK_ENABLE();
    __HAL_RCC_USART6_FORCE_RESET();
    __HAL_RCC_USART6_RELEASE_RESET();
    USART6->BRR = (HAL_RCC_GetPCLK2Freq() + 57600U) / 115200U;
    USART6->CR1 = USART_CR1_UE | USART_CR1_TE;
    pin_mode(binding, GPIO_MODE_AF_PP, GPIO_NOPULL, GPIO_AF8_USART6);
    return RMEC_OK;
}

static rmec_status_t uart_stop(const void *binding, bool faulted)
{
    if (!faulted && !(USART6->SR & USART_SR_TC)) { return RMEC_ERROR_BUSY; }
    pin_mode(binding, GPIO_MODE_INPUT, GPIO_NOPULL, 0);
    USART6->CR1 = 0;
    __HAL_RCC_USART6_CLK_DISABLE();
    return RMEC_OK;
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
    (void)binding;
    if (!(USART6->SR & USART_SR_TXE)) { return RMEC_ERROR_BUSY; }
    USART6->DR = byte;
    return RMEC_OK;
}
const rmec_uart_backend_t stm32f407_usart6_tx_backend = {
    .context_status = uart_context, .configure = uart_configure, .stop = uart_stop,
    .now_us = uart_now, .wait_for_poll = uart_wait, .try_write = uart_write,
};

static rmec_status_t pwm_enable(void *binding, bool enabled)
{
    const stm32f407_io_pin_t *pin = binding;
    if (enabled) {
        TIM5->EGR = TIM_EGR_UG;
        TIM5->CCER = TIM_CCER_CC1E;
        pin_mode(pin, GPIO_MODE_AF_PP, GPIO_NOPULL, GPIO_AF2_TIM5);
        TIM5->CR1 |= TIM_CR1_CEN;
    } else {
        pin->gpio->BSRR = (uint32_t)pin->mask << 16;
        pin_mode(pin, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL, 0);
        TIM5->CCER = 0;
        TIM5->CR1 &= ~TIM_CR1_CEN;
    }
    return RMEC_OK;
}
static rmec_status_t pwm_duty(void *binding, uint16_t duty)
{
    (void)binding;
    TIM5->CCR1 = (uint32_t)(((uint64_t)(TIM5->ARR + 1U) * duty + 5000U) / 10000U);
    return RMEC_OK;
}
static rmec_status_t pwm_configure(void *binding, const rmec_pwm_config_t *config, bool acquire,
                                  rmec_pwm_rate_t *rate)
{
    if (acquire && (RCC->APB1ENR & RCC_APB1ENR_TIM5EN)) { return RMEC_ERROR_BUSY; }
    const uint32_t clock = 84000000U;
    if (HAL_RCC_GetPCLK1Freq() != clock / 2U || config->frequency_hz > clock / 2U ||
        clock % config->frequency_hz != 0U) { return RMEC_ERROR_NOT_SUPPORTED; }
    if (acquire) {
        __HAL_RCC_GPIOH_CLK_ENABLE();
        __HAL_RCC_TIM5_CLK_ENABLE();
        __HAL_RCC_TIM5_FORCE_RESET();
        __HAL_RCC_TIM5_RELEASE_RESET();
    }
    pwm_enable(binding, false);
    TIM5->PSC = 0;
    TIM5->CR1 = TIM_CR1_ARPE;
    TIM5->ARR = clock / config->frequency_hz - 1U;
    TIM5->CCMR1 = (6U << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE;
    TIM5->EGR = TIM_EGR_UG;
    pwm_duty(binding, config->duty_permyriad);
    *rate = (rmec_pwm_rate_t){clock, clock / config->frequency_hz};
    return RMEC_OK;
}
static rmec_status_t pwm_release(void *binding)
{
    pwm_enable(binding, false);
    __HAL_RCC_TIM5_CLK_DISABLE();
    return RMEC_OK;
}
const rmec_pwm_backend_t stm32f407_tim5_ch1_backend = {
    .foreground = foreground, .configure = pwm_configure, .set_duty = pwm_duty,
    .set_enabled = pwm_enable, .release = pwm_release,
};
