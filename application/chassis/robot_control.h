#ifndef RMEC_ROBOT_CONTROL_H
#define RMEC_ROBOT_CONTROL_H
#include "rmec_chassis.h"
#include "rmec_common_services.h"
#include "rmec_dji_motor.h"
#include "rmec_referee.h"
#include "rmec_motor.h"
#include "rmec_can_rx.h"

typedef struct {
    uint8_t id;
    int8_t direction;
    rmec_pid_t gains;
    rmec_dji_model_t model; /* Zero/default is C620. */
} rmec_wheel_config_t;
typedef struct {
    float radius, half_length, half_width, reduction;
    float forward_scale, left_scale, yaw_scale;
    rmec_wheel_config_t wheels[4]; /* left front, right front, left rear, right rear */
} rmec_robot_config_t;
extern const rmec_robot_config_t rmec_robot_bench_config, rmec_robot_fixture_config;
enum { RMEC_ROBOT_REFEREE_TIMEOUT_MS = 500 };
/* Debugger view and pending requests are indexed by configured wheel order.
 * The L4 adapter owns translation between wheel keys and DJI bus slots. */
typedef struct {
    rmec_dji_group_set_t group_set;
    rmec_dji_feedback_t feedback[4];
    rmec_daemon_t watchdogs[4];
    int16_t requests[4];
} rmec_robot_motor_observations_t;

typedef struct {
    const rmec_robot_config_t *config;
    rmec_robot_command_t storage, command;
    rmec_topic_t topic;
    rmec_subscription_t cursor;
    rmec_daemon_t remote, referee_status, referee_power;
    struct {
        uint16_t limit_w, buffer_j;
        float power_w;
        bool enabled;
    } referee;
    rmec_event_log_t log;
    rmec_robot_motor_observations_t motors;
    rmec_motor_t wheel_motor[4];
    rmec_can_frame_t safe_motor_frames[RMEC_DJI_GROUP_COUNT];
    int16_t target_rpm[4];
    float scale;
    bool inhibit;
} rmec_robot_control_t;
bool rmec_robot_init(rmec_robot_control_t *robot, const rmec_robot_config_t *config);
void rmec_robot_poll_inputs(rmec_robot_control_t *robot, uint32_t now, bool gap);
void rmec_robot_motor_observe(rmec_robot_control_t *robot, unsigned int wheel,
                              rmec_dji_feedback_t feedback, uint32_t stamp);
void rmec_robot_motor_offline(rmec_robot_control_t *robot, unsigned int wheel, uint32_t now);
bool rmec_robot_motor_frames(const rmec_robot_control_t *robot, bool enabled,
                             rmec_can_frame_t frames[2]);
/* Direct-feedback entry points for the independent motor bench and Host fixtures. */
void rmec_robot_poll(rmec_robot_control_t *robot, uint32_t now, bool gap);
bool rmec_robot_motor_receive(rmec_robot_control_t *robot, const rmec_can_frame_t *frame, uint32_t now);
rmec_status_t rmec_robot_read_can(rmec_robot_control_t *robot, const rmec_can_port_t *can,
                                  rmec_can_rx_t *rx, uint32_t now);
bool rmec_robot_remote(rmec_robot_control_t *robot, const uint8_t packet[18], uint32_t stamp);
void rmec_robot_poll_remote(rmec_robot_control_t *robot, uint32_t now, bool gap);
/* Each consumer owns a zero-initialized cursor and its associated command.
 * Call from the owner task. NEW copies, SAME keeps the cached command, and
 * EMPTY or STALE clears the command and its permission. */
rmec_topic_result_t rmec_robot_read_command(const rmec_robot_control_t *robot,
                                            rmec_subscription_t *cursor,
                                            rmec_robot_command_t *command, uint32_t now);
void rmec_robot_publish_referee(rmec_robot_control_t *robot, const rmec_referee_t *sample,
                                unsigned int accepted, uint32_t now);
void rmec_robot_invalidate_remote(rmec_robot_control_t *robot, uint32_t now);
void rmec_robot_invalidate_referee(rmec_robot_control_t *robot, uint32_t now);
/* The Robot task checks supervision before computing and again before sending. */
bool rmec_robot_control_step(rmec_robot_control_t *robot, uint32_t now, uint32_t elapsed,
                             bool armed, rmec_can_frame_t frames[2]);
bool rmec_robot_step(rmec_robot_control_t *robot, uint32_t now, uint32_t elapsed,
                     bool armed, rmec_can_frame_t frames[2]);
#endif
