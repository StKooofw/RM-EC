#ifndef RMEC_SYSTEM_H
#define RMEC_SYSTEM_H

#include "rmec_board.h"
#include "rmec_error.h"
#include "rmec_time.h"

typedef enum {
    RMEC_SYSTEM_RESET = 0,
    RMEC_SYSTEM_INITIALIZING,
    RMEC_SYSTEM_PLATFORM_READY,
    RMEC_SYSTEM_BOARD_READY,
    RMEC_SYSTEM_READY,
    RMEC_SYSTEM_RUNNING,
    RMEC_SYSTEM_ERROR,
} rmec_system_state_t;

typedef struct {
    rmec_system_state_t state;
    rmec_error_manager_t errors;
    const rmec_time_source_t *time;
    bool application_task_creation_attempted;
    bool application_task_created;
} rmec_system_t;

typedef struct {
    rmec_status_t (*create_task)(void *context);
    void *context;
} rmec_system_application_t;

typedef struct {
    rmec_status_t (*platform_init)(void);
    const rmec_board_t *board;
    const rmec_time_source_t *time;
} rmec_system_config_t;

/* Zero-initialize the instance before first use. Initialization is one-shot per reset. */
rmec_status_t rmec_system_init(rmec_system_t *system, const rmec_system_config_t *config);
/* Invoke one statically composed application task creator while the system is READY. */
rmec_status_t rmec_system_create_application_task(
    rmec_system_t *system, const rmec_system_application_t *application);
/* The runtime starts after task creation returns. Starting inside the creator
 * returns BUSY without publishing RUNNING. Images without a creator may start directly. */
rmec_status_t rmec_system_start(rmec_system_t *system);
rmec_system_state_t rmec_system_get_state(const rmec_system_t *system);
bool rmec_system_is_ready(const rmec_system_t *system);

#endif
