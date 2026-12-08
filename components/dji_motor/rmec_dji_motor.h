#ifndef RMEC_DJI_MOTOR_H
#define RMEC_DJI_MOTOR_H
#include "rmec_can.h"
#include <stddef.h>

typedef struct {
    uint16_t angle;
    int16_t rpm, current;
    uint8_t temperature;
} rmec_dji_feedback_t;

#include "../algorithms/rmec_pid.h"
typedef rmec_pid_t rmec_motor_pid_t;

bool rmec_dji_feedback(const rmec_can_frame_t *frame, uint8_t motor, rmec_dji_feedback_t *feedback);
/* C620 group 1: motor IDs 1–4, command units +/-16384. */
rmec_can_frame_t rmec_dji_command(const int16_t current[4]);
typedef enum { RMEC_DJI_C620, RMEC_DJI_C610 } rmec_dji_model_t;
typedef enum { RMEC_DJI_WAITING, RMEC_DJI_ONLINE, RMEC_DJI_TIMED_OUT } rmec_dji_state_t;
enum { RMEC_DJI_MOTOR_COUNT = 8 };
enum { RMEC_DJI_GROUP_COUNT = 2 };

typedef struct {
    uint8_t logical_key; /* Unique nonzero caller key in 1..8. */
    uint8_t motor_id;    /* Unique physical ID on this CAN bus in 1..8. */
    rmec_dji_model_t model;
} rmec_dji_group_device_t;

/* Immutable protocol binding for one physical CAN bus after initialization.
 * The caller owns storage and serializes all access from its CAN task. */
typedef struct {
    rmec_dji_group_device_t devices[RMEC_DJI_MOTOR_COUNT];
    uint8_t count;
    uint8_t group_mask;
} rmec_dji_group_set_t;

/* Zero-initialize set before calling init. Configure 1..8 unique logical keys
 * and physical IDs using C610/C620 models. Failure leaves set unchanged and
 * returns INVALID_PARAM, or BUSY when already configured. */
rmec_status_t rmec_dji_group_set_init(rmec_dji_group_set_t *set,
                                      const rmec_dji_group_device_t *devices, size_t count);
/* Bit 0 means IDs 1..4 are configured, bit 1 means IDs 5..8 are configured.
 * A null or uninitialized set returns zero. */
uint8_t rmec_dji_group_set_mask(const rmec_dji_group_set_t *set);
/* Decode only configured feedback IDs. False covers unrelated, unconfigured,
 * malformed frames or invalid pointers, and leaves outputs unchanged. */
bool rmec_dji_group_set_decode(const rmec_dji_group_set_t *set, const rmec_can_frame_t *frame,
                               uint8_t *logical_key, rmec_dji_feedback_t *feedback);
/* Requests are indexed by logical_key - 1. A disabled group encodes zero for
 * every slot, including configured and unconfigured devices. group_index 0
 * encodes IDs 1..4 and index 1 encodes IDs 5..8. Request count must cover all
 * configured logical keys. Errors leave frame unchanged. */
rmec_status_t rmec_dji_group_set_encode(const rmec_dji_group_set_t *set, uint8_t group_index,
                                        const int16_t *requests, size_t request_count, bool enabled,
                                        rmec_can_frame_t *frame);

typedef struct {
    rmec_dji_model_t model;
    rmec_dji_feedback_t feedback;
    rmec_dji_state_t state;
    uint32_t feedback_ms, event_ms, timeouts, recoveries;
} rmec_dji_slot_t;

/* Zero-initialize one bank per bus. Set each slot's model before receiving. */
typedef struct {
    rmec_dji_slot_t slots[RMEC_DJI_MOTOR_COUNT];
    uint32_t rejected;
} rmec_dji_bank_t;

/* Update before draining RX each cycle. A transport gap expires every online slot. */
void rmec_dji_update(rmec_dji_bank_t *bank, uint32_t now, uint32_t timeout_ms, bool transport_gap);
bool rmec_dji_accept(rmec_dji_bank_t *bank, const rmec_can_frame_t *frame, uint32_t now);
bool rmec_dji_group_command(uint8_t first_id, const rmec_dji_model_t models[4],
                            const int16_t current[4], rmec_can_frame_t *frame);
/* Legacy GM6020 voltage command. Use a dedicated bus to avoid C610/C620 ID collisions. */
bool rmec_gm6020_feedback(const rmec_can_frame_t *frame, uint8_t id, rmec_dji_feedback_t *feedback);
bool rmec_gm6020_voltage(uint8_t first_id, const int16_t voltage[4], rmec_can_frame_t *frame);
/* The caller supplies elapsed control time in seconds. Stale feedback resets PID. */
int16_t rmec_motor_current(rmec_motor_pid_t *pid, int16_t target_rpm, int16_t measured_rpm,
                           float dt, bool fresh);
#endif
