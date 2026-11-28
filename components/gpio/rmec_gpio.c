#include "rmec_gpio_backend.h"

#include <stddef.h>

static rmec_status_t check_context(const rmec_gpio_t *pin)
{
    if (pin == NULL || pin->backend == NULL || pin->binding == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    return pin->backend->in_isr() ? RMEC_ERROR_NOT_SUPPORTED : RMEC_OK;
}

static rmec_status_t check_ready(const rmec_gpio_t *pin)
{
    rmec_status_t status = check_context(pin);
    if (status != RMEC_OK) {
        return status;
    }
    switch (pin->state) {
    case RMEC_GPIO_READY_INPUT:
    case RMEC_GPIO_READY_OUTPUT:
        return RMEC_OK;
    case RMEC_GPIO_ISOLATED:
        return RMEC_ERROR_HARDWARE;
    default:
        return RMEC_ERROR_NOT_INITIALIZED;
    }
}

rmec_status_t rmec_gpio_init(rmec_gpio_t *pin, const rmec_gpio_config_t *config)
{
    if (config == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    rmec_status_t status = check_context(pin);
    if (status != RMEC_OK) {
        return status;
    }
    if (pin->state != RMEC_GPIO_UNINITIALIZED) {
        return RMEC_ERROR_BUSY;
    }
    const bool output = config->direction == RMEC_GPIO_OUTPUT;
    if ((!output && config->direction != RMEC_GPIO_INPUT) ||
        (config->pull != RMEC_GPIO_NO_PULL && config->pull != RMEC_GPIO_PULL_UP &&
         config->pull != RMEC_GPIO_PULL_DOWN) ||
        (output && config->output_type != RMEC_GPIO_PUSH_PULL &&
         config->output_type != RMEC_GPIO_OPEN_DRAIN)) {
        return RMEC_ERROR_INVALID_PARAM;
    }

    status = pin->backend->configure(pin->binding, config);
    if (status == RMEC_OK) {
        pin->state = output ? RMEC_GPIO_READY_OUTPUT : RMEC_GPIO_READY_INPUT;
    } else if (status == RMEC_ERROR_HARDWARE && pin->backend->restore(pin->binding) != RMEC_OK) {
        pin->state = RMEC_GPIO_ISOLATED;
    }
    return status;
}

rmec_status_t rmec_gpio_deinit(rmec_gpio_t *pin)
{
    rmec_status_t status = check_ready(pin);
    if (status != RMEC_OK) {
        return status;
    }
    if (pin->backend->restore(pin->binding) != RMEC_OK) {
        pin->state = RMEC_GPIO_ISOLATED;
        return RMEC_ERROR_HARDWARE;
    }
    pin->state = RMEC_GPIO_UNINITIALIZED;
    return RMEC_OK;
}

rmec_status_t rmec_gpio_read(const rmec_gpio_t *pin, bool *high)
{
    if (high == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    rmec_status_t status = check_ready(pin);
    if (status == RMEC_OK) {
        *high = pin->backend->read(pin->binding);
    }
    return status;
}

rmec_status_t rmec_gpio_write(rmec_gpio_t *pin, bool high)
{
    rmec_status_t status = check_ready(pin);
    if (status != RMEC_OK) {
        return status;
    }
    if (pin->state != RMEC_GPIO_READY_OUTPUT) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    pin->backend->write(pin->binding, high);
    return RMEC_OK;
}
