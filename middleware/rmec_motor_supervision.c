#include "rmec_motor_supervision.h"

static bool later(uint32_t time, uint32_t reference)
{
    const uint32_t difference = time - reference;
    return difference != 0U && difference <= INT32_MAX;
}

static rmec_status_t lookup(const rmec_motor_supervision_t *service, uint16_t owner_key,
                            uint16_t device_key, size_t *index)
{
    if (!service->initialized) { return RMEC_ERROR_NOT_INITIALIZED; }
    for (size_t i = 0; i < service->count; ++i) {
        if (service->devices[i].owner_key == owner_key && service->devices[i].device_key == device_key) {
            *index = i;
            return RMEC_OK;
        }
    }
    return RMEC_ERROR_INVALID_PARAM;
}

static bool transition(rmec_motor_supervision_snapshot_t *sample,
                       rmec_motor_supervision_state_t state,
                       rmec_motor_supervision_reason_t reason, uint32_t now_ms)
{
    if (sample->state == state && sample->reason == reason) { return false; }
    sample->state = state;
    sample->reason = reason;
    sample->changed_ms = now_ms;
    if (sample->transitions != UINT32_MAX) { ++sample->transitions; }
    return true;
}

rmec_status_t rmec_motor_supervision_init(
    rmec_motor_supervision_t *service, const rmec_motor_supervision_config_t *devices,
    size_t count, uint32_t now_ms)
{
    if (!service || !devices || count == 0U || count > RMEC_MOTOR_SUPERVISION_MAX_DEVICES) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (service->initialized) { return RMEC_ERROR_BUSY; }
    for (size_t i = 0; i < count; ++i) {
        const rmec_motor_supervision_config_t *entry = &devices[i];
        if (entry->owner_key == 0U || entry->device_key == 0U ||
            entry->feedback_timeout_ms == 0U || entry->feedback_timeout_ms > INT32_MAX) {
            return RMEC_ERROR_INVALID_PARAM;
        }
        for (size_t j = 0; j < i; ++j) {
            if (devices[j].owner_key == entry->owner_key && devices[j].device_key == entry->device_key) {
                return RMEC_ERROR_INVALID_PARAM;
            }
        }
    }
    for (size_t i = 0; i < count; ++i) {
        service->devices[i] = devices[i];
        service->snapshots[i] = (rmec_motor_supervision_snapshot_t){
            .owner_key = devices[i].owner_key, .device_key = devices[i].device_key,
            .changed_ms = now_ms,
        };
    }
    service->initialized_ms = now_ms;
    service->count = count;
    service->initialized = true;
    return RMEC_OK;
}

rmec_status_t rmec_motor_supervision_deinit(rmec_motor_supervision_t *service)
{
    if (!service) { return RMEC_ERROR_INVALID_PARAM; }
    if (!service->initialized) { return RMEC_ERROR_NOT_INITIALIZED; }
    *service = (rmec_motor_supervision_t){0};
    return RMEC_OK;
}

rmec_status_t rmec_motor_supervision_note_feedback(
    rmec_motor_supervision_t *service, uint16_t owner_key,
    uint16_t device_key, uint32_t sample_ms, uint32_t now_ms, bool *transitioned)
{
    if (!service || !transitioned) { return RMEC_ERROR_INVALID_PARAM; }
    size_t i;
    const rmec_status_t status = lookup(service, owner_key, device_key, &i);
    if (status != RMEC_OK) { return status; }
    if (service->transport_lost[i]) { return RMEC_ERROR_BUSY; }

    const uint32_t age = now_ms - sample_ms;
    if (age > INT32_MAX) { return RMEC_ERROR_INVALID_PARAM; }
    rmec_motor_supervision_snapshot_t *sample = &service->snapshots[i];
    if (age >= service->devices[i].feedback_timeout_ms ||
        (service->has_feedback[i] && !later(sample_ms, sample->last_valid_sample_ms)) ||
        (service->has_recovery_barrier[i] && !later(sample_ms, service->recovery_barrier_ms[i])) ||
        (!service->has_feedback[i] && !service->has_recovery_barrier[i] &&
         sample_ms != service->initialized_ms && !later(sample_ms, service->initialized_ms))) {
        return RMEC_ERROR_TIMEOUT;
    }
    sample->last_valid_sample_ms = sample_ms;
    service->has_feedback[i] = true;
    service->has_recovery_barrier[i] = false;
    *transitioned = transition(sample, RMEC_MOTOR_SUPERVISION_ONLINE,
                                RMEC_MOTOR_SUPERVISION_REASON_NONE, now_ms);
    return RMEC_OK;
}

