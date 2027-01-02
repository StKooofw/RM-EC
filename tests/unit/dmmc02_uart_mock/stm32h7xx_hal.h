#ifndef RMEC_TEST_STM32H7_UART_HAL_H
#define RMEC_TEST_STM32H7_UART_HAL_H

#include "../dmmc02_mock/stm32h7xx_hal.h"

typedef struct {
    uint32_t CR1, PSC, ARR, EGR, SR, CNT;
} mock_tim5_t;

typedef struct {
    uint32_t CR1, CR2, CR3, BRR, ISR, ICR, RQR, RDR, TDR, PRESC;
} USART_TypeDef;

typedef struct {
    uint32_t configured;
    uint32_t pulled_up;
    uint32_t MODER, AFR[2], OTYPER;
} GPIO_TypeDef;

typedef struct {
    uint32_t Pin, Mode, Pull, Speed, Alternate;
} GPIO_InitTypeDef;

extern USART_TypeDef mock_usart1;
extern uint32_t SystemCoreClock;
extern uint32_t mock_mux;
extern int mock_timer_enabled, mock_uart_enabled;
mock_tim5_t *mock_timer(void);

#define TIM5 (mock_timer())
#define USART1 (&mock_usart1)
#define USART1_IRQn 37
#define TIM5_IRQn 50
#define RCC_APB2RSTR_USART1RST (1U << 4)
#define RCC_APB1LRSTR_TIM5RST (1U << 3)
uint32_t NVIC_GetEnableIRQ(int irq);
#define RCC_D2CFGR_D2PPRE1_2 (1U << 6)
#define RCC_D2CFGR_D2PPRE1_DIV4 (0x5U << RCC_D2CFGR_D2PPRE1_Pos)
#define RCC_USART16910CLKSOURCE_D2PCLK2 0U
#define GPIO_MODE_AF_PP 2U
#define GPIO_NOPULL 0U
#define GPIO_PULLUP 1U
#define GPIO_SPEED_FREQ_LOW 0U
#define USART_CR1_UE (1U << 0)
#define USART_CR1_RE (1U << 2)
#define USART_CR1_TE (1U << 3)
#define USART_CR1_PS (1U << 9)
#define USART_CR1_PCE (1U << 10)
#define USART_CR1_M0 (1U << 12)
#define USART_CR1_M1 (1U << 28)
#define USART_CR1_FIFOEN (1U << 29)
#define USART_CR1_OVER8 (1U << 15)
#define USART_CR3_OVRDIS (1U << 12)
#define USART_CR2_STOP_1 (1U << 13)
#define USART_ISR_PE (1U << 0)
#define USART_ISR_FE (1U << 1)
#define USART_ISR_NE (1U << 2)
#define USART_ISR_ORE (1U << 3)
#define USART_ISR_RXNE_RXFNE (1U << 5)
#define USART_ISR_TC (1U << 6)
#define USART_ISR_TXE_TXFNF (1U << 7)
#define USART_ISR_TEACK (1U << 21)
#define USART_ISR_REACK (1U << 22)
#define USART_ICR_PECF (1U << 0)
#define USART_ICR_FECF (1U << 1)
#define USART_ICR_NECF (1U << 2)
#define USART_ICR_ORECF (1U << 3)
#define USART_RQR_RXFRQ (1U << 3)
#define __HAL_RCC_TIM5_IS_CLK_ENABLED() (mock_timer_enabled != 0)
#define __HAL_RCC_USART1_IS_CLK_ENABLED() (mock_uart_enabled != 0)
#define __HAL_RCC_TIM5_CLK_ENABLE() (mock_timer_enabled = 1)
#define __HAL_RCC_TIM5_CLK_DISABLE() (mock_timer_enabled = 0)
#define __HAL_RCC_USART1_CLK_ENABLE() (mock_uart_enabled = 1)
#define __HAL_RCC_USART1_CLK_DISABLE() (mock_uart_enabled = 0)
#define __HAL_RCC_TIM5_FORCE_RESET() ((void)0)
#define __HAL_RCC_TIM5_RELEASE_RESET() ((void)0)
#define __HAL_RCC_USART1_FORCE_RESET() ((void)0)
#define __HAL_RCC_USART1_RELEASE_RESET() ((void)0)
#define __HAL_RCC_GET_USART1_SOURCE() (mock_mux)
#define __HAL_RCC_USART1_CONFIG(source) (mock_mux = (source))
extern uint32_t mock_gpio_enabled;
#define __HAL_RCC_GPIOA_CLK_ENABLE() (mock_gpio_enabled = 1U)
#define __HAL_RCC_GPIOA_IS_CLK_ENABLED() (mock_gpio_enabled != 0U)
#define POSITION_VAL(mask) test_pin_index(mask)
unsigned int test_pin_index(uint32_t mask);

uint32_t HAL_RCC_GetPCLK2Freq(void);
void HAL_GPIO_Init(GPIO_TypeDef *port, const GPIO_InitTypeDef *pins);
void HAL_GPIO_DeInit(GPIO_TypeDef *port, uint32_t pins);

#endif
