#include "rmec_adc.h"
#include "stm32f4xx_hal.h"

void stm32f407_adc_start(void)
{
    __HAL_RCC_ADC1_CLK_ENABLE();
    __HAL_RCC_ADC3_CLK_ENABLE();
    ADC->CCR = ADC_CCR_ADCPRE_0 | ADC_CCR_TSVREFE;
    ADC1->SMPR1 = (7U << 18U) | (7U << 21U);
    ADC3->SMPR2 = 7U << 24U;
    ADC1->CR2 = ADC_CR2_ADON;
    ADC3->CR2 = ADC_CR2_ADON;
    HAL_Delay(1);
}

rmec_status_t stm32f407_adc_read(ADC_TypeDef *adc, unsigned int channel, uint16_t *raw)
{
    if ((adc->CR2 & ADC_CR2_ADON) == 0U) {
        adc->CR2 = ADC_CR2_ADON;
        HAL_Delay(1);
    }
    adc->SR = 0;
    adc->SQR3 = channel;
    adc->CR2 |= ADC_CR2_SWSTART;
    for (unsigned int attempts = 0; attempts < 100000U; ++attempts) {
        if (adc->SR & ADC_SR_EOC) {
            *raw = (uint16_t)adc->DR;
            return RMEC_OK;
        }
    }
    /* Clearing ADON stops this instance without resetting the shared ADC block. */
    adc->CR2 = 0U;
    (void)adc->CR2;
    adc->SR = 0U;
    return RMEC_ERROR_TIMEOUT;
}
