#include "rmec_pwm_backend.h"

#include <stddef.h>

static rmec_status_t context(const rmec_pwm_t *pwm)
{
    if (pwm == NULL || pwm->backend == NULL || pwm->binding == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    return pwm->backend->foreground() ? RMEC_OK : RMEC_ERROR_NOT_SUPPORTED;
}

static rmec_status_t config_check(const rmec_pwm_t *pwm, const rmec_pwm_config_t *config,
                                  const rmec_pwm_rate_t *achieved)
{
    if (config == NULL || achieved == NULL || config->frequency_hz == 0U ||
        config->duty_permyriad > RMEC_PWM_DUTY_FULL_SCALE) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    return context(pwm);
}

static rmec_status_t ready(const rmec_pwm_t *pwm)
{
    const rmec_status_t status = context(pwm);
    if (status != RMEC_OK) {
        return status;
    }
    if (pwm->state == RMEC_PWM_UNINITIALIZED) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    return pwm->state == RMEC_PWM_FAULTED ? RMEC_ERROR_HARDWARE : RMEC_OK;
}

static rmec_status_t check_output(rmec_pwm_t *pwm, bool enabled)
{
    if (pwm->backend->healthy(pwm->binding, enabled)) { return RMEC_OK; }
    (void)pwm->backend->set_enabled(pwm->binding, false);
    pwm->state = RMEC_PWM_FAULTED;
    return RMEC_ERROR_HARDWARE;
}

static rmec_status_t apply(rmec_pwm_t *pwm, const rmec_pwm_config_t *config,
                           bool acquire, rmec_pwm_rate_t *achieved)
{
    rmec_pwm_rate_t rate = {0};
    const rmec_status_t status = pwm->backend->configure(pwm->binding, config, acquire, &rate);
    if (status == RMEC_OK) {
        *achieved = rate;
        pwm->state = RMEC_PWM_DISABLED;
    } else if (status == RMEC_ERROR_HARDWARE) {
        pwm->state = RMEC_PWM_FAULTED;
    }
    return status;
}

rmec_status_t rmec_pwm_init(rmec_pwm_t *pwm, const rmec_pwm_config_t *config,
                           rmec_pwm_rate_t *achieved)
{
    const rmec_status_t status = config_check(pwm, config, achieved);
    if (status != RMEC_OK) {
        return status;
    }
    if (pwm->backend->healthy == NULL) { return RMEC_ERROR_NOT_SUPPORTED; }
    if (pwm->state == RMEC_PWM_FAULTED) {
        return RMEC_ERROR_HARDWARE;
    }
    return pwm->state == RMEC_PWM_UNINITIALIZED
        ? apply(pwm, config, true, achieved) : RMEC_ERROR_BUSY;
}

rmec_status_t rmec_pwm_deinit(rmec_pwm_t *pwm)
{
    const rmec_status_t status = context(pwm);
    if (status != RMEC_OK) {
        return status;
    }
    if (pwm->state == RMEC_PWM_UNINITIALIZED) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    const rmec_status_t result = pwm->backend->release(pwm->binding);
    pwm->state = result == RMEC_OK ? RMEC_PWM_UNINITIALIZED : RMEC_PWM_FAULTED;
    return result;
}

rmec_status_t rmec_pwm_configure(rmec_pwm_t *pwm, const rmec_pwm_config_t *config,
                                rmec_pwm_rate_t *achieved)
{
    rmec_status_t status = config_check(pwm, config, achieved);
    if (status != RMEC_OK) {
        return status;
    }
    status = ready(pwm);
    if (status != RMEC_OK) {
        return status;
    }
    if (pwm->state != RMEC_PWM_DISABLED) { return RMEC_ERROR_BUSY; }
    status = check_output(pwm, false);
    return status == RMEC_OK ? apply(pwm, config, false, achieved) : status;
}

rmec_status_t rmec_pwm_set_duty(rmec_pwm_t *pwm, uint16_t duty_permyriad)
{
    if (duty_permyriad > RMEC_PWM_DUTY_FULL_SCALE) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    const rmec_status_t status = ready(pwm);
    if (status != RMEC_OK) {
        return status;
    }
    if (check_output(pwm, pwm->state == RMEC_PWM_ENABLED) != RMEC_OK) {
        return RMEC_ERROR_HARDWARE;
    }
    const rmec_status_t result = pwm->backend->set_duty(pwm->binding, duty_permyriad);
    if (result == RMEC_ERROR_HARDWARE) {
        pwm->state = RMEC_PWM_FAULTED;
    }
    return result;
}

rmec_status_t rmec_pwm_set_enabled(rmec_pwm_t *pwm, bool enabled)
{
    const rmec_status_t status = ready(pwm);
    if (status != RMEC_OK) {
        return status;
    }
    const rmec_pwm_state_t next = enabled ? RMEC_PWM_ENABLED : RMEC_PWM_DISABLED;
    if (enabled) {
        const rmec_status_t health = check_output(pwm, pwm->state == RMEC_PWM_ENABLED);
        if (health != RMEC_OK || pwm->state == RMEC_PWM_ENABLED) { return health; }
    }
    const rmec_status_t result = pwm->backend->set_enabled(pwm->binding, enabled);
    if (enabled && result == RMEC_OK && check_output(pwm, true) != RMEC_OK) {
        return RMEC_ERROR_HARDWARE;
    }
    pwm->state = result == RMEC_OK ? next : RMEC_PWM_FAULTED;
    return result;
}
