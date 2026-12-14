#include "rmec_adc.h"
#include "stm32f4xx_hal.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "line %d: %s\n", __LINE__, #condition); exit(EXIT_FAILURE); \
} } while (0)

ADC_TypeDef adc1, adc3;
ADC_Common_TypeDef adc_common;
static unsigned int delays;

void stm32f407_adc_start(void);
rmec_status_t stm32f407_adc_read(ADC_TypeDef *, unsigned int, uint16_t *);

void HAL_Delay(uint32_t ms)
{
    CHECK(ms == 1U);
    ++delays;
    CHECK((ADC3->CR2 & ADC_CR2_ADON) != 0U);
    CHECK((ADC3->CR2 & ADC_CR2_SWSTART) == 0U);
}

int main(void)
{
    stm32f407_adc_start();
    CHECK(delays == 1U);
    ADC1->SQR3 = 17U;
    ADC1->SR = ADC_SR_EOC;
    ADC1->DR = 1234U;
    uint16_t raw = 4567U;
    CHECK(stm32f407_adc_read(ADC3, 8U, &raw) == RMEC_ERROR_TIMEOUT);
    CHECK(raw == 4567U && ADC3->CR2 == 0U && ADC3->SR == 0U);
    CHECK(delays == 1U);
    CHECK(ADC1->CR2 == ADC_CR2_ADON && ADC1->SQR3 == 17U && ADC1->SR == ADC_SR_EOC);
    CHECK(ADC->CCR == (ADC_CCR_ADCPRE_0 | ADC_CCR_TSVREFE));

    /* The next request powers up only ADC3 and discards a stale completion. */
    ADC3->DR = 2345U;
    ADC3->SR = ADC_SR_EOC;
    CHECK(stm32f407_adc_read(ADC3, 8U, &raw) == RMEC_ERROR_TIMEOUT);
    CHECK(delays == 2U && raw == 4567U && ADC3->CR2 == 0U && ADC3->SR == 0U);
    CHECK(ADC1->CR2 == ADC_CR2_ADON && ADC1->SQR3 == 17U && ADC1->SR == ADC_SR_EOC);
    CHECK(ADC3->SMPR2 == (7U << 24U));
    return EXIT_SUCCESS;
}
