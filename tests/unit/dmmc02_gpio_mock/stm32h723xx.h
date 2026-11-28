#ifndef RMEC_TEST_GPIO_DEVICE_H
#define RMEC_TEST_GPIO_DEVICE_H

#include <stdint.h>

typedef struct {
    uint32_t MODER, PUPDR, OTYPER, OSPEEDR, ODR, IDR, AFR[2];
} GPIO_TypeDef;

extern GPIO_TypeDef mock_gpioa, mock_gpioc;
extern uint32_t mock_usart1;

#define GPIOA (&mock_gpioa)
#define GPIOC (&mock_gpioc)
#define USART1 (&mock_usart1)

#endif
