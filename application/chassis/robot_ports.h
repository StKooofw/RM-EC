#ifndef RMEC_ROBOT_PORTS_H
#define RMEC_ROBOT_PORTS_H
#include "rmec_can.h"
#include "rmec_time.h"
#include "robot_control.h"
typedef struct {
    const rmec_time_source_t *time;
    const rmec_can_port_t *can;
    void (*start_input)(void);
    bool (*dbus_read)(uint8_t frame[18], uint32_t *stamp);
    bool (*referee_read)(uint8_t *byte, uint32_t *stamp, bool *gap);
} rmec_robot_ports_t;
enum { RMEC_ROBOT_REFEREE_DRAIN_LIMIT = 384 };
typedef struct {
    uint32_t max_age_ms, stale_bytes, drain_limit_hits, stream_gaps;
} rmec_robot_input_stats_t;
void rmec_robot_read_input(rmec_robot_control_t *robot, const rmec_robot_ports_t *ports,
                           bool scheduler_gap, rmec_robot_input_stats_t *stats);
bool rmec_robot_create_task(const rmec_robot_ports_t *ports, const rmec_robot_config_t *config, bool silent);
#endif
