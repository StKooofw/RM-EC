#ifndef RMEC_PWM_BACKEND_H
#define RMEC_PWM_BACKEND_H

#include "rmec_pwm.h"

typedef struct {
    bool (*foreground)(void);
    rmec_status_t (*configure)(void *binding, const rmec_pwm_config_t *config,
                               bool acquire, rmec_pwm_rate_t *achieved);
    rmec_status_t (*set_duty)(void *binding, uint16_t duty);
    rmec_status_t (*set_enabled)(void *binding, bool enabled);
    rmec_status_t (*release)(void *binding);
    /* Read-only check of the timer and expected channel routing. */
    bool (*healthy)(void *binding, bool enabled);
} rmec_pwm_backend_t;

typedef enum {
    RMEC_PWM_UNINITIALIZED,
    RMEC_PWM_DISABLED,
    RMEC_PWM_ENABLED,
    RMEC_PWM_FAULTED,
} rmec_pwm_state_t;

struct rmec_pwm {
    const rmec_pwm_backend_t *backend;
    void *binding;
    rmec_pwm_state_t state;
};

#endif
