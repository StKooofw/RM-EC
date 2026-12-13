#ifndef RMEC_GPIO_H
#define RMEC_GPIO_H

#include "rmec_status.h"

#include <stdbool.h>

typedef struct rmec_gpio rmec_gpio_t;

typedef enum { RMEC_GPIO_INPUT, RMEC_GPIO_OUTPUT } rmec_gpio_direction_t;
typedef enum { RMEC_GPIO_NO_PULL, RMEC_GPIO_PULL_UP, RMEC_GPIO_PULL_DOWN } rmec_gpio_pull_t;
typedef enum { RMEC_GPIO_PUSH_PULL, RMEC_GPIO_OPEN_DRAIN } rmec_gpio_output_type_t;

typedef struct {
    rmec_gpio_direction_t direction;
    rmec_gpio_pull_t pull;
    rmec_gpio_output_type_t output_type;
    bool initial_high;
} rmec_gpio_config_t;

/* Use a BSP-owned instance in foreground or task context. Serialize configuration
 * with other users of the same port and the GPIO clock registers. */
rmec_status_t rmec_gpio_init(rmec_gpio_t *pin, const rmec_gpio_config_t *config);
rmec_status_t rmec_gpio_deinit(rmec_gpio_t *pin);
/* Reads the physical pad in input or output mode. Preserves *high on failure. */
rmec_status_t rmec_gpio_read(const rmec_gpio_t *pin, bool *high);
/* An open-drain output releases the line when high is true. */
rmec_status_t rmec_gpio_write(rmec_gpio_t *pin, bool high);

/* Board-owned user input for applications selecting the gpio component.
 * The BSP configures the pad at startup. Read the raw level in task context. */
rmec_status_t rmec_gpio_read_user_key(bool *high);

#endif
