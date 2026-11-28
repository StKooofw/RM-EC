#include <stdbool.h>

#include "stm32h7xx_hal.h"

enum {
    TIM23_COUNTER_HZ = 1000000U,
    HAL_TICK_HZ = 1000U,
};

static uint32_t tim23_input_hz(void)
{
    const uint32_t apb1 = (RCC->D2CFGR & RCC_D2CFGR_D2PPRE1) >> RCC_D2CFGR_D2PPRE1_Pos;
    const uint32_t pclk1 = HAL_RCC_GetPCLK1Freq();

    /* RM0468 timer clock selection, using the encoded APB1 divider. */
    const bool timpre = (RCC->CFGR & RCC_CFGR_TIMPRE) != 0U;
    const uint32_t hclk_divider_limit = timpre ? 5U : 4U;
    return apb1 <= hclk_divider_limit ? HAL_RCC_GetHCLKFreq() : (timpre ? 4U : 2U) * pclk1;
}

HAL_StatusTypeDef HAL_InitTick(uint32_t priority)
{
    const uint32_t timer_hz = tim23_input_hz();
    const uint32_t divider = timer_hz / TIM23_COUNTER_HZ;
    if (priority >= (1UL << __NVIC_PRIO_BITS) || uwTickFreq != HAL_TICK_FREQ_1KHZ ||
        timer_hz % TIM23_COUNTER_HZ != 0U || divider == 0U || divider > UINT16_MAX + 1UL) {
        return HAL_ERROR;
    }

    HAL_NVIC_DisableIRQ(TIM23_IRQn);
    __HAL_RCC_TIM23_CLK_ENABLE();
    const bool tick_enabled =
        (TIM23->CR1 & TIM_CR1_CEN) == 0U || (TIM23->DIER & TIM_DIER_UIE) != 0U;
    TIM23->DIER = 0U;
    TIM23->CR1 = TIM_CR1_URS;
    TIM23->PSC = divider - 1U;
    TIM23->ARR = TIM23_COUNTER_HZ / HAL_TICK_HZ - 1U;
    TIM23->EGR = TIM_EGR_UG;
    TIM23->SR = 0U;
    HAL_NVIC_ClearPendingIRQ(TIM23_IRQn);
    HAL_NVIC_SetPriority(TIM23_IRQn, priority, 0U);
    uwTickPrio = priority;
    TIM23->CR1 = TIM_CR1_URS | TIM_CR1_CEN;
    if (tick_enabled) {
        HAL_ResumeTick();
    }
    HAL_NVIC_EnableIRQ(TIM23_IRQn);
    return HAL_OK;
}

void HAL_SuspendTick(void)
{
    TIM23->DIER = 0U;
}

void HAL_ResumeTick(void)
{
    TIM23->SR = 0U;
    HAL_NVIC_ClearPendingIRQ(TIM23_IRQn);
    TIM23->DIER = TIM_DIER_UIE;
}

void TIM23_IRQHandler(void)
{
    if ((TIM23->SR & TIM_SR_UIF) != 0U && (TIM23->DIER & TIM_DIER_UIE) != 0U) {
        TIM23->SR = 0U;
        HAL_IncTick();
#ifdef RMEC_INFRA_BENCH
        extern void rmec_infra_tick_irq(void);
        rmec_infra_tick_irq();
#endif
    }
}
