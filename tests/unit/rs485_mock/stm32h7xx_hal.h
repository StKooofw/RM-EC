#ifndef RMEC_MOCK_H
#define RMEC_MOCK_H
#include <stdint.h>
typedef struct { uint32_t APB1LENR, D2CCIP2R; } mock_rcc_t;
typedef struct { uint32_t BRR, CR2, PRESC, CR3, CR1, ISR, RDR, ICR, TDR; } mock_uart_t;
extern mock_rcc_t mock_rcc;
extern mock_uart_t mock_uart;
#define RCC (&mock_rcc)
#define USART2 mock_usart2()
#define RCC_APB1LENR_USART2EN 1U
#define RCC_D2CCIP2R_USART28SEL 7U
#define USART_CR3_DEM 1U
#define USART_CR3_DEP 2U
#define USART_CR1_UE 1U
#define USART_CR1_RE 2U
#define USART_CR1_TE 4U
#define USART_ISR_ORE 1U
#define USART_ISR_FE 2U
#define USART_ISR_NE 4U
#define USART_ISR_PE 8U
#define USART_ISR_RXNE_RXFNE 16U
#define USART_ISR_TXE_TXFNF 32U
#define USART_ISR_TC 64U
#define USART_ISR_TEACK (1U << 21U)
#define USART_ISR_REACK (1U << 22U)
static inline mock_uart_t *mock_usart2(void)
{
    mock_uart.ISR &= ~(USART_ISR_REACK | USART_ISR_TEACK);
    if (mock_uart.CR1 & USART_CR1_UE) {
        if (mock_uart.CR1 & USART_CR1_RE) { mock_uart.ISR |= USART_ISR_REACK; }
        if (mock_uart.CR1 & USART_CR1_TE) { mock_uart.ISR |= USART_ISR_TEACK; }
    }
    return &mock_uart;
}
#define USART_ICR_ORECF 1U
#define USART_ICR_FECF 2U
#define USART_ICR_NECF 4U
#define USART_ICR_PECF 8U
#define __HAL_RCC_USART2_CLK_ENABLE() (mock_rcc.APB1LENR = 1)
#define __HAL_RCC_USART2_CLK_DISABLE() (mock_rcc.APB1LENR = 0)
#define __HAL_RCC_USART2_FORCE_RESET() ((void)0)
#define __HAL_RCC_USART2_RELEASE_RESET() ((void)0)
uint32_t HAL_GetTick(void);
uint32_t HAL_RCC_GetPCLK1Freq(void);
#endif
