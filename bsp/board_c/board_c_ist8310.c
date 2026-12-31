#include "board_c_diagnostics.h"
#include "stm32f407_diagnostics.h"
#include "stm32f4xx_hal.h"

enum { IST_RESET = 6U };

void board_c_ist8310_reset(const rmec_time_source_t *time)
{
    __HAL_RCC_GPIOG_CLK_ENABLE();
    stm32f407_output(GPIOG, IST_RESET, false);
    rmec_delay_ms(time, 50U);
    stm32f407_output(GPIOG, IST_RESET, true);
    rmec_delay_ms(time, 50U);
}
