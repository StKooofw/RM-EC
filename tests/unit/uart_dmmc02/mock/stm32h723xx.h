#ifndef RMEC_UART_DMMC02_MOCK_STM32H723XX_H
#define RMEC_UART_DMMC02_MOCK_STM32H723XX_H

#include <stdint.h>

typedef struct {
    volatile uint32_t CR1;
    volatile uint32_t CR2;
    volatile uint32_t CR3;
    volatile uint32_t BRR;
    volatile uint32_t GTPR;
    volatile uint32_t RTOR;
    volatile uint32_t RQR;
    volatile uint32_t ISR;
    volatile uint32_t ICR;
    volatile uint32_t RDR;
    volatile uint32_t TDR;
    volatile uint32_t PRESC;
} USART_TypeDef;
typedef struct {
    volatile uint32_t MODER;
    volatile uint32_t OTYPER;
    volatile uint32_t OSPEEDR;
    volatile uint32_t PUPDR;
    volatile uint32_t IDR;
    volatile uint32_t ODR;
    volatile uint32_t BSRR;
    volatile uint32_t LCKR;
    volatile uint32_t AFR[2];
} GPIO_TypeDef;
typedef struct {
    volatile uint32_t AHB4ENR;
    volatile uint32_t APB1LENR;
    volatile uint32_t APB1HENR;
    volatile uint32_t APB1LRSTR;
    volatile uint32_t APB2ENR;
    volatile uint32_t APB2RSTR;
    volatile uint32_t D2CCIP2R;
    volatile uint32_t D2CFGR;
} RCC_TypeDef;
typedef struct { volatile uint32_t CR1, DIER; } TIM_TypeDef;

extern USART_TypeDef mock_uart5;
extern USART_TypeDef mock_usart1;
extern GPIO_TypeDef mock_gpiod;
extern GPIO_TypeDef mock_gpioa;
extern RCC_TypeDef mock_rcc;
extern TIM_TypeDef mock_tim23;

uint32_t uart_dmmc02_read_reg(volatile uint32_t *reg);
#define READ_REG(reg) uart_dmmc02_read_reg(&(reg))

#define UART5 (&mock_uart5)
#define USART1 (&mock_usart1)
#define GPIOD (&mock_gpiod)
#define GPIOA (&mock_gpioa)
#define RCC (&mock_rcc)
#define TIM23 (&mock_tim23)

typedef enum {
    USART1_IRQn = 37,
    UART5_IRQn = 53,
    TIM23_IRQn = 161,
} IRQn_Type;

#define RCC_AHB4ENR_GPIODEN (1U << 3)
#define RCC_AHB4ENR_GPIOAEN (1U << 0)
#define RCC_APB1LENR_UART5EN (1U << 20)
#define RCC_APB1HENR_TIM23EN (1U << 24)
#define RCC_APB1LRSTR_UART5RST (1U << 20)
#define RCC_APB1LENR_USART2EN (1U << 17)
#define RCC_APB1LRSTR_USART2RST (1U << 17)
#define RCC_APB2ENR_USART1EN (1U << 4)
#define RCC_APB2RSTR_USART1RST (1U << 4)
#define RCC_D2CFGR_D2PPRE1 (7U << 4)
#define RCC_D2CFGR_D2PPRE2 (7U << 8)
#define RCC_D2CCIP2R_USART28SEL (7U << 0)
#define RCC_D2CCIP2R_USART16910SEL (7U << 3)
#define TIM_CR1_CEN (1U << 0)
#define TIM_DIER_UIE (1U << 0)

#define USART_ISR_PE (1U << 0)
#define USART_ISR_FE (1U << 1)
#define USART_ISR_NE (1U << 2)
#define USART_ISR_ORE (1U << 3)
#define USART_ISR_IDLE (1U << 4)
#define USART_ISR_RXNE_RXFNE (1U << 5)
#define USART_ISR_REACK (1U << 22)
#define USART_ICR_PECF (1U << 0)
#define USART_ICR_FECF (1U << 1)
#define USART_ICR_NECF (1U << 2)
#define USART_ICR_ORECF (1U << 3)
#define USART_ICR_IDLECF (1U << 4)
#define USART_RQR_RXFRQ (1U << 3)
#define USART_CR1_UE (1U << 0)
#define USART_CR1_RE (1U << 2)
#define USART_CR1_M0 (1U << 12)
#define USART_CR1_M1 (1U << 28)
#define USART_CR1_PS (1U << 9)
#define USART_CR1_FIFOEN (1U << 29)
#define USART_CR1_OVER8 (1U << 15)
#define USART_CR1_PCE (1U << 10)
#define USART_CR1_RXNEIE_RXFNEIE (1U << 5)
#define USART_CR1_IDLEIE (1U << 4)
#define USART_CR1_TE (1U << 3)
#define USART_CR1_TCIE (1U << 6)
#define USART_CR1_TXEIE_TXFNFIE (1U << 7)
#define USART_CR1_CMIE (1U << 14)
#define USART_CR1_RTOIE (1U << 26)
#define USART_CR1_EOBIE (1U << 27)
#define USART_CR1_TXFEIE (1U << 30)
#define USART_CR1_RXFFIE (1U << 31)
#define USART_ISR_TC (1U << 6)
#define USART_ISR_TXE_TXFNF (1U << 7)
#define USART_CR3_RXFTIE (1U << 28)
#define USART_CR3_RXFTCFG_1 (1U << 26)
#define USART_CR3_DMAR (1U << 6)
#define USART_CR3_DMAT (1U << 7)
#define USART_CR1_PEIE (1U << 8)
#define USART_CR2_STOP_1 (2U << 12)
#define USART_CR2_STOP (3U << 12)
#define USART_CR2_MSBFIRST (1U << 19)
#define USART_CR3_OVRDIS (1U << 12)
#define USART_CR3_EIE (1U << 0)

#endif
