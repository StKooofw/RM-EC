#ifndef RMEC_GPIO_BACKEND_H
#define RMEC_GPIO_BACKEND_H

#include "rmec_gpio.h"

/* Private contract for the board binding and MCU backend. Configure must validate
 * before touching hardware. HARDWARE requests rollback to the binding's safe state. */
typedef struct {
    bool (*in_isr)(void);
    rmec_status_t (*configure)(const void *binding, const rmec_gpio_config_t *config);
    rmec_status_t (*restore)(const void *binding);
    bool (*read)(const void *binding);
    void (*write)(const void *binding, bool high);
} rmec_gpio_backend_t;

typedef enum {
    RMEC_GPIO_UNINITIALIZED,
    RMEC_GPIO_READY_INPUT,
    RMEC_GPIO_READY_OUTPUT,
    RMEC_GPIO_ISOLATED,
} rmec_gpio_state_t;

struct rmec_gpio {
    const rmec_gpio_backend_t *backend;
    const void *binding;
    rmec_gpio_state_t state;
};

#endif
