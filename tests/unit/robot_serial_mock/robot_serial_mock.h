#ifndef RMEC_TEST_ROBOT_SERIAL_HAL_H
#define RMEC_TEST_ROBOT_SERIAL_HAL_H
#include <stdint.h>

typedef struct { uint32_t CR1, CR2, CR3, BRR, SR, DR, ISR, RDR, ICR; } USART_TypeDef;
typedef struct { uint32_t pin, alternate; } GPIO_TypeDef;
typedef struct { uint32_t Pin, Mode, Alternate; } GPIO_InitTypeDef;
typedef enum { USART3_IRQn, USART6_IRQn, UART5_IRQn, USART1_IRQn } IRQn_Type;
extern USART_TypeDef mock_uart[4];
extern GPIO_TypeDef mock_gpio[4];
extern unsigned int mock_clocks;
#define USART3 (&mock_uart[0])
#define USART6 (&mock_uart[1])
#define UART5  (&mock_uart[2])
#define USART1 (&mock_uart[3])
#define GPIOC (&mock_gpio[0])
#define GPIOG (&mock_gpio[1])
#define GPIOD (&mock_gpio[2])
#define GPIOA (&mock_gpio[3])
#define GPIO_PIN_2 (1U << 2)
#define GPIO_PIN_9 (1U << 9)
#define GPIO_PIN_10 (1U << 10)
#define GPIO_PIN_11 (1U << 11)
#define GPIO_MODE_AF_PP 2U
#define __HAL_RCC_GPIOC_CLK_ENABLE()  (mock_clocks |= 1U << 0)
#define __HAL_RCC_GPIOG_CLK_ENABLE()  (mock_clocks |= 1U << 1)
#define __HAL_RCC_USART3_CLK_ENABLE() (mock_clocks |= 1U << 2)
#define __HAL_RCC_USART6_CLK_ENABLE() (mock_clocks |= 1U << 3)
#define __HAL_RCC_GPIOD_CLK_ENABLE()  (mock_clocks |= 1U << 4)
#define __HAL_RCC_GPIOA_CLK_ENABLE()  (mock_clocks |= 1U << 5)
#define __HAL_RCC_UART5_CLK_ENABLE()  (mock_clocks |= 1U << 6)
#define __HAL_RCC_USART1_CLK_ENABLE() (mock_clocks |= 1U << 7)
#define USART_SR_PE (1U << 0)
#define USART_SR_FE (1U << 1)
#define USART_SR_NE (1U << 2)
#define USART_SR_ORE (1U << 3)
#define USART_SR_IDLE (1U << 4)
#define USART_SR_RXNE (1U << 5)
#define USART_ISR_PE USART_SR_PE
#define USART_ISR_FE USART_SR_FE
#define USART_ISR_NE USART_SR_NE
#define USART_ISR_ORE USART_SR_ORE
#define USART_ISR_IDLE USART_SR_IDLE
#define USART_ISR_RXNE_RXFNE USART_SR_RXNE
#define USART_CR1_RE (1U << 2)
#define USART_CR1_IDLEIE (1U << 4)
#define USART_CR1_RXNEIE (1U << 5)
#define USART_CR1_RXNEIE_RXFNEIE USART_CR1_RXNEIE
#define USART_CR1_PEIE (1U << 8)
#define USART_CR2_STOP (3U << 12)
#define USART_CR3_EIE 1U
#define USART_CR1_M1 (1U << 28)
#define USART_CR1_PS (1U << 9)
#define USART_CR1_OVER8 (1U << 15)
#define USART_CR1_PCE (1U << 10)
#define USART_CR1_M (1U << 12)
#define USART_CR1_M0 USART_CR1_M
#define USART_CR2_STOP_1 (2U << 12)
uint32_t HAL_RCC_GetPCLK1Freq(void);
uint32_t HAL_RCC_GetPCLK2Freq(void);
uint32_t HAL_GetTick(void);
void HAL_GPIO_Init(GPIO_TypeDef *gpio, const GPIO_InitTypeDef *settings);
void HAL_NVIC_SetPriority(IRQn_Type irq, uint32_t priority, uint32_t subpriority);
void HAL_NVIC_EnableIRQ(IRQn_Type irq);
#define __get_PRIMASK() 0U
#define __disable_irq() ((void)0)
#define __set_PRIMASK(value) ((void)(value))
#endif
