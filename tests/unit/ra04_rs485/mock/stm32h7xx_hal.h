#ifndef RA04_RS485_HAL_MOCK_H
#define RA04_RS485_HAL_MOCK_H

#include <stdint.h>

typedef struct {
    uint32_t APB1LENR, D2CCIP2R, APB1LRSTR, AHB4ENR;
} RCC_TypeDef;
typedef struct {
    volatile uint32_t BRR, CR2, PRESC, CR1, CR3, ISR, RDR, ICR, RQR, TDR;
} USART_TypeDef;
typedef struct {
    uint32_t MODER, OTYPER, ODR, IDR, AFR[2];
} GPIO_TypeDef;
typedef struct { uint32_t Pin, Mode, Alternate; } GPIO_InitTypeDef;
typedef enum { GPIO_PIN_RESET, GPIO_PIN_SET } GPIO_PinState;

extern RCC_TypeDef mock_rcc;
extern GPIO_TypeDef mock_gpiod;
USART_TypeDef *mock_usart2(void);
#define RCC (&mock_rcc)
#define GPIOD (&mock_gpiod)
#define USART2 (mock_usart2())

#define RCC_APB1LENR_USART2EN (1UL << 17U)
#define RCC_APB1LENR_UART5EN (1UL << 20U)
#define RCC_APB1LRSTR_USART2RST (1UL << 17U)
#define RCC_AHB4ENR_GPIODEN (1UL << 3U)
#define RCC_D2CCIP2R_USART28SEL 7U
#define USART_CR1_UE 1U
#define USART_CR1_RE (1UL << 2U)
#define USART_CR1_TE (1UL << 3U)
#define USART_CR3_DEM (1UL << 14U)
#define USART_CR3_DEP (1UL << 15U)
#define USART_ISR_PE (1UL << 0U)
#define USART_ISR_FE (1UL << 1U)
#define USART_ISR_NE (1UL << 2U)
#define USART_ISR_ORE (1UL << 3U)
#define USART_ISR_RXNE_RXFNE (1UL << 5U)
#define USART_ISR_TC (1UL << 6U)
#define USART_ISR_TXE_TXFNF (1UL << 7U)
#define USART_ISR_TEACK (1UL << 21U)
#define USART_ISR_REACK (1UL << 22U)
#define USART_ICR_PECF USART_ISR_PE
#define USART_ICR_FECF USART_ISR_FE
#define USART_ICR_NECF USART_ISR_NE
#define USART_ICR_ORECF USART_ISR_ORE
#define USART_RQR_RXFRQ (1UL << 3U)
#define GPIO_PIN_4 (1U << 4U)
#define GPIO_PIN_5 (1U << 5U)
#define GPIO_PIN_6 (1U << 6U)
#define GPIO_MODE_INPUT 0U
#define GPIO_MODE_OUTPUT_PP 1U
#define GPIO_MODE_AF_PP 2U
#define GPIO_AF7_USART2 7U

void mock_usart2_reset(void);
#define __HAL_RCC_USART2_CLK_ENABLE() (RCC->APB1LENR |= RCC_APB1LENR_USART2EN)
#define __HAL_RCC_USART2_CLK_DISABLE() (RCC->APB1LENR &= ~RCC_APB1LENR_USART2EN)
#define __HAL_RCC_USART2_FORCE_RESET() mock_usart2_reset()
#define __HAL_RCC_USART2_RELEASE_RESET() (RCC->APB1LRSTR &= ~RCC_APB1LRSTR_USART2RST)
#define __HAL_RCC_GPIOD_CLK_ENABLE() (RCC->AHB4ENR |= RCC_AHB4ENR_GPIODEN)

uint32_t HAL_GetTick(void);
uint32_t HAL_RCC_GetPCLK1Freq(void);
void HAL_GPIO_WritePin(GPIO_TypeDef *gpio, uint16_t pin, GPIO_PinState level);
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *gpio, uint16_t pin);
void HAL_GPIO_Init(GPIO_TypeDef *gpio, const GPIO_InitTypeDef *init);

#endif
