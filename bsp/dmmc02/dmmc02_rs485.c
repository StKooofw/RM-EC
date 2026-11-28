#include "stm32h7xx_hal.h"
#include <stdbool.h>

void dmmc02_rs485_pins(bool active, bool tx)
{
    __HAL_RCC_GPIOD_CLK_ENABLE();
    /* Force DE low during receive-only operation and teardown. */
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_4, GPIO_PIN_RESET);
    GPIO_InitTypeDef pin = {.Pin = GPIO_PIN_4, .Mode = GPIO_MODE_OUTPUT_PP};
    if (active && tx) { pin.Mode = GPIO_MODE_AF_PP; pin.Alternate = GPIO_AF7_USART2; }
    HAL_GPIO_Init(GPIOD, &pin);
    pin.Pin = GPIO_PIN_5;
    pin.Mode = active && tx ? GPIO_MODE_AF_PP : GPIO_MODE_INPUT;
    pin.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOD, &pin);
    pin.Pin = GPIO_PIN_6;
    pin.Mode = active ? GPIO_MODE_AF_PP : GPIO_MODE_INPUT;
    HAL_GPIO_Init(GPIOD, &pin);
}
