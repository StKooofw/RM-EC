#ifndef RMEC_APPLICATION_RUNTIME_H
#define RMEC_APPLICATION_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>

#include "rmec_status.h"

typedef enum {
    RMEC_APPLICATION_UNINITIALIZED = 0,
    RMEC_APPLICATION_INITIALIZING,
    RMEC_APPLICATION_READY,
    RMEC_APPLICATION_RUNNING,
    RMEC_APPLICATION_SAFE_STOP,
    RMEC_APPLICATION_FAULT,
} rmec_application_state_t;

typedef enum {
    RMEC_APPLICATION_SAFETY_NONE = 0,
    RMEC_APPLICATION_SAFETY_STARTUP,
    RMEC_APPLICATION_SAFETY_OPERATOR_STOP,
    RMEC_APPLICATION_SAFETY_INPUT_STALE,
    RMEC_APPLICATION_SAFETY_FEEDBACK_STALE,
    RMEC_APPLICATION_SAFETY_DEVICE_FAULT,
    RMEC_APPLICATION_SAFETY_APPLICATION_FAULT,
    RMEC_APPLICATION_SAFETY_OUTPUT_ACTION_FAILED,
} rmec_application_safety_reason_t;

typedef struct {
    rmec_status_t (*set_output_inhibit)(void *context, bool inhibited,
                                        rmec_application_safety_reason_t reason);
    bool (*recovery_ready)(void *context);
    void *context;
} rmec_application_runtime_binding_t;

typedef struct {
    rmec_application_state_t state;
    rmec_application_safety_reason_t active_safety_reason;
    rmec_application_safety_reason_t last_safety_reason;
    const rmec_application_runtime_binding_t *binding;
    uint32_t state_changed_ms;
    uint32_t transition_count;
    bool output_permission_revoked; /* Software permission, independent of actuator status. */
    bool output_inhibit_confirmed; /* Last inhibit action returned OK. */
    bool startup_completed; /* Only ready() confirms application initialization. */
    uintptr_t owner_address; /* Private identity of the initialized runtime. */
} rmec_application_runtime_t;

/* Initialize from zeroed storage at a stable address. Never copy or move a live
 * runtime. Pass it by pointer and keep one owner per output binding.
 * After startup, one application task owns all access.
 * The binding and its context outlive runtime. Callbacks must not re-enter this API.
 * Returning OK from the inhibit callback confirms the application output action.
 * An action error revokes software permission even if physical isolation failed.
 * Recover reattempts unconfirmed inhibition even while inputs are unavailable.
 * A fault before the first successful ready() is latched until a fresh startup.
 * Recovery still retries inhibition, then returns NOT_INITIALIZED without
 * consulting recovery_ready or authorizing a partially initialized application.
 * BUSY means prerequisites still block READY. Only explicit start grants permission. */
rmec_status_t rmec_application_runtime_init(rmec_application_runtime_t *runtime,
                                            const rmec_application_runtime_binding_t *binding,
                                            uint32_t now_ms);
rmec_status_t rmec_application_runtime_ready(rmec_application_runtime_t *runtime, uint32_t now_ms);
rmec_status_t rmec_application_runtime_start(rmec_application_runtime_t *runtime, uint32_t now_ms);
rmec_status_t rmec_application_runtime_stop(rmec_application_runtime_t *runtime,
                                            rmec_application_safety_reason_t reason,
                                            uint32_t now_ms);
rmec_status_t rmec_application_runtime_fault(rmec_application_runtime_t *runtime,
                                             rmec_application_safety_reason_t reason,
                                             uint32_t now_ms);
rmec_status_t rmec_application_runtime_recover(rmec_application_runtime_t *runtime,
                                               uint32_t now_ms);

rmec_application_state_t rmec_application_runtime_state(const rmec_application_runtime_t *runtime);
bool rmec_application_runtime_outputs_permitted(const rmec_application_runtime_t *runtime);
/* Confirmation reflects the application callback, not independent hardware monitoring. */
bool rmec_application_runtime_inhibit_confirmed(const rmec_application_runtime_t *runtime);

#endif
