#ifndef RMEC_DM_MOTOR_H
#define RMEC_DM_MOTOR_H
#include "rmec_can.h"

typedef struct {
    uint16_t command_id, feedback_id;
    float position_max_rad, velocity_max_rad_s, torque_max_nm;
    uint32_t feedback_timeout_ms;
} rmec_dm_config_t;

typedef struct {
    float position_rad, velocity_rad_s, torque_nm;
    uint8_t header_raw, mos_temperature_raw, rotor_temperature_raw;
    uint32_t time_ms;
} rmec_dm_feedback_t;

/* Static storage, one task owns the instance and supplies a monotonic ms clock.
 * Initialize once before use. Poll periodically, including when no RX arrives. */
typedef struct {
    rmec_dm_config_t config;
    rmec_dm_feedback_t feedback;
    bool initialized, online, enabled, disable_pending;
} rmec_dm_motor_t;

rmec_status_t rmec_dm_init(rmec_dm_motor_t *motor, const rmec_dm_config_t *config);
rmec_status_t rmec_dm_receive(rmec_dm_motor_t *motor, const rmec_can_frame_t *frame, uint32_t now);
rmec_status_t rmec_dm_poll(rmec_dm_motor_t *motor, const rmec_can_port_t *can, uint32_t now);
rmec_status_t rmec_dm_enable(rmec_dm_motor_t *motor, const rmec_can_port_t *can, uint32_t now);
rmec_status_t rmec_dm_disable(rmec_dm_motor_t *motor, const rmec_can_port_t *can);
rmec_status_t rmec_dm_torque(rmec_dm_motor_t *motor, const rmec_can_port_t *can, uint32_t now, float torque_nm);
#endif
