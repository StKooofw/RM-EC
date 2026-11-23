#include "rmec_error.h"

#include <stddef.h>

rmec_status_t rmec_error_init(rmec_error_manager_t *manager)
{
    if (manager == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    *manager = (rmec_error_manager_t){0};
    return RMEC_OK;
}

rmec_status_t rmec_error_record(rmec_error_manager_t *manager, const rmec_error_record_t *record)
{
    if (manager == NULL || record == NULL || record->code == RMEC_OK ||
        (unsigned int)record->severity > RMEC_SEVERITY_FATAL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    manager->latest = *record;
    manager->has_record = true;
    return RMEC_OK;
}

rmec_status_t rmec_error_read(const rmec_error_manager_t *manager, rmec_error_record_t *record)
{
    if (manager == NULL || record == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (!manager->has_record) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    *record = manager->latest;
    return RMEC_OK;
}

rmec_status_t rmec_error_clear(rmec_error_manager_t *manager)
{
    if (manager == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (manager->has_record && manager->latest.severity == RMEC_SEVERITY_FATAL) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    return rmec_error_init(manager);
}
