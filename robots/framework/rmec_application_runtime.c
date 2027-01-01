#include "rmec_application_runtime.h"

#include <stddef.h>

static bool owns_binding(const rmec_application_runtime_t *runtime)
{
    return runtime->owner_address == (uintptr_t)runtime && runtime->binding != NULL;
}

static void set_state(rmec_application_runtime_t *runtime, rmec_application_state_t state,
                      uint32_t now_ms)
{
    if (runtime->state != state) {
        runtime->state = state;
        runtime->state_changed_ms = now_ms;
        ++runtime->transition_count;
    }
}

static rmec_status_t inhibit_outputs(rmec_application_runtime_t *runtime,
                                     rmec_application_safety_reason_t reason, uint32_t now_ms)
{
    runtime->output_permission_revoked = true;
    runtime->active_safety_reason = reason;
    runtime->last_safety_reason = reason;
    const rmec_status_t status =
        runtime->binding->set_output_inhibit(runtime->binding->context, true, reason);
    runtime->output_inhibit_confirmed = status == RMEC_OK;
    if (status != RMEC_OK) {
        runtime->active_safety_reason = RMEC_APPLICATION_SAFETY_OUTPUT_ACTION_FAILED;
        set_state(runtime, RMEC_APPLICATION_FAULT, now_ms);
    }
    return status;
}

rmec_status_t rmec_application_runtime_init(rmec_application_runtime_t *runtime,
                                            const rmec_application_runtime_binding_t *binding,
                                            uint32_t now_ms)
{
    if (runtime == NULL || binding == NULL || binding->set_output_inhibit == NULL ||
        binding->recovery_ready == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (runtime->state != RMEC_APPLICATION_UNINITIALIZED) {
        return RMEC_ERROR_BUSY;
    }

    runtime->owner_address = (uintptr_t)runtime;
    runtime->binding = binding;
    set_state(runtime, RMEC_APPLICATION_INITIALIZING, now_ms);
    return inhibit_outputs(runtime, RMEC_APPLICATION_SAFETY_STARTUP, now_ms);
}

rmec_status_t rmec_application_runtime_ready(rmec_application_runtime_t *runtime, uint32_t now_ms)
{
    if (runtime == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (!owns_binding(runtime) || runtime->state != RMEC_APPLICATION_INITIALIZING) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    runtime->startup_completed = true;
    set_state(runtime, RMEC_APPLICATION_READY, now_ms);
    return RMEC_OK;
}

rmec_status_t rmec_application_runtime_start(rmec_application_runtime_t *runtime, uint32_t now_ms)
{
    if (runtime == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (!owns_binding(runtime) || runtime->state != RMEC_APPLICATION_READY) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    if (!runtime->binding->recovery_ready(runtime->binding->context)) {
        return RMEC_ERROR_BUSY;
    }

    runtime->output_inhibit_confirmed = false;
    const rmec_status_t status = runtime->binding->set_output_inhibit(
        runtime->binding->context, false, RMEC_APPLICATION_SAFETY_NONE);
    if (status != RMEC_OK) {
        runtime->output_permission_revoked = true;
        runtime->active_safety_reason = RMEC_APPLICATION_SAFETY_OUTPUT_ACTION_FAILED;
        set_state(runtime, RMEC_APPLICATION_FAULT, now_ms);
        runtime->output_inhibit_confirmed = runtime->binding->set_output_inhibit(
            runtime->binding->context, true, RMEC_APPLICATION_SAFETY_OUTPUT_ACTION_FAILED) == RMEC_OK;
        return status;
    }
    runtime->output_permission_revoked = false;
    runtime->active_safety_reason = RMEC_APPLICATION_SAFETY_NONE;
    set_state(runtime, RMEC_APPLICATION_RUNNING, now_ms);
    return RMEC_OK;
}

rmec_status_t rmec_application_runtime_stop(rmec_application_runtime_t *runtime,
                                            rmec_application_safety_reason_t reason,
                                            uint32_t now_ms)
{
    if (runtime == NULL || reason == RMEC_APPLICATION_SAFETY_NONE) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (!owns_binding(runtime)) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    if (runtime->state == RMEC_APPLICATION_SAFE_STOP && runtime->active_safety_reason == reason &&
        runtime->output_permission_revoked) {
        return RMEC_OK;
    }
    if (runtime->state != RMEC_APPLICATION_READY && runtime->state != RMEC_APPLICATION_RUNNING) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }

    const rmec_status_t status = inhibit_outputs(runtime, reason, now_ms);
    if (status == RMEC_OK) {
        set_state(runtime, RMEC_APPLICATION_SAFE_STOP, now_ms);
    }
    return status;
}

rmec_status_t rmec_application_runtime_fault(rmec_application_runtime_t *runtime,
                                             rmec_application_safety_reason_t reason,
                                             uint32_t now_ms)
{
    if (runtime == NULL || reason == RMEC_APPLICATION_SAFETY_NONE) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (!owns_binding(runtime)) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    if (runtime->state == RMEC_APPLICATION_FAULT) {
        return RMEC_ERROR_BUSY;
    }

    const rmec_status_t status = inhibit_outputs(runtime, reason, now_ms);
    set_state(runtime, RMEC_APPLICATION_FAULT, now_ms);
    return status;
}

rmec_status_t rmec_application_runtime_recover(rmec_application_runtime_t *runtime, uint32_t now_ms)
{
    if (runtime == NULL || runtime->binding == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (!owns_binding(runtime) ||
        (runtime->state != RMEC_APPLICATION_SAFE_STOP && runtime->state != RMEC_APPLICATION_FAULT)) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    const bool already_inhibited = runtime->output_inhibit_confirmed;
    if (!runtime->startup_completed) {
        /* Recovery cannot certify task or device setup that never completed. */
        if (!already_inhibited) {
            const rmec_status_t status = inhibit_outputs(runtime, runtime->last_safety_reason, now_ms);
            if (status != RMEC_OK) {
                return status;
            }
        }
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    if (already_inhibited && !runtime->binding->recovery_ready(runtime->binding->context)) {
        return RMEC_ERROR_BUSY;
    }
    const rmec_status_t status = inhibit_outputs(runtime, runtime->last_safety_reason, now_ms);
    if (status != RMEC_OK) {
        return status;
    }
    if (!already_inhibited && !runtime->binding->recovery_ready(runtime->binding->context)) {
        return RMEC_ERROR_BUSY;
    }
    runtime->active_safety_reason = RMEC_APPLICATION_SAFETY_NONE;
    set_state(runtime, RMEC_APPLICATION_READY, now_ms);
    return RMEC_OK;
}

rmec_application_state_t rmec_application_runtime_state(const rmec_application_runtime_t *runtime)
{
    if (runtime == NULL || (runtime->state != RMEC_APPLICATION_UNINITIALIZED &&
                            !owns_binding(runtime))) {
        return RMEC_APPLICATION_FAULT;
    }
    return runtime->state;
}

bool rmec_application_runtime_outputs_permitted(const rmec_application_runtime_t *runtime)
{
    return rmec_application_runtime_state(runtime) == RMEC_APPLICATION_RUNNING &&
           !runtime->output_permission_revoked;
}

bool rmec_application_runtime_inhibit_confirmed(const rmec_application_runtime_t *runtime)
{
    return runtime != NULL && owns_binding(runtime) && runtime->output_inhibit_confirmed;
}
