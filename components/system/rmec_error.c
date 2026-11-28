#include "rmec_error.h"
#include "rmec_error_lock.h"

#include <stddef.h>

rmec_status_t rmec_error_init(rmec_error_manager_t *manager)
{
    if (manager == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    uint32_t previous_state;
    if (!rmec_error_lock_enter(&previous_state)) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    *manager = (rmec_error_manager_t){0};
    rmec_error_lock_leave(previous_state);
    return RMEC_OK;
}

rmec_status_t rmec_error_record(rmec_error_manager_t *manager, const rmec_error_record_t *record)
{
    if (manager == NULL || record == NULL || record->code == RMEC_OK ||
        (unsigned int)record->severity > RMEC_SEVERITY_FATAL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    uint32_t previous_state;
    if (!rmec_error_lock_enter(&previous_state)) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    manager->latest = *record;
    manager->has_record = true;
    rmec_error_lock_leave(previous_state);
    return RMEC_OK;
}

rmec_status_t rmec_error_read(const rmec_error_manager_t *manager, rmec_error_record_t *record)
{
    if (manager == NULL || record == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    uint32_t previous_state;
    if (!rmec_error_lock_enter(&previous_state)) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    const bool has_record = manager->has_record;
    if (has_record) {
        *record = manager->latest;
    }
    rmec_error_lock_leave(previous_state);
    return has_record ? RMEC_OK : RMEC_ERROR_NOT_INITIALIZED;
}

rmec_status_t rmec_error_clear(rmec_error_manager_t *manager)
{
    if (manager == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    uint32_t previous_state;
    if (!rmec_error_lock_enter(&previous_state)) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    const bool fatal = manager->has_record && manager->latest.severity == RMEC_SEVERITY_FATAL;
    if (!fatal) {
        *manager = (rmec_error_manager_t){0};
    }
    rmec_error_lock_leave(previous_state);
    return fatal ? RMEC_ERROR_NOT_SUPPORTED : RMEC_OK;
}
