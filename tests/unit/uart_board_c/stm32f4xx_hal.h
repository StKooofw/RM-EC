#ifndef UART_BOARD_C_TEST_HAL_H
#define UART_BOARD_C_TEST_HAL_H

#include <stdint.h>

typedef enum { USART3_IRQn = 39, TIM7_IRQn = 55, USART6_IRQn = 71 } IRQn_Type;
typedef struct { volatile uint32_t SR, DR, BRR, CR1, CR2, CR3; } USART_TypeDef;
typedef struct { volatile uint32_t MODER, PUPDR, AFR[2]; } GPIO_TypeDef;
typedef struct { volatile uint32_t AHB1ENR, APB1ENR, APB2ENR, APB1RSTR, APB2RSTR; } RCC_TypeDef;
typedef struct { volatile uint32_t CR1, DIER; } TIM_TypeDef;

extern USART_TypeDef usart3, usart6;
extern GPIO_TypeDef gpioc, gpiog;
extern RCC_TypeDef rcc;
extern TIM_TypeDef tim7;
#define USART3 (&usart3)
#define USART6 (&usart6)
#define GPIOC (&gpioc)
#define GPIOG (&gpiog)
#define RCC (&rcc)
#define TIM7 (&tim7)

#define RCC_AHB1ENR_GPIOCEN (1U << 2)
#define RCC_AHB1ENR_GPIOGEN (1U << 6)
#define RCC_APB1ENR_USART3EN (1U << 18)
#define RCC_APB1RSTR_USART3RST (1U << 18)
#define RCC_APB1ENR_TIM7EN (1U << 5)
#define RCC_APB2ENR_USART6EN (1U << 5)
#define RCC_APB2RSTR_USART6RST (1U << 5)
#define TIM_CR1_CEN (1U << 0)
#define TIM_DIER_UIE (1U << 0)

#define USART_SR_PE (1U << 0)
#define USART_SR_FE (1U << 1)
#define USART_SR_NE (1U << 2)
#define USART_SR_ORE (1U << 3)
#define USART_SR_IDLE (1U << 4)
#define USART_SR_RXNE (1U << 5)
#define USART_SR_TC (1U << 6)
#define USART_SR_TXE (1U << 7)
#define USART_CR1_RE (1U << 2)
#define USART_CR1_TE (1U << 3)
#define USART_CR1_IDLEIE (1U << 4)
#define USART_CR1_RXNEIE (1U << 5)
#define USART_CR1_TCIE (1U << 6)
#define USART_CR1_TXEIE (1U << 7)
#define USART_CR2_LBDIE (1U << 6)
#define USART_CR3_DMAR (1U << 6)
#define USART_CR3_DMAT (1U << 7)
#define USART_CR3_CTSIE (1U << 10)
#define USART_CR1_PEIE (1U << 8)
#define USART_CR1_PS (1U << 9)
#define USART_CR1_OVER8 (1U << 15)
#define USART_CR1_PCE (1U << 10)
#define USART_CR1_M (1U << 12)
#define USART_CR1_UE (1U << 13)
#define USART_CR2_STOP (3U << 12)
#define USART_CR3_EIE (1U << 0)

uint32_t mock_read_sr(USART_TypeDef *usart);
uint32_t mock_read_dr(USART_TypeDef *usart);
#define RMEC_F407_UART_READ_SR(usart) mock_read_sr(usart)
#define RMEC_F407_UART_READ_DR(usart) mock_read_dr(usart)

uint32_t HAL_RCC_GetPCLK1Freq(void);
uint32_t HAL_RCC_GetPCLK2Freq(void);
uint32_t HAL_GetTick(void);
void HAL_Delay(uint32_t ms);
void HAL_SuspendTick(void);
void HAL_ResumeTick(void);
uint32_t NVIC_GetEnableIRQ(IRQn_Type irq);
void NVIC_EnableIRQ(IRQn_Type irq);
void NVIC_DisableIRQ(IRQn_Type irq);
void NVIC_ClearPendingIRQ(IRQn_Type irq);
void NVIC_SetPendingIRQ(IRQn_Type irq);
void HAL_NVIC_SetPriority(IRQn_Type irq, uint32_t preempt, uint32_t sub);
uint32_t __get_IPSR(void);
uint32_t __get_PRIMASK(void);
uint32_t __get_BASEPRI(void);
uint32_t __get_FAULTMASK(void);
void __disable_irq(void);
void __DMB(void);
void __NOP(void);
void __set_PRIMASK(uint32_t mask);

#endif
