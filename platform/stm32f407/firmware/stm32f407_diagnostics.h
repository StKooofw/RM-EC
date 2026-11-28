#ifndef STM32F407_DIAGNOSTICS_H
#define STM32F407_DIAGNOSTICS_H

#include <stdbool.h>
#include "stm32f4xx.h"

void stm32f407_output(GPIO_TypeDef *gpio, unsigned int pin, bool high);

#endif
