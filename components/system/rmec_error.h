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

/* Caller owns storage. Initialize before sharing and access only through these APIs.
 * Foreground and task context only. The platform rejects ISR calls.
 * Input and output records must be caller-owned and must not alias manager storage. */
rmec_status_t rmec_error_init(rmec_error_manager_t *manager);
/* A complete record replaces the previous one, including FATAL. Timestamp is supplied
 * by the caller. The most recent successful publication wins. */
rmec_status_t rmec_error_record(rmec_error_manager_t *manager, const rmec_error_record_t *record);
/* Returns NOT_INITIALIZED if no record exists. Output stays unchanged on error. */
rmec_status_t rmec_error_read(const rmec_error_manager_t *manager, rmec_error_record_t *record);
/* Tests severity and clears in one operation. Returns NOT_SUPPORTED for FATAL. */
rmec_status_t rmec_error_clear(rmec_error_manager_t *manager);

#endif
