#ifndef RMEC_BOARD_C_ADC_MOCK_H
#define RMEC_BOARD_C_ADC_MOCK_H
#include <stdint.h>
typedef struct { uint32_t SR, CR2, SQR3, DR, SMPR1, SMPR2; } ADC_TypeDef;
typedef struct { uint32_t CCR; } ADC_Common_TypeDef;
extern ADC_TypeDef adc1, adc3;
extern ADC_Common_TypeDef adc_common;
#define ADC1 (&adc1)
#define ADC3 (&adc3)
#define ADC (&adc_common)
#define ADC_CCR_ADCPRE_0 (1U << 16U)
#define ADC_CCR_TSVREFE (1U << 23U)
#define ADC_CR2_ADON 1U
#define ADC_CR2_SWSTART (1U << 30U)
#define ADC_SR_EOC 2U
#define __HAL_RCC_ADC1_CLK_ENABLE() ((void)0)
#define __HAL_RCC_ADC3_CLK_ENABLE() ((void)0)
void HAL_Delay(uint32_t ms);
#endif
