#include "rmec_adc.h"
#include "stm32f4xx_hal.h"
#include <stdbool.h>

void stm32f407_adc_start(void);
rmec_status_t stm32f407_adc_read(ADC_TypeDef *, unsigned int, uint16_t *);
static bool ready;
static rmec_status_t start(void)
{
    if (ready || (RCC->APB2ENR & (RCC_APB2ENR_ADC1EN | RCC_APB2ENR_ADC2EN |
                                 RCC_APB2ENR_ADC3EN)) != 0U) {
        return RMEC_ERROR_BUSY;
    }
    __HAL_RCC_GPIOF_CLK_ENABLE();
    GPIOF->MODER |= 3U << 20U;
    GPIOF->PUPDR &= ~(3U << 20U);
    stm32f407_adc_start();
    ready = true;
    return RMEC_OK;
}
static rmec_status_t read(unsigned int input, uint16_t *raw)
{
    if (input >= 3U || !raw) { return RMEC_ERROR_INVALID_PARAM; }
    if (!ready) { return RMEC_ERROR_NOT_INITIALIZED; }
    static const unsigned int channels[] = {8, 16, 17};
    return stm32f407_adc_read(input == 0U ? ADC3 : ADC1, channels[input], raw);
}
const rmec_adc_port_t rmec_board_adc = {.start = start, .read = read, .resolution_bits = 12, .input_count = 3};
