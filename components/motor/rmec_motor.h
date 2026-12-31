#ifndef RMEC_MOTOR_H
#define RMEC_MOTOR_H
#include "rmec_pid.h"
#include "rmec_status.h"
#include <stdint.h>

typedef enum { RMEC_MOTOR_EFFORT, RMEC_MOTOR_SPEED, RMEC_MOTOR_POSITION } rmec_motor_mode_t;
typedef enum { RMEC_MOTOR_CURRENT_COUNTS, RMEC_MOTOR_VOLTAGE_COUNTS } rmec_motor_effort_unit_t;
typedef struct {
    uint32_t modes; /* Bit indexed by rmec_motor_mode_t. */
    rmec_motor_effort_unit_t effort_unit;
    uint16_t effort_limit, counts_per_turn;
} rmec_motor_capabilities_t;

typedef struct {
    rmec_motor_capabilities_t capabilities;
    rmec_pid_t speed_pid;
    uint32_t feedback_ms, timeout_ms, max_encoder_gap_ms;
    int64_t position_counts;
    int16_t speed_rpm;
    uint16_t angle;
    float position_kp, position_max_rpm, position_effort_limit;
    rmec_motor_mode_t last_mode;
    bool mode_active, position_zeroed;
    bool online, enabled, position_valid, has_feedback;
} rmec_motor_t;

/* Single owner. Speed is motor-shaft RPM, effort uses the backend's raw units.
 * A valid encoder interval requires actual travel strictly below half a turn.
 * The caller selects max_encoder_gap_ms from its speed bound. */
rmec_status_t rmec_motor_init(rmec_motor_t *motor, rmec_motor_capabilities_t capabilities,
                              rmec_pid_t gains, uint32_t timeout_ms, uint32_t max_encoder_gap_ms);
void rmec_motor_check_feedback(rmec_motor_t *motor, uint32_t now, bool transport_lost);
/* Invalid angles do not refresh feedback. Timeout still applies at now. */
rmec_status_t rmec_motor_feedback(rmec_motor_t *motor, uint16_t angle, int16_t rpm, uint32_t now);
/* Explicitly establish a new relative position origin from the current sample. */
rmec_status_t rmec_motor_zero_position(rmec_motor_t *motor);
rmec_status_t rmec_motor_enable(rmec_motor_t *motor, bool enabled);
/* Output is always zero on rejection. Use the integer position entry below. */
rmec_status_t rmec_motor_command(rmec_motor_t *motor, rmec_motor_mode_t mode, float target,
                                 float dt_s, float effort_limit, int16_t *output);
/* Configure while disabled. kp is shaft RPM per encoder count. Configuration
 * invalidates the position origin. Limits apply in both directions. */
rmec_status_t rmec_motor_configure_position(rmec_motor_t *motor, float kp, float max_rpm, float effort_limit);
/* Target is signed motor-shaft counts relative to the explicit zero. Call
 * check_feedback with current time before computing output each cycle.
 * A non-finite speed request disables the motor before speed limiting. */
rmec_status_t rmec_motor_command_position(rmec_motor_t *motor, int64_t target_counts,
                                          float dt_s, float effort_limit, int16_t *output);
#endif
