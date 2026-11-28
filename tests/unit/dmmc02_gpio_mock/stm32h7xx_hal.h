#ifndef RMEC_TEST_GPIO_HAL_H
#define RMEC_TEST_GPIO_HAL_H

#include "stm32h723xx.h"

typedef enum { GPIO_PIN_RESET, GPIO_PIN_SET } GPIO_PinState;
typedef struct {
    uint32_t Pin, Mode, Pull, Speed, Alternate;
} GPIO_InitTypeDef;

#define GPIO_MODE_INPUT 0U
#define GPIO_MODE_OUTPUT_PP 1U
#define GPIO_MODE_OUTPUT_OD 17U
#define GPIO_NOPULL 0U
#define GPIO_PULLUP 1U
#define GPIO_PULLDOWN 2U
#define GPIO_SPEED_FREQ_LOW 0U
#define __HAL_RCC_GPIOA_CLK_ENABLE() mock_enable_gpio_clock(GPIOA)
#define __HAL_RCC_GPIOC_CLK_ENABLE() mock_enable_gpio_clock(GPIOC)

uint32_t __get_IPSR(void);
void mock_enable_gpio_clock(GPIO_TypeDef *port);
void HAL_GPIO_Init(GPIO_TypeDef *port, GPIO_InitTypeDef *config);
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint16_t pin);
void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState state);

#endif
