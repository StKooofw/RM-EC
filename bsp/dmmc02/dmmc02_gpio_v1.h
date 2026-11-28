#ifndef RMEC_DMMC02_GPIO_V1_H
#define RMEC_DMMC02_GPIO_V1_H

#include "stm32h7_gpio.h"

/* Private board resource policy. The user-key instance stays with the Board API. */
extern const stm32h7_gpio_port_policy_t dmmc02_gpioa_policy;
extern const stm32h7_gpio_port_policy_t dmmc02_gpioc_policy;

#endif
