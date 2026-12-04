#ifndef RMEC_CHASSIS_H
#define RMEC_CHASSIS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { RMEC_REMOTE_PACKET = 20, RMEC_CHASSIS_EVENTS = 16, RMEC_REMOTE_TIMEOUT_MS = 100 };
typedef struct {
    float forward_m_s, left_m_s, yaw_rad_s;
    uint32_t received_ms;
    bool enabled;
} rmec_robot_command_t;
typedef enum { RMEC_WAITING, RMEC_ONLINE, RMEC_LOST } rmec_link_state_t;
typedef struct {
    uint32_t ms;
    uint8_t source; /* 0 remote, 1..4 motors. */
    rmec_link_state_t state;
} rmec_chassis_event_t;
typedef struct {
    rmec_robot_command_t latest;
    bool ready;
    rmec_link_state_t links[5];
    rmec_chassis_event_t events[RMEC_CHASSIS_EVENTS];
    uint32_t next_event, rejected;
} rmec_chassis_t;

uint16_t rmec_remote_crc(const uint8_t *data, size_t size);
bool rmec_chassis_ingest_dbus(rmec_chassis_t *chassis, const uint8_t packet[18], uint32_t now);
bool rmec_chassis_ingest(rmec_chassis_t *chassis, const uint8_t *packet, size_t size, uint32_t now);
void rmec_chassis_link(rmec_chassis_t *chassis, uint8_t source, rmec_link_state_t state, uint32_t now);
bool rmec_chassis_targets(rmec_chassis_t *chassis, uint32_t now, int16_t rpm[4]);
void rmec_chassis_mix(const rmec_robot_command_t *command, int16_t rpm[4]);
void rmec_chassis_mix_geometry(const rmec_robot_command_t *command, float radius,
                               float half_length, float half_width, float reduction, int16_t rpm[4]);
/* Returns false and clears all targets if the kinematics cannot be evaluated safely. */
bool rmec_chassis_mix_geometry_checked(const rmec_robot_command_t *command, float radius,
                                       float half_length, float half_width, float reduction,
                                       int16_t rpm[4]);
#endif
