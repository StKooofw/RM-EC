#include <stdio.h>

#include "rmec_application_runtime.h"

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                        \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

typedef struct {
    bool recovery_ready;
    bool outputs_inhibited;
    unsigned int action_calls, readiness_checks;
    rmec_status_t next_action_status, following_action_status;
    rmec_application_safety_reason_t last_reason;
} fixture_t;

static rmec_status_t set_inhibit(void *context, bool inhibited,
                                 rmec_application_safety_reason_t reason)
{
    fixture_t *fixture = context;
    ++fixture->action_calls;
    fixture->last_reason = reason;
    const rmec_status_t status = fixture->next_action_status;
    fixture->next_action_status = fixture->following_action_status;
    fixture->following_action_status = RMEC_OK;
    if (status == RMEC_OK) {
        fixture->outputs_inhibited = inhibited;
    }
    return status;
}

static bool recovery_ready(void *context)
{
    fixture_t *fixture = context;
    ++fixture->readiness_checks;
    return fixture->recovery_ready;
}

static int lifecycle_and_safe_recovery(void)
{
    rmec_application_runtime_t runtime = {0};
    fixture_t fixture = {0};
    const rmec_application_runtime_binding_t binding = {
        .set_output_inhibit = set_inhibit,
        .recovery_ready = recovery_ready,
        .context = &fixture,
    };

    CHECK(rmec_application_runtime_init(&runtime, &binding, UINT32_MAX - 1U) == RMEC_OK);
    CHECK(runtime.state == RMEC_APPLICATION_INITIALIZING);
    CHECK(runtime.output_permission_revoked && fixture.outputs_inhibited);
    CHECK(rmec_application_runtime_inhibit_confirmed(&runtime));
    CHECK(fixture.last_reason == RMEC_APPLICATION_SAFETY_STARTUP);
    CHECK(!rmec_application_runtime_outputs_permitted(&runtime));
    CHECK(rmec_application_runtime_start(&runtime, 1U) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_application_runtime_ready(&runtime, UINT32_MAX) == RMEC_OK);
    CHECK(rmec_application_runtime_start(&runtime, 1U) == RMEC_ERROR_BUSY);
    CHECK(rmec_application_runtime_state(&runtime) == RMEC_APPLICATION_READY);

    fixture.recovery_ready = true;
    CHECK(rmec_application_runtime_start(&runtime, 1U) == RMEC_OK);
    CHECK(rmec_application_runtime_outputs_permitted(&runtime));
    CHECK(!fixture.outputs_inhibited && !rmec_application_runtime_inhibit_confirmed(&runtime));
    CHECK(rmec_application_runtime_stop(&runtime, RMEC_APPLICATION_SAFETY_INPUT_STALE, 10U) ==
          RMEC_OK);
    CHECK(runtime.state == RMEC_APPLICATION_SAFE_STOP);
    CHECK(runtime.output_permission_revoked && fixture.outputs_inhibited);
    CHECK(runtime.active_safety_reason == RMEC_APPLICATION_SAFETY_INPUT_STALE);
    CHECK(!rmec_application_runtime_outputs_permitted(&runtime));
    CHECK(rmec_application_runtime_recover(&runtime, 11U) == RMEC_OK);
    CHECK(runtime.state == RMEC_APPLICATION_READY && runtime.output_permission_revoked);
    CHECK(rmec_application_runtime_start(&runtime, 12U) == RMEC_OK);
    CHECK(rmec_application_runtime_outputs_permitted(&runtime));
    CHECK(rmec_application_runtime_fault(&runtime, RMEC_APPLICATION_SAFETY_DEVICE_FAULT, 13U) ==
          RMEC_OK);
    CHECK(runtime.state == RMEC_APPLICATION_FAULT && runtime.output_permission_revoked);
    CHECK(runtime.last_safety_reason == RMEC_APPLICATION_SAFETY_DEVICE_FAULT);
    CHECK(rmec_application_runtime_start(&runtime, 14U) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_application_runtime_recover(&runtime, 15U) == RMEC_OK);
    CHECK(runtime.state == RMEC_APPLICATION_READY && runtime.output_permission_revoked);
    CHECK(rmec_application_runtime_start(&runtime, 16U) == RMEC_OK);
    CHECK(rmec_application_runtime_outputs_permitted(&runtime));
    CHECK(runtime.state_changed_ms == 16U);
    CHECK(runtime.transition_count == 9U);
    return 0;
}

