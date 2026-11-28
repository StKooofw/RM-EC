#include "stm32f407_diagnostics.h"
#include "stm32f4xx_hal.h"

static void pin_mode(GPIO_TypeDef *gpio, unsigned int pin, uint32_t mode, uint32_t pull)
{
    const unsigned int shift = pin * 2U;
    gpio->PUPDR = (gpio->PUPDR & ~(3U << shift)) | (pull << shift);
    gpio->MODER = (gpio->MODER & ~(3U << shift)) | (mode << shift);
}

void stm32f407_output(GPIO_TypeDef *gpio, unsigned int pin, bool high)
{
    gpio->BSRR = 1U << (pin + (high ? 0U : 16U));
    gpio->OTYPER &= ~(1U << pin);
    pin_mode(gpio, pin, 1U, 0U);
}
