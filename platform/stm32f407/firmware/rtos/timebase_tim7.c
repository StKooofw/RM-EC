#include "stm32f4xx_hal.h"

#include "board_c_rtos.h"

/* RM0090 APB1 timer clock doubles when PPRE1 divides HCLK. TIM7 has no board pins. */
HAL_StatusTypeDef HAL_InitTick(uint32_t priority)
{
    uint32_t hz = HAL_RCC_GetPCLK1Freq();
    if ((RCC->CFGR & RCC_CFGR_PPRE1) != 0U) {
        hz *= 2U;
    }
    if (priority >= (1U << __NVIC_PRIO_BITS) || hz < 1000000U || hz % 1000000U) {
        return HAL_ERROR;
    }
    __HAL_RCC_TIM7_CLK_ENABLE();
    TIM7->CR1 = 0;
    TIM7->DIER = 0;
    TIM7->PSC = hz / 1000000U - 1U;
    TIM7->ARR = 999U;
    TIM7->EGR = TIM_EGR_UG;
    TIM7->SR = 0;
    HAL_NVIC_ClearPendingIRQ(TIM7_IRQn);
    HAL_NVIC_SetPriority(TIM7_IRQn, priority, 0U);
    HAL_NVIC_EnableIRQ(TIM7_IRQn);
    TIM7->DIER = TIM_DIER_UIE;
    TIM7->CR1 = TIM_CR1_CEN;
    return HAL_OK;
}

void HAL_SuspendTick(void)
{
    TIM7->DIER = 0U;
}

void HAL_ResumeTick(void)
{
    TIM7->SR = 0U;
    TIM7->DIER = TIM_DIER_UIE;
}

void TIM7_IRQHandler(void)
{
    if ((TIM7->SR & TIM_SR_UIF) != 0U && (TIM7->DIER & TIM_DIER_UIE) != 0U) {
        TIM7->SR = 0U;
        HAL_IncTick();
#ifdef RMEC_INFRA_BENCH
        extern void rmec_infra_tick_irq(void);
        rmec_infra_tick_irq();
#endif
    }
    board_c_rtos_tick_probe();
}
