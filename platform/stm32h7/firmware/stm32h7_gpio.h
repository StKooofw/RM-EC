#ifndef STM32H7_GPIO_H
#define STM32H7_GPIO_H

#include "rmec_gpio_backend.h"

#include <stdint.h>

typedef enum { STM32H7_GPIO_PORT_A, STM32H7_GPIO_PORT_C } stm32h7_gpio_port_t;

/* The BSP owns these immutable masks. Only explicitly assigned pads are usable. */
typedef struct {
    stm32h7_gpio_port_t port;
    uint16_t input_mask;
    uint16_t output_mask;
    uint16_t reserved_mask;
} stm32h7_gpio_port_policy_t;

typedef struct {
    const stm32h7_gpio_port_policy_t *policy;
    uint8_t pin;
    uint8_t allowed_pulls;
    rmec_gpio_pull_t safe_pull;
} stm32h7_gpio_binding_t;

extern const rmec_gpio_backend_t stm32h7_gpio_backend;

#endif