static void set_barrier(rmec_motor_supervision_t *service, size_t i, uint32_t now_ms)
{
    service->has_recovery_barrier[i] = true;
    service->recovery_barrier_ms[i] = now_ms;
}

rmec_status_t rmec_motor_supervision_invalidate(
    rmec_motor_supervision_t *service, uint16_t owner_key, uint16_t device_key,
    rmec_motor_supervision_reason_t reason, uint32_t now_ms, bool *transitioned)
{
    if (!service || !transitioned || (reason != RMEC_MOTOR_SUPERVISION_INVALID_FEEDBACK &&
                                      reason != RMEC_MOTOR_SUPERVISION_DEVICE_FAULT)) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    size_t i;
    const rmec_status_t status = lookup(service, owner_key, device_key, &i);
    if (status != RMEC_OK) { return status; }
    set_barrier(service, i, now_ms);
    if (service->transport_lost[i]) { reason = RMEC_MOTOR_SUPERVISION_TRANSPORT_LOST; }
    *transitioned = transition(&service->snapshots[i], RMEC_MOTOR_SUPERVISION_OFFLINE, reason, now_ms);
    return RMEC_OK;
}

rmec_status_t rmec_motor_supervision_poll(
    rmec_motor_supervision_t *service, uint16_t owner_key,
    uint32_t now_ms, bool transport_lost, uint32_t *transition_mask)
{
    if (!service || !transition_mask) { return RMEC_ERROR_INVALID_PARAM; }
    if (!service->initialized) { return RMEC_ERROR_NOT_INITIALIZED; }
    uint32_t changed = 0U;
    bool found = false;
    for (size_t i = 0; i < service->count; ++i) {
        if (service->devices[i].owner_key != owner_key) { continue; }
        found = true;
        rmec_motor_supervision_snapshot_t *sample = &service->snapshots[i];
        if (service->transport_lost[i] != transport_lost) {
            service->transport_lost[i] = transport_lost;
            set_barrier(service, i, now_ms);
            if (transport_lost && transition(sample, RMEC_MOTOR_SUPERVISION_OFFLINE,
                                             RMEC_MOTOR_SUPERVISION_TRANSPORT_LOST, now_ms)) {
                changed |= UINT32_C(1) << i;
            }
        } else if (sample->state != RMEC_MOTOR_SUPERVISION_OFFLINE) {
            const bool has_feedback = service->has_feedback[i];
            const uint32_t reference = has_feedback ? sample->last_valid_sample_ms : service->initialized_ms;
            const uint32_t timeout = service->devices[i].feedback_timeout_ms;
            if (now_ms - reference >= timeout) {
                const uint32_t deadline = reference + timeout;
                const rmec_motor_supervision_reason_t reason = has_feedback ?
                    RMEC_MOTOR_SUPERVISION_FEEDBACK_TIMEOUT : RMEC_MOTOR_SUPERVISION_NO_FEEDBACK;
                set_barrier(service, i, deadline);
                if (transition(sample, RMEC_MOTOR_SUPERVISION_OFFLINE, reason, deadline)) {
                    changed |= UINT32_C(1) << i;
                }
            }
        }
    }
    if (!found) { return RMEC_ERROR_INVALID_PARAM; }
    *transition_mask = changed;
    return RMEC_OK;
}

rmec_status_t rmec_motor_supervision_snapshot(
    const rmec_motor_supervision_t *service, uint16_t owner_key,
    uint16_t device_key, rmec_motor_supervision_snapshot_t *snapshot)
{
    if (!service || !snapshot) { return RMEC_ERROR_INVALID_PARAM; }
    size_t i;
    const rmec_status_t status = lookup(service, owner_key, device_key, &i);
    if (status == RMEC_OK) { *snapshot = service->snapshots[i]; }
    return status;
}
