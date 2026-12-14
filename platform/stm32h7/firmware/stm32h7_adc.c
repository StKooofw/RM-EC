#include "rmec_adc.h"
#include <stdbool.h>
#include "stm32h7xx_hal.h"

enum { ADC_POLL_LIMIT = 100000U };

static bool ready;

static rmec_status_t start_timeout(void)
{
    /* ADC1 and ADC2 share this reset. Start acquired the idle ADC12 group. */
    __HAL_RCC_ADC12_FORCE_RESET();
    (void)RCC->AHB1RSTR;
    __HAL_RCC_ADC12_RELEASE_RESET();
    __HAL_RCC_ADC12_CLK_DISABLE();
    return RMEC_ERROR_TIMEOUT;
}

static rmec_status_t start(void)
{
    if (ready || (RCC->AHB1ENR & RCC_AHB1ENR_ADC12EN)) { return RMEC_ERROR_BUSY; }
    __HAL_RCC_ADC12_CLK_ENABLE();
    ADC12_COMMON->CCR = ADC_CCR_CKMODE;
    ADC1->CR = ADC_CR_ADVREGEN;
    HAL_Delay(1);
    ADC1->CR |= ADC_CR_ADCAL;
    unsigned int remaining = ADC_POLL_LIMIT;
    while ((ADC1->CR & ADC_CR_ADCAL) && --remaining) { }
    if (!remaining) { return start_timeout(); }
    ADC1->CFGR = 2U << ADC_CFGR_RES_Pos; /* 12-bit single conversion. */
    ADC1->SMPR1 = 7U << 12U;
    ADC1->SMPR2 = 7U << 27U;
    ADC1->PCSEL_RES0 = (1U << 4U) | (1U << 19U);
    ADC1->ISR = ADC_ISR_ADRDY;
    ADC1->CR |= ADC_CR_ADEN;
    remaining = ADC_POLL_LIMIT;
    while (!(ADC1->ISR & ADC_ISR_ADRDY) && --remaining) { }
    if (!remaining) { return start_timeout(); }
    ready = true;
    return RMEC_OK;
}

static rmec_status_t read(unsigned int input, uint16_t *raw)
{
    if (input >= 2U || raw == NULL) { return RMEC_ERROR_INVALID_PARAM; }
    if (!ready) { return RMEC_ERROR_NOT_INITIALIZED; }
    if (ADC1->CR & (ADC_CR_ADSTART | ADC_CR_ADSTP)) { return RMEC_ERROR_BUSY; }
    ADC1->ISR = ADC_ISR_EOC | ADC_ISR_OVR | ADC_ISR_EOS;
    ADC1->SQR1 = (input == 0U ? 4U : 19U) << ADC_SQR1_SQ1_Pos;
    ADC1->CR |= ADC_CR_ADSTART;
    for (unsigned int attempts = 0; attempts < ADC_POLL_LIMIT; ++attempts) {
        if (ADC1->ISR & ADC_ISR_EOC) { *raw = (uint16_t)ADC1->DR; return RMEC_OK; }
    }
    if (ADC1->CR & ADC_CR_ADSTART) { ADC1->CR |= ADC_CR_ADSTP; }
    /* Take ownership of another conversion only after the stop completes. */
    for (unsigned int attempts = 0; attempts < ADC_POLL_LIMIT; ++attempts) {
        if ((ADC1->CR & (ADC_CR_ADSTART | ADC_CR_ADSTP)) == 0U) {
            return RMEC_ERROR_TIMEOUT;
        }
    }
    return RMEC_ERROR_HARDWARE;
}

const rmec_adc_port_t stm32h7_adc1 = {start, read, 12U, 2U};
