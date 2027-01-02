#ifndef RMEC_PWM_H
#define RMEC_PWM_H

#include "rmec_status.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct rmec_pwm rmec_pwm_t;

/* The BSP selects an onboard indicator for external applications using pwm.
 * This aliases the board's existing channel. Give both names a single owner. */
extern rmec_pwm_t *const rmec_board_pwm_indicator;

enum { RMEC_PWM_DUTY_FULL_SCALE = 10000 };

typedef struct {
    uint32_t frequency_hz;
    uint16_t duty_permyriad;
} rmec_pwm_config_t;

typedef struct {
    uint32_t numerator_hz;
    uint64_t denominator;
} rmec_pwm_rate_t;

/* Use the BSP instance from its single foreground or task owner.
 * Repeated init returns BUSY even if the owner retained a faulted channel.
 * Only the original owner may retry deinit after a failed release.
 * Init leaves output disabled. Rate outputs change only on success. */
rmec_status_t rmec_pwm_init(rmec_pwm_t *pwm, const rmec_pwm_config_t *config,
                           rmec_pwm_rate_t *achieved);
rmec_status_t rmec_pwm_deinit(rmec_pwm_t *pwm);

/* Reconfigure frequency and duty together while output is disabled. */
rmec_status_t rmec_pwm_configure(rmec_pwm_t *pwm, const rmec_pwm_config_t *config,
                                rmec_pwm_rate_t *achieved);

/* While running, the latest duty takes effect at an eligible period boundary. */
rmec_status_t rmec_pwm_set_duty(rmec_pwm_t *pwm, uint16_t duty_permyriad);
/* Each disable request reasserts and verifies the hardware safe state.
 * A failed verification latches FAULTED and retains ownership for deinit. */
rmec_status_t rmec_pwm_set_enabled(rmec_pwm_t *pwm, bool enabled);

#endif
