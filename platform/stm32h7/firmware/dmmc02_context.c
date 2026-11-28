#include "dmmc02_context.h"

#include "dmmc02_platform.h"
#include "rmec_error_lock.h"
#include "stm32h7xx_hal.h"

#ifdef RMEC_DMMC02_RTOS
#include "FreeRTOS.h"
#include "task.h"

_Static_assert(configTICK_RATE_HZ == 1000U && sizeof(TickType_t) == sizeof(uint32_t),
               "DM-MC02 delay requires a 32-bit 1 kHz tick");
#endif

bool rmec_error_lock_enter(uint32_t *previous_state)
{
    if (__get_IPSR() != 0U) {
        return false;
    }
    *previous_state = __get_PRIMASK();
    __disable_irq();
    return true;
}

void rmec_error_lock_leave(uint32_t previous_state)
{
    __set_PRIMASK(previous_state);
}

void dmmc02_delay_ms(uint32_t duration_ms)
{
    if (duration_ms == 0U) {
        return;
    }
    if (duration_ms == UINT32_MAX || __get_IPSR() != 0U || __get_PRIMASK() != 0U ||
        __get_BASEPRI() != 0U || __get_FAULTMASK() != 0U) {
        dmmc02_platform_stop();
    }
#ifdef RMEC_DMMC02_RTOS
    if (xTaskGetSchedulerState() != taskSCHEDULER_RUNNING) {
        dmmc02_platform_stop();
    }
#endif
    /* Both modes require their respective SysTick interrupt to be enabled. */
    const uint32_t tick_enable = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk;
    if ((SysTick->CTRL & tick_enable) != tick_enable) {
        dmmc02_platform_stop();
    }
#ifdef RMEC_DMMC02_RTOS
    /* One extra tick covers the partial tick before the first decrement. */
    vTaskDelay((TickType_t)(duration_ms + 1U));
#else
    HAL_Delay(duration_ms);
#endif
}
