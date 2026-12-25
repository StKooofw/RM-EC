#include "rmec_system.h"

#include <stddef.h>

static rmec_status_t rmec_system_fail(rmec_system_t *system, rmec_status_t code,
                                      rmec_module_id_t module, const rmec_time_source_t *time)
{
    const rmec_error_record_t record = {
        .code = code,
        .module = module,
        .severity = RMEC_SEVERITY_FATAL,
        .timestamp_ms = time == NULL ? 0U : rmec_time_now_ms(time),
        .timestamp_valid = time != NULL,
    };
    (void)rmec_error_record(&system->errors, &record);
    system->state = RMEC_SYSTEM_ERROR;
    return code;
}

rmec_status_t rmec_system_init(rmec_system_t *system, const rmec_system_config_t *config)
{
    if (system == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (system->state != RMEC_SYSTEM_RESET) {
        return RMEC_ERROR_BUSY;
    }

    system->state = RMEC_SYSTEM_INITIALIZING;
    (void)rmec_error_init(&system->errors);
    if (config == NULL || config->platform_init == NULL || config->board == NULL ||
        config->time == NULL || config->time->now_ms == NULL || config->time->delay_ms == NULL) {
        return rmec_system_fail(system, RMEC_ERROR_INVALID_PARAM, RMEC_MODULE_SYSTEM, NULL);
    }
    system->time = config->time;

    rmec_status_t status = config->platform_init();
    if (status != RMEC_OK) {
        return rmec_system_fail(system, status, RMEC_MODULE_PLATFORM, NULL);
    }
    system->state = RMEC_SYSTEM_PLATFORM_READY;

    status = rmec_board_init(config->board);
    if (status != RMEC_OK) {
        return rmec_system_fail(system, status, RMEC_MODULE_BOARD, config->time);
    }
    system->state = RMEC_SYSTEM_BOARD_READY;
    system->state = RMEC_SYSTEM_READY;
    return RMEC_OK;
}

rmec_status_t rmec_system_create_application_task(
    rmec_system_t *system, const rmec_system_application_t *application)
{
    if (system == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (system->state != RMEC_SYSTEM_READY) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    if (system->application_task_creation_attempted) {
        return rmec_system_fail(system, RMEC_ERROR_BUSY, RMEC_MODULE_SYSTEM, system->time);
    }

    system->application_task_creation_attempted = true;
    if (application == NULL || application->create_task == NULL) {
        return rmec_system_fail(system, RMEC_ERROR_NOT_INITIALIZED, RMEC_MODULE_SYSTEM,
                                system->time);
    }

    const rmec_status_t status = application->create_task(application->context);
    if (status != RMEC_OK) {
        return rmec_system_fail(system, status, RMEC_MODULE_SYSTEM, system->time);
    }

    /* A nested creation attempt already latched a fatal startup error. */
    if (system->state == RMEC_SYSTEM_ERROR) {
        return RMEC_ERROR_BUSY;
    }
    system->application_task_created = true;
    return RMEC_OK;
}

rmec_status_t rmec_system_start(rmec_system_t *system)
{
    if (system == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (system->state == RMEC_SYSTEM_RUNNING) {
        return RMEC_ERROR_BUSY;
    }
    if (system->state != RMEC_SYSTEM_READY) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    if (system->application_task_creation_attempted && !system->application_task_created) {
        return RMEC_ERROR_BUSY;
    }
    system->state = RMEC_SYSTEM_RUNNING;
    return RMEC_OK;
}

rmec_system_state_t rmec_system_get_state(const rmec_system_t *system)
{
    return system->state;
}

bool rmec_system_is_ready(const rmec_system_t *system)
{
    return system->state == RMEC_SYSTEM_READY || system->state == RMEC_SYSTEM_RUNNING;
}