static int failed_safe_action_remains_inhibited(void)
{
    rmec_application_runtime_t runtime = {0};
    fixture_t fixture = {0};
    const rmec_application_runtime_binding_t binding = {
        .set_output_inhibit = set_inhibit,
        .recovery_ready = recovery_ready,
        .context = &fixture,
    };
    CHECK(rmec_application_runtime_init(&runtime, &binding, 0U) == RMEC_OK);
    CHECK(rmec_application_runtime_ready(&runtime, 1U) == RMEC_OK);
    fixture.recovery_ready = true;
    CHECK(rmec_application_runtime_start(&runtime, 2U) == RMEC_OK);

    fixture.next_action_status = RMEC_ERROR_HARDWARE;
    CHECK(rmec_application_runtime_stop(&runtime, RMEC_APPLICATION_SAFETY_OPERATOR_STOP, 3U) ==
          RMEC_ERROR_HARDWARE);
    CHECK(runtime.state == RMEC_APPLICATION_FAULT);
    CHECK(runtime.output_permission_revoked && !fixture.outputs_inhibited);
    CHECK(!rmec_application_runtime_inhibit_confirmed(&runtime));
    CHECK(runtime.active_safety_reason == RMEC_APPLICATION_SAFETY_OUTPUT_ACTION_FAILED);
    CHECK(runtime.last_safety_reason == RMEC_APPLICATION_SAFETY_OPERATOR_STOP);
    CHECK(!rmec_application_runtime_outputs_permitted(&runtime));
    CHECK(rmec_application_runtime_start(&runtime, 4U) == RMEC_ERROR_NOT_INITIALIZED);
    fixture.recovery_ready = false;
    fixture.next_action_status = RMEC_ERROR_HARDWARE;
    CHECK(rmec_application_runtime_recover(&runtime, 5U) == RMEC_ERROR_HARDWARE);
    CHECK(fixture.action_calls == 4U && !fixture.outputs_inhibited);
    CHECK(rmec_application_runtime_recover(&runtime, 6U) == RMEC_ERROR_BUSY);
    CHECK(fixture.action_calls == 5U && fixture.outputs_inhibited);
    CHECK(rmec_application_runtime_inhibit_confirmed(&runtime));
    CHECK(runtime.state == RMEC_APPLICATION_FAULT);
    CHECK(runtime.last_safety_reason == RMEC_APPLICATION_SAFETY_OPERATOR_STOP);
    CHECK(!rmec_application_runtime_outputs_permitted(&runtime));
    CHECK(rmec_application_runtime_recover(&runtime, 7U) == RMEC_ERROR_BUSY);
    CHECK(fixture.action_calls == 5U);
    fixture.recovery_ready = true;
    CHECK(rmec_application_runtime_recover(&runtime, 8U) == RMEC_OK);
    CHECK(runtime.state == RMEC_APPLICATION_READY && fixture.outputs_inhibited);
    CHECK(!rmec_application_runtime_outputs_permitted(&runtime));
    CHECK(fixture.last_reason == RMEC_APPLICATION_SAFETY_OPERATOR_STOP);
    return 0;
}

static int failed_start_remains_latched(bool rollback_ok)
{
    rmec_application_runtime_t runtime = {0};
    fixture_t fixture = {0};
    const rmec_application_runtime_binding_t binding = {
        .set_output_inhibit = set_inhibit,
        .recovery_ready = recovery_ready,
        .context = &fixture,
    };
    CHECK(rmec_application_runtime_init(&runtime, &binding, 0U) == RMEC_OK);
    CHECK(rmec_application_runtime_ready(&runtime, 1U) == RMEC_OK);
    fixture.recovery_ready = true;
    fixture.next_action_status = RMEC_ERROR_HARDWARE;
    fixture.following_action_status = rollback_ok ? RMEC_OK : RMEC_ERROR_HARDWARE;
    CHECK(rmec_application_runtime_start(&runtime, 2U) == RMEC_ERROR_HARDWARE);
    CHECK(runtime.state == RMEC_APPLICATION_FAULT);
    CHECK(runtime.output_permission_revoked);
    CHECK(rmec_application_runtime_inhibit_confirmed(&runtime) == rollback_ok);
    CHECK(runtime.active_safety_reason == RMEC_APPLICATION_SAFETY_OUTPUT_ACTION_FAILED);
    CHECK(runtime.last_safety_reason == RMEC_APPLICATION_SAFETY_STARTUP);
    CHECK(!rmec_application_runtime_outputs_permitted(&runtime));
    CHECK(fixture.action_calls == 3U);
    return 0;
}

