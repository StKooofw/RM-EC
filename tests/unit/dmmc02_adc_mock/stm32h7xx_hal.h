#ifndef RMEC_H723_ADC_MOCK_HAL_H
#define RMEC_H723_ADC_MOCK_HAL_H

#include <stdint.h>

typedef struct {
    uint32_t ISR, CR, CFGR, SMPR1, SMPR2, PCSEL_RES0, SQR1, DR;
} ADC_TypeDef;

typedef struct { uint32_t AHB1ENR, AHB1RSTR; } mock_rcc_t;
typedef struct { uint32_t CCR; } mock_adc_common_t;
typedef struct { uint32_t configured; } GPIO_TypeDef;
typedef struct { uint32_t Pin, Mode, Pull; } GPIO_InitTypeDef;
extern mock_rcc_t mock_rcc;
extern mock_adc_common_t mock_adc_common;
extern GPIO_TypeDef mock_gpioa, mock_gpioc;

#define RCC (&mock_rcc)
#define ADC12_COMMON (&mock_adc_common)
#define ADC1 mock_adc1()
#define GPIOA (&mock_gpioa)
#define GPIOC (&mock_gpioc)
#define GPIO_PIN_4 (1U << 4)
#define GPIO_PIN_5 (1U << 5)
#define GPIO_MODE_ANALOG 3U
#define GPIO_NOPULL 0U
#define __HAL_RCC_GPIOA_CLK_ENABLE() ((void)0)
#define __HAL_RCC_GPIOC_CLK_ENABLE() ((void)0)

#define RCC_AHB1ENR_ADC12EN (1U << 5)
#define RCC_AHB1RSTR_ADC12RST (1U << 5)
#define ADC_CR_ADEN (1U << 0)
#define ADC_CR_ADSTART (1U << 2)
#define ADC_CR_ADSTP (1U << 4)
#define ADC_CR_ADVREGEN (1U << 28)
#define ADC_CR_ADCAL (1U << 31)
#define ADC_CCR_CKMODE (3U << 16)
#define ADC_CFGR_RES_Pos 2U
#define ADC_ISR_ADRDY (1U << 0)
#define ADC_ISR_EOC (1U << 2)
#define ADC_ISR_EOS (1U << 3)
#define ADC_ISR_OVR (1U << 4)
#define ADC_SQR1_SQ1_Pos 6U

#define __HAL_RCC_ADC12_CLK_ENABLE() mock_adc_clock_enable()
#define __HAL_RCC_ADC12_CLK_DISABLE() mock_adc_clock_disable()
#define __HAL_RCC_ADC12_FORCE_RESET() mock_adc_force_reset()
#define __HAL_RCC_ADC12_RELEASE_RESET() mock_adc_release_reset()

ADC_TypeDef *mock_adc1(void);
void mock_adc_clock_enable(void);
void mock_adc_clock_disable(void);
void mock_adc_force_reset(void);
void mock_adc_release_reset(void);
void HAL_Delay(uint32_t ms);
void HAL_GPIO_Init(GPIO_TypeDef *port, const GPIO_InitTypeDef *pins);

#endif
