#include "dmmc02_platform.h"

#include "dmmc02_context.h"
#include "stm32h7xx_hal.h"

static volatile uint32_t rmec_clock_hz;

const rmec_time_source_t dmmc02_platform_time = {
    .now_ms = HAL_GetTick,
    .delay_ms = dmmc02_delay_ms,
};

/* Called by newlib's __libc_init_array with -nostartfiles. */
void _init(void)
{
}

#ifndef RMEC_DMMC02_RTOS
void SysTick_Handler(void)
{
    HAL_IncTick();
}
#endif

rmec_status_t dmmc02_platform_init(void)
{
    if (HAL_Init() != HAL_OK) {
        return RMEC_ERROR_HARDWARE;
    }

    /* Keep the HSI/div1 reset clock selected by the ST startup. */
    SystemCoreClockUpdate();
    rmec_clock_hz = SystemCoreClock;
    if ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_HSI || SystemCoreClock != HSI_VALUE) {
        return RMEC_ERROR_HARDWARE;
    }
    return RMEC_OK;
}

rmec_status_t dmmc02_platform_key_init(void)
{
    GPIO_InitTypeDef key = {
        .Pin = GPIO_PIN_15,
        .Mode = GPIO_MODE_INPUT,
        .Pull = GPIO_NOPULL,
    };

    __HAL_RCC_GPIOA_CLK_ENABLE();
    HAL_GPIO_Init(GPIOA, &key);
    return RMEC_OK;
}

bool dmmc02_platform_key_is_high(void)
{
    return HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_15) == GPIO_PIN_SET;
}

_Noreturn void dmmc02_platform_stop(void)
{
    /* Preserve lifecycle and error records in RAM for fault inspection. */
    __disable_irq();
    __builtin_trap();
}
