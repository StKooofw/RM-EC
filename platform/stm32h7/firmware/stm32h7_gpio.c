#include "stm32h7_gpio.h"

#include "stm32h7xx_hal.h"

#include <stddef.h>

static GPIO_TypeDef *port_registers(stm32h7_gpio_port_t port)
{
    switch (port) {
    case STM32H7_GPIO_PORT_A:
        return GPIOA;
    case STM32H7_GPIO_PORT_C:
        return GPIOC;
    default:
        return NULL;
    }
}

static bool in_isr(void)
{
    return __get_IPSR() != 0U;
}

static uint32_t hal_pull(rmec_gpio_pull_t pull)
{
    switch (pull) {
    case RMEC_GPIO_PULL_UP:
        return GPIO_PULLUP;
    case RMEC_GPIO_PULL_DOWN:
        return GPIO_PULLDOWN;
    default:
        return GPIO_NOPULL;
    }
}

static uint16_t pin_mask(const stm32h7_gpio_binding_t *binding)
{
    return (uint16_t)(1U << binding->pin);
}

static rmec_status_t apply(const stm32h7_gpio_binding_t *binding, GPIO_TypeDef *port,
                           const rmec_gpio_config_t *config)
{
    const bool output = config->direction == RMEC_GPIO_OUTPUT;
    const bool open_drain = output && config->output_type == RMEC_GPIO_OPEN_DRAIN;
    const uint16_t mask = pin_mask(binding);
    GPIO_InitTypeDef gpio = {
        .Pin = mask,
        .Mode = output ? (open_drain ? GPIO_MODE_OUTPUT_OD : GPIO_MODE_OUTPUT_PP) : GPIO_MODE_INPUT,
        .Pull = hal_pull(config->pull),
        .Speed = GPIO_SPEED_FREQ_LOW,
    };

    if (output) {
        HAL_GPIO_WritePin(port, mask, config->initial_high ? GPIO_PIN_SET : GPIO_PIN_RESET);
    }
    HAL_GPIO_Init(port, &gpio);

    /* HAL returns void. Verify only the fields owned by this pin and mode. */
    const unsigned int shift = binding->pin * 2U;
    if (((port->MODER >> shift) & 3U) != (output ? 1U : 0U) ||
        ((port->PUPDR >> shift) & 3U) != gpio.Pull) {
        return RMEC_ERROR_HARDWARE;
    }
    if (output && (((port->OTYPER & mask) != 0U) != open_drain ||
                   ((port->OSPEEDR >> shift) & 3U) != gpio.Speed ||
                   ((port->ODR & mask) != 0U) != config->initial_high)) {
        return RMEC_ERROR_HARDWARE;
    }
    return RMEC_OK;
}

static rmec_status_t configure(const void *context, const rmec_gpio_config_t *config)
{
    const stm32h7_gpio_binding_t *binding = context;
    const stm32h7_gpio_port_policy_t *policy = binding->policy;
    if (policy == NULL || binding->pin >= 16U ||
        (binding->safe_pull != RMEC_GPIO_NO_PULL && binding->safe_pull != RMEC_GPIO_PULL_UP &&
         binding->safe_pull != RMEC_GPIO_PULL_DOWN)) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    GPIO_TypeDef *port = port_registers(policy->port);
    if (port == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    const uint16_t mask = pin_mask(binding);
    if ((policy->reserved_mask & mask) != 0U) {
        return RMEC_ERROR_BUSY;
    }
    const uint16_t allowed = config->direction == RMEC_GPIO_OUTPUT ? policy->output_mask : policy->input_mask;
    if ((allowed & mask) == 0U || (binding->allowed_pulls & (1U << config->pull)) == 0U) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }

    if (port == GPIOA) {
        __HAL_RCC_GPIOA_CLK_ENABLE();
    } else {
        __HAL_RCC_GPIOC_CLK_ENABLE();
    }
    return apply(binding, port, config);
}

static rmec_status_t restore(const void *context)
{
    const stm32h7_gpio_binding_t *binding = context;
    const rmec_gpio_config_t safe = {
        .direction = RMEC_GPIO_INPUT,
        .pull = binding->safe_pull,
    };
    return apply(binding, port_registers(binding->policy->port), &safe);
}

static bool read_level(const void *context)
{
    const stm32h7_gpio_binding_t *binding = context;
    return HAL_GPIO_ReadPin(port_registers(binding->policy->port), pin_mask(binding)) == GPIO_PIN_SET;
}

static void write_level(const void *context, bool high)
{
    const stm32h7_gpio_binding_t *binding = context;
    HAL_GPIO_WritePin(port_registers(binding->policy->port), pin_mask(binding),
                      high ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

const rmec_gpio_backend_t stm32h7_gpio_backend = {
    .in_isr = in_isr,
    .configure = configure,
    .restore = restore,
    .read = read_level,
    .write = write_level,
};
