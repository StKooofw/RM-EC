#ifndef RMEC_MOTOR_SUPERVISION_H
#define RMEC_MOTOR_SUPERVISION_H

#include "rmec_status.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { RMEC_MOTOR_SUPERVISION_MAX_DEVICES = 16 };

typedef enum {
    RMEC_MOTOR_SUPERVISION_WAITING = 0,
    RMEC_MOTOR_SUPERVISION_ONLINE,
    RMEC_MOTOR_SUPERVISION_OFFLINE
} rmec_motor_supervision_state_t;

typedef enum {
    RMEC_MOTOR_SUPERVISION_REASON_NONE = 0,
    RMEC_MOTOR_SUPERVISION_NO_FEEDBACK,
    RMEC_MOTOR_SUPERVISION_FEEDBACK_TIMEOUT,
    RMEC_MOTOR_SUPERVISION_TRANSPORT_LOST,
    RMEC_MOTOR_SUPERVISION_INVALID_FEEDBACK,
    RMEC_MOTOR_SUPERVISION_DEVICE_FAULT
} rmec_motor_supervision_reason_t;

typedef struct {
    uint16_t owner_key;
    uint16_t device_key;
    uint32_t feedback_timeout_ms;
} rmec_motor_supervision_config_t;

typedef struct {
    uint16_t owner_key;
    uint16_t device_key;
    uint32_t last_valid_sample_ms;
    uint32_t changed_ms;
    rmec_motor_supervision_state_t state;
    rmec_motor_supervision_reason_t reason;
    uint32_t transitions;
} rmec_motor_supervision_snapshot_t;

/* Zero-initialize before first use. One caller serializes all operations.
 * Timestamps share a modulo-2^32 clock with comparison intervals below half a cycle.
 * Configuration is copied. Failures preserve the instance and output arguments. */
typedef struct {
    rmec_motor_supervision_config_t devices[RMEC_MOTOR_SUPERVISION_MAX_DEVICES];
    rmec_motor_supervision_snapshot_t snapshots[RMEC_MOTOR_SUPERVISION_MAX_DEVICES];
    uint32_t initialized_ms;
    uint32_t recovery_barrier_ms[RMEC_MOTOR_SUPERVISION_MAX_DEVICES];
    bool has_feedback[RMEC_MOTOR_SUPERVISION_MAX_DEVICES];
    bool has_recovery_barrier[RMEC_MOTOR_SUPERVISION_MAX_DEVICES];
    bool transport_lost[RMEC_MOTOR_SUPERVISION_MAX_DEVICES];
    size_t count;
    bool initialized;
} rmec_motor_supervision_t;

rmec_status_t rmec_motor_supervision_init(
    rmec_motor_supervision_t *service,
    const rmec_motor_supervision_config_t *devices, size_t count,
    uint32_t now_ms);
rmec_status_t rmec_motor_supervision_deinit(rmec_motor_supervision_t *service);
rmec_status_t rmec_motor_supervision_note_feedback(
    rmec_motor_supervision_t *service, uint16_t owner_key,
    uint16_t device_key, uint32_t sample_ms, uint32_t now_ms,
    bool *transitioned);
rmec_status_t rmec_motor_supervision_invalidate(
    rmec_motor_supervision_t *service, uint16_t owner_key,
    uint16_t device_key, rmec_motor_supervision_reason_t reason,
    uint32_t now_ms, bool *transitioned);
/* Bit i corresponds to the i-th entry of the copied configuration. */
rmec_status_t rmec_motor_supervision_poll(
    rmec_motor_supervision_t *service, uint16_t owner_key,
    uint32_t now_ms, bool transport_lost, uint32_t *transition_mask);
rmec_status_t rmec_motor_supervision_snapshot(
    const rmec_motor_supervision_t *service, uint16_t owner_key,
    uint16_t device_key, rmec_motor_supervision_snapshot_t *snapshot);

#endif
