#ifndef RMEC_ERROR_H
#define RMEC_ERROR_H

#include <stdbool.h>
#include <stdint.h>

#include "rmec_status.h"

typedef enum {
    RMEC_MODULE_SYSTEM,
    RMEC_MODULE_PLATFORM,
    RMEC_MODULE_BOARD,
} rmec_module_id_t;

typedef enum {
    RMEC_SEVERITY_INFO,
    RMEC_SEVERITY_WARNING,
    RMEC_SEVERITY_ERROR,
    RMEC_SEVERITY_FATAL,
} rmec_error_severity_t;

typedef struct {
    rmec_status_t code;
    rmec_module_id_t module;
    rmec_error_severity_t severity;
    uint32_t timestamp_ms;
    bool timestamp_valid;
} rmec_error_record_t;

typedef struct {
    rmec_error_record_t latest;
    bool has_record;
} rmec_error_manager_t;

/* Caller owns storage. All access is serialized by the foreground caller. */
rmec_status_t rmec_error_init(rmec_error_manager_t *manager);
rmec_status_t rmec_error_record(rmec_error_manager_t *manager, const rmec_error_record_t *record);
/* Returns NOT_INITIALIZED if no record exists. Output stays unchanged on error. */
rmec_status_t rmec_error_read(const rmec_error_manager_t *manager, rmec_error_record_t *record);
/* Explicit clear is disabled for FATAL. A new record still replaces the previous one. */
rmec_status_t rmec_error_clear(rmec_error_manager_t *manager);

#endif
