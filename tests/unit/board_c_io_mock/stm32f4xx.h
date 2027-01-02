#ifndef RMEC_TEST_BOARD_C_IO_DEVICE_H
#define RMEC_TEST_BOARD_C_IO_DEVICE_H
#include <stdint.h>

typedef struct { uint32_t IDR, ODR, BSRR, MODER, AFR[2], OTYPER; } GPIO_TypeDef;
typedef struct { volatile uint32_t CR1, DIER, EGR, CCMR1, CCMR2, CCER, PSC, ARR, CCR1, CCR2, CCR3; } TIM_TypeDef;
typedef struct { uint32_t APB1ENR, APB2ENR, AHB1ENR, APB2RSTR; } RCC_TypeDef;
typedef struct { uint32_t SR, DR, CR1, BRR, CR2, CR3; } USART_TypeDef;
extern GPIO_TypeDef test_gpio_a, test_gpio_g, test_gpio_h;
extern TIM_TypeDef test_tim5, test_tim7;
extern RCC_TypeDef test_rcc;
extern USART_TypeDef test_usart6;
#define GPIOA (&test_gpio_a)
#define GPIOG (&test_gpio_g)
#define GPIOH (&test_gpio_h)
#define TIM5 (&test_tim5)
#define TIM7 (&test_tim7)
#define RCC (&test_rcc)
#define USART6 (&test_usart6)
#endif
