#include "stm32h7_pwm.h"
#include "stm32h7_pwm_timing.h"
#include "stm32h7xx_hal.h"

/* This backend supports only the DM-MC02 TIM12 CH2 route. */
#define PB15_MODE_SHIFT 30U
#define PB15_MODE_MASK (3UL << PB15_MODE_SHIFT)

static bool foreground(void)
{
    return __get_IPSR() == 0U && __get_PRIMASK() == 0U &&
           __get_BASEPRI() == 0U && __get_FAULTMASK() == 0U;
}

static void pin_mode(const stm32h7_pwm_binding_t *binding, uint32_t mode)
{
    GPIO_InitTypeDef gpio = {
        .Pin = binding->pin, .Mode = mode, .Pull = GPIO_NOPULL,
        .Speed = GPIO_SPEED_FREQ_LOW, .Alternate = binding->alternate,
    };
    HAL_GPIO_Init(binding->port, &gpio);
}

static bool hold_low(const stm32h7_pwm_binding_t *binding)
{
    binding->port->BSRR = (uint32_t)binding->pin << 16;
    pin_mode(binding, GPIO_MODE_OUTPUT_PP);
    /* Take GPIO ownership before removing the peripheral drive. */
    if (__HAL_RCC_TIM12_IS_CLK_ENABLED()) {
        binding->timer->CCER = 0U;
        binding->timer->CR1 &= ~TIM_CR1_CEN;
    }
    return (binding->port->MODER & PB15_MODE_MASK) == (1UL << PB15_MODE_SHIFT) &&
           ((binding->port->ODR | binding->port->IDR) & binding->pin) == 0U;
}

static rmec_status_t configure(void *context, const rmec_pwm_config_t *config,
                               bool acquire, rmec_pwm_rate_t *achieved)
{
    const stm32h7_pwm_binding_t *binding = context;
    if (binding->timer != TIM12 || binding->port != GPIOB ||
        binding->pin != GPIO_PIN_15 || binding->alternate != GPIO_AF2_TIM12 ||
        config->frequency_hz < binding->minimum_hz || config->frequency_hz > binding->maximum_hz) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    const uint32_t apb = (RCC->D2CFGR & RCC_D2CFGR_D2PPRE1) >> RCC_D2CFGR_D2PPRE1_Pos;
    const uint32_t clock = stm32h7_pwm_timer_hz(HAL_RCC_GetHCLKFreq(), HAL_RCC_GetPCLK1Freq(),
                                               apb, (RCC->CFGR & RCC_CFGR_TIMPRE) != 0U);
    stm32h7_pwm_timing_t timing;
    if (!stm32h7_pwm_timing(clock, config->frequency_hz, &timing)) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    if (acquire) {
        if (__HAL_RCC_TIM12_IS_CLK_ENABLED()) {
            return RMEC_ERROR_BUSY;
        }
        __HAL_RCC_GPIOB_CLK_ENABLE();
        const uint32_t mode = (binding->port->MODER & PB15_MODE_MASK) >> PB15_MODE_SHIFT;
        if (mode == 2U || (mode == 1U && (binding->port->ODR & binding->pin) != 0U)) {
            return RMEC_ERROR_BUSY;
        }
        __HAL_RCC_TIM12_CLK_ENABLE();
        __HAL_RCC_TIM12_FORCE_RESET();
        __HAL_RCC_TIM12_RELEASE_RESET();
    }
    if (!hold_low(binding)) {
        return RMEC_ERROR_HARDWARE;
    }

    TIM_TypeDef *const timer = binding->timer;
    timer->CR1 = TIM_CR1_ARPE;
    timer->DIER = 0U;
    timer->PSC = timing.prescaler;
    timer->ARR = (uint32_t)timing.period_counts - 1U;
    timer->CCMR1 = TIM_CCMR1_OC2PE | TIM_CCMR1_OC2M_1 | TIM_CCMR1_OC2M_2;
    timer->CCR2 = stm32h7_pwm_compare(timing.period_counts, config->duty_permyriad);
    timer->EGR = TIM_EGR_UG;
    timer->SR = 0U;
    achieved->numerator_hz = clock;
    achieved->denominator = (uint64_t)(timing.prescaler + 1U) * timing.period_counts;
    return RMEC_OK;
}

static rmec_status_t set_duty(void *context, uint16_t duty)
{
    const stm32h7_pwm_binding_t *binding = context;
    binding->timer->CCR2 = stm32h7_pwm_compare((uint16_t)(binding->timer->ARR + 1U), duty);
    return RMEC_OK;
}

static bool pin_connected(const stm32h7_pwm_binding_t *binding)
{
    return (binding->port->MODER & PB15_MODE_MASK) == (2UL << PB15_MODE_SHIFT) &&
           (binding->port->AFR[1] >> 28) == binding->alternate;
}

static bool healthy(void *context, bool enabled)
{
    const stm32h7_pwm_binding_t *binding = context;
    if (!__HAL_RCC_TIM12_IS_CLK_ENABLED()) { return false; }
    if (!enabled) { return !(binding->timer->CCER & TIM_CCER_CC2E); }
    return (binding->timer->CR1 & TIM_CR1_CEN) && (binding->timer->CCER & TIM_CCER_CC2E) &&
           pin_connected(binding);
}

static rmec_status_t set_enabled(void *context, bool enabled)
{
    const stm32h7_pwm_binding_t *binding = context;
    if (!enabled) {
        return hold_low(binding) ? RMEC_OK : RMEC_ERROR_HARDWARE;
    }
    TIM_TypeDef *const timer = binding->timer;
    timer->EGR = TIM_EGR_UG;
    /* The last count is inactive for every non-full compare value. */
    timer->CNT = timer->ARR;
    timer->SR = 0U;
    timer->CCER = TIM_CCER_CC2E;
    pin_mode(binding, GPIO_MODE_AF_PP);
    if (!pin_connected(binding)) {
        (void)hold_low(binding);
        return RMEC_ERROR_HARDWARE;
    }
    timer->CR1 |= TIM_CR1_CEN;
    return RMEC_OK;
}

static rmec_status_t release(void *context)
{
    const stm32h7_pwm_binding_t *binding = context;
    if (!hold_low(binding)) {
        return RMEC_ERROR_HARDWARE;
    }
    __HAL_RCC_TIM12_FORCE_RESET();
    __HAL_RCC_TIM12_RELEASE_RESET();
    __HAL_RCC_TIM12_CLK_DISABLE();
    /* Retain PB15 as a low push-pull GPIO, with GPIOB clock left available. */
    return RMEC_OK;
}

const rmec_pwm_backend_t stm32h7_tim12_ch2_backend = {
    .foreground = foreground,
    .configure = configure,
    .set_duty = set_duty,
    .set_enabled = set_enabled,
    .release = release,
    .healthy = healthy,
};
