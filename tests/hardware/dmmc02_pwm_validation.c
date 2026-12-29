#include "dmmc02_pwm_validation.h"

#include "dmmc02_platform.h"
#include "dmmc02_pwm.h"
#include "stm32h7xx_hal.h"

enum { SAMPLE_COUNT = 20U, INPUT_SAMPLES = 8192U, BURST_MS = 12U };

typedef struct {
    uint32_t step, status, time_ms, clock_enabled, mode, af, odr, idr;
    uint32_t cr1, ccer, ccmr1, psc, arr, ccr, dier, high_samples;
    uint32_t rate_numerator, rate_denominator;
} pwm_sample_t;

volatile uint32_t phase101_command;
volatile uint32_t phase101_count;
volatile uint32_t phase101_done;
volatile pwm_sample_t phase101_samples[SAMPLE_COUNT];

static bool observe(uint32_t step, rmec_status_t status, rmec_pwm_rate_t rate,
                    bool running, uint32_t high_samples)
{
    const bool clock = __HAL_RCC_TIM12_IS_CLK_ENABLED();
    const pwm_sample_t snapshot = {
        .step = step, .status = status, .time_ms = rmec_time_now_ms(&dmmc02_platform_time),
        .clock_enabled = clock,
        .mode = GPIOB->MODER >> 30, .af = GPIOB->AFR[1] >> 28,
        .odr = (GPIOB->ODR & GPIO_PIN_15) != 0U, .idr = (GPIOB->IDR & GPIO_PIN_15) != 0U,
        .cr1 = clock ? TIM12->CR1 : 0U, .ccer = clock ? TIM12->CCER : 0U,
        .ccmr1 = clock ? TIM12->CCMR1 : 0U, .psc = clock ? TIM12->PSC : 0U,
        .arr = clock ? TIM12->ARR : 0U, .ccr = clock ? TIM12->CCR2 : 0U,
        .dier = clock ? TIM12->DIER : 0U, .high_samples = high_samples,
        .rate_numerator = rate.numerator_hz, .rate_denominator = (uint32_t)rate.denominator,
    };
    phase101_samples[phase101_count++] = snapshot;
    return status == RMEC_OK &&
           (running ? (snapshot.mode == 2U && snapshot.af == 2U &&
                       snapshot.ccer == TIM_CCER_CC2E && (snapshot.cr1 & TIM_CR1_CEN) != 0U &&
                       snapshot.dier == 0U && high_samples > 0U && high_samples < INPUT_SAMPLES)
                    : (snapshot.mode == 1U && snapshot.odr == 0U && snapshot.idr == 0U &&
                       snapshot.ccer == 0U && (snapshot.cr1 & TIM_CR1_CEN) == 0U));
}

void dmmc02_pwm_validation_poll(void)
{
    if (phase101_command != 1U || phase101_done != 0U) {
        return;
    }
    phase101_command = 0U;
    rmec_pwm_t *const pwm = &dmmc02_buzzer_pwm;
    rmec_pwm_rate_t rate = {0};
    const rmec_pwm_config_t initial = {5000U, 0U};
    rmec_status_t status = rmec_pwm_init(pwm, &initial, &rate);
    bool pass = observe(1U, status, rate, false, 0U);
    if (status != RMEC_OK && status != RMEC_ERROR_HARDWARE) {
        phase101_done = 2U;
        return;
    }
    if (pass) {
        const rmec_pwm_config_t configs[] = {{5000U, 2000U}, {2400U, 3000U}, {3300U, 2500U}};
        for (uint32_t i = 0U; pass && i < sizeof configs / sizeof configs[0]; ++i) {
            const uint32_t step = 2U + 5U * i;
            status = rmec_pwm_configure(pwm, &configs[i], &rate);
            pass = observe(step, status, rate, false, 0U);
            if (!pass || (status = rmec_pwm_set_enabled(pwm, true)) != RMEC_OK) {
                pass = false;
                break;
            }
            uint32_t high = 0U;
            for (uint32_t n = 0U; n < INPUT_SAMPLES; ++n) {
                high += (GPIOB->IDR & GPIO_PIN_15) != 0U ? 1U : 0U;
            }
            pass = observe(step + 1U, RMEC_OK, rate, true, high);
            status = rmec_pwm_set_duty(pwm, 1500U);
            rmec_delay_ms(&dmmc02_platform_time, BURST_MS);
            high = 0U;
            for (uint32_t n = 0U; n < INPUT_SAMPLES; ++n) {
                high += (GPIOB->IDR & GPIO_PIN_15) != 0U ? 1U : 0U;
            }
            pass = observe(step + 2U, status, rate, true, high) && pass;
            status = rmec_pwm_set_enabled(pwm, false);
            pass = observe(step + 3U, status, rate, false, 0U) && pass;
            status = rmec_pwm_set_enabled(pwm, false);
            pass = observe(step + 4U, status, rate, false, 0U) && pass;
        }
    }
    status = rmec_pwm_deinit(pwm);
    pass = observe(17U, status, rate, false, 0U) && !__HAL_RCC_TIM12_IS_CLK_ENABLED() && pass;
    if (pass) {
        status = rmec_pwm_init(pwm, &initial, &rate);
        pass = observe(18U, status, rate, false, 0U);
        if (status != RMEC_OK && status != RMEC_ERROR_HARDWARE) {
            phase101_done = 2U;
            return;
        }
        status = rmec_pwm_deinit(pwm);
        pass = observe(19U, status, rate, false, 0U) && !__HAL_RCC_TIM12_IS_CLK_ENABLED() && pass;
    }
    phase101_done = pass ? 1U : 2U;
}
