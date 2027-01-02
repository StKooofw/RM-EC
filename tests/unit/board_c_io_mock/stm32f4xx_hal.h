#ifndef RMEC_TEST_BOARD_C_IO_HAL_H
#define RMEC_TEST_BOARD_C_IO_HAL_H
#include "stm32f4xx.h"

typedef struct { uint32_t Pin, Mode, Pull, Alternate; } GPIO_InitTypeDef;
#define GPIO_MODE_INPUT 0U
#define GPIO_MODE_OUTPUT_PP 1U
#define GPIO_MODE_AF_PP 2U
#define GPIO_NOPULL 0U
#define GPIO_PULLUP 1U
#define GPIO_AF2_TIM5 2U
#define GPIO_AF8_USART6 8U
#define RCC_APB1ENR_TIM5EN (1U << 3)
#define RCC_APB2ENR_USART6EN (1U << 5)
#define RCC_APB2RSTR_USART6RST (1U << 5)
#define USART6_IRQn 71
#define TIM_CR1_CEN 1U
#define TIM_CR1_ARPE (1U << 7)
#define TIM_DIER_UIE 1U
#define TIM_EGR_UG 1U
#define TIM_CCER_CC1E 1U
#define TIM_CCER_CC2E (1U << 4)
#define TIM_CCER_CC3E (1U << 8)
#define TIM_CCMR1_OC1M_Pos 4U
#define TIM_CCMR1_OC1PE (1U << 3)
#define TIM7_IRQn 55
#define USART_SR_TC (1U << 6)
#define USART_SR_TXE (1U << 7)
#define USART_CR1_UE (1U << 13)
#define USART_CR1_TE (1U << 3)
#define __HAL_RCC_GPIOA_CLK_ENABLE() ((void)0)
#define RCC_AHB1ENR_GPIOGEN (1U << 6)
#define __HAL_RCC_GPIOG_CLK_ENABLE() (RCC->AHB1ENR |= RCC_AHB1ENR_GPIOGEN)
#define __HAL_RCC_GPIOG_IS_CLK_ENABLED() ((RCC->AHB1ENR & RCC_AHB1ENR_GPIOGEN) != 0U)
#define POSITION_VAL(mask) test_pin_index(mask)
unsigned int test_pin_index(uint32_t mask);
#define __HAL_RCC_GPIOH_CLK_ENABLE() test_gpio_h_clock_enable()
#define __HAL_RCC_TIM5_CLK_ENABLE() (RCC->APB1ENR |= RCC_APB1ENR_TIM5EN)
#define __HAL_RCC_TIM5_CLK_DISABLE() (RCC->APB1ENR &= ~RCC_APB1ENR_TIM5EN)
#define __HAL_RCC_TIM5_FORCE_RESET() test_tim5_reset()
#define __HAL_RCC_TIM5_RELEASE_RESET() ((void)0)
#define __HAL_RCC_USART6_CLK_ENABLE() (RCC->APB2ENR |= RCC_APB2ENR_USART6EN)
#define __HAL_RCC_USART6_CLK_DISABLE() (RCC->APB2ENR &= ~RCC_APB2ENR_USART6EN)
#define __HAL_RCC_USART6_FORCE_RESET() ((void)0)
#define __HAL_RCC_USART6_RELEASE_RESET() ((void)0)
#define __get_IPSR() 0U
#define __get_PRIMASK() 0U
#define __get_BASEPRI() 0U
#define __get_FAULTMASK() 0U
#define __NOP() ((void)0)
void HAL_GPIO_Init(GPIO_TypeDef *gpio, const GPIO_InitTypeDef *config);
void test_gpio_h_clock_enable(void);
void test_tim5_reset(void);
uint32_t HAL_RCC_GetPCLK1Freq(void);
uint32_t HAL_RCC_GetPCLK2Freq(void);
uint32_t HAL_GetTick(void);
uint32_t NVIC_GetEnableIRQ(int irq);
#endif