static int startup_fault_is_latched(bool init_failed)
{
    rmec_application_runtime_t runtime = {0};
    fixture_t fixture = {.recovery_ready = true};
    const rmec_application_runtime_binding_t binding = {
        .set_output_inhibit = set_inhibit,
        .recovery_ready = recovery_ready,
        .context = &fixture,
    };
    if (init_failed) {
        fixture.next_action_status = RMEC_ERROR_HARDWARE;
        CHECK(rmec_application_runtime_init(&runtime, &binding, 55U) == RMEC_ERROR_HARDWARE);
        CHECK(runtime.state == RMEC_APPLICATION_FAULT && runtime.output_permission_revoked);
        CHECK(runtime.active_safety_reason == RMEC_APPLICATION_SAFETY_OUTPUT_ACTION_FAILED);
        CHECK(!rmec_application_runtime_inhibit_confirmed(&runtime));
        fixture.next_action_status = RMEC_ERROR_HARDWARE;
        CHECK(rmec_application_runtime_recover(&runtime, 56U) == RMEC_ERROR_HARDWARE);
    } else {
        CHECK(rmec_application_runtime_init(&runtime, &binding, 55U) == RMEC_OK);
        CHECK(rmec_application_runtime_fault(&runtime, RMEC_APPLICATION_SAFETY_APPLICATION_FAULT,
                                             56U) == RMEC_OK);
    }
    CHECK(runtime.state == RMEC_APPLICATION_FAULT && runtime.output_permission_revoked);
    CHECK(rmec_application_runtime_recover(&runtime, 57U) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_application_runtime_inhibit_confirmed(&runtime) && fixture.outputs_inhibited);
    CHECK(rmec_application_runtime_recover(&runtime, 58U) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_application_runtime_ready(&runtime, 59U) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_application_runtime_start(&runtime, 60U) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(runtime.state == RMEC_APPLICATION_FAULT && runtime.transition_count == 2U);
    CHECK(fixture.readiness_checks == 0U);
    CHECK(fixture.action_calls == (init_failed ? 3U : 2U));
    CHECK(runtime.last_safety_reason == (init_failed ? RMEC_APPLICATION_SAFETY_STARTUP
                                                    : RMEC_APPLICATION_SAFETY_APPLICATION_FAULT));
    CHECK(!rmec_application_runtime_outputs_permitted(&runtime));
    return 0;
}

static int copied_runtime_cannot_override_stop(void)
{
    rmec_application_runtime_t runtime = {0};
    fixture_t fixture = {.recovery_ready = true};
    const rmec_application_runtime_binding_t binding = {set_inhibit, recovery_ready, &fixture};
    CHECK(rmec_application_runtime_init(&runtime, &binding, 1U) == RMEC_OK);
    rmec_application_runtime_t initializing = runtime;
    CHECK(rmec_application_runtime_ready(&runtime, 2U) == RMEC_OK);
    rmec_application_runtime_t ready = runtime;
    CHECK(rmec_application_runtime_start(&runtime, 3U) == RMEC_OK);
    rmec_application_runtime_t running = runtime;
    CHECK(rmec_application_runtime_stop(&runtime, RMEC_APPLICATION_SAFETY_OPERATOR_STOP, 4U) ==
          RMEC_OK);
    rmec_application_runtime_t stopped = runtime;
    CHECK(fixture.outputs_inhibited);
    const unsigned int actions = fixture.action_calls;
    const unsigned int checks = fixture.readiness_checks;
    const rmec_status_t stale_start = rmec_application_runtime_start(&ready, 5U);
    CHECK(fixture.outputs_inhibited && fixture.action_calls == actions);
    CHECK(stale_start == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(!rmec_application_runtime_outputs_permitted(&running));
    CHECK(!rmec_application_runtime_inhibit_confirmed(&stopped));
    CHECK(rmec_application_runtime_state(&running) == RMEC_APPLICATION_FAULT);
    CHECK(rmec_application_runtime_ready(&initializing, 6U) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_application_runtime_stop(&running, RMEC_APPLICATION_SAFETY_OPERATOR_STOP, 7U) ==
          RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_application_runtime_fault(&running, RMEC_APPLICATION_SAFETY_DEVICE_FAULT, 8U) ==
          RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_application_runtime_recover(&stopped, 9U) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(fixture.action_calls == actions && fixture.readiness_checks == checks);
    CHECK(rmec_application_runtime_inhibit_confirmed(&runtime));
    CHECK(rmec_application_runtime_recover(&runtime, 10U) == RMEC_OK);
    CHECK(fixture.outputs_inhibited && !rmec_application_runtime_outputs_permitted(&runtime));
    CHECK(rmec_application_runtime_start(&runtime, 11U) == RMEC_OK);
    CHECK(!fixture.outputs_inhibited && rmec_application_runtime_outputs_permitted(&runtime));
    return 0;
}

int main(void)
{
    if (copied_runtime_cannot_override_stop() != 0) { return 1; }
    if (lifecycle_and_safe_recovery() != 0) {
        return 1;
    }
    if (failed_safe_action_remains_inhibited() != 0 || failed_start_remains_latched(true) != 0 ||
        failed_start_remains_latched(false) != 0 ||
        startup_fault_is_latched(true) != 0 || startup_fault_is_latched(false) != 0) {
        return 1;
    }
    puts("application runtime and safety lifecycle PASS");
    return 0;
}
