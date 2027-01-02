#include "rmec_chassis.h"
#include "rmec_dbus.h"
#include "rmec_mecanum.h"
#include "rmec_message_center.h"

uint16_t rmec_remote_crc(const uint8_t *data, size_t size)
{
    uint16_t crc = 0xffffU;
    for (size_t i = 0; i < size; ++i) {
        crc ^= (uint16_t)((uint16_t)data[i] << 8);
        for (unsigned int bit = 0; bit < 8U; ++bit) {
            crc = (uint16_t)((crc << 1) ^ ((crc & 0x8000U) ? 0x1021U : 0U));
        }
    }
    return crc;
}

void rmec_chassis_link(rmec_chassis_t *chassis, uint8_t source, rmec_link_state_t state, uint32_t now)
{
    if (chassis->links[source] != state) {
        chassis->links[source] = state;
        chassis->events[chassis->next_event % RMEC_CHASSIS_EVENTS] =
            (rmec_chassis_event_t){now, source, state};
        ++chassis->next_event;
    }
}

bool rmec_chassis_ingest_dbus(rmec_chassis_t *chassis, const uint8_t packet[18], uint32_t now)
{
    rmec_dbus_t input;
    if (!rmec_dbus_decode(packet, 18U, &input)) {
        ++chassis->rejected;
        return false;
    }
    const rmec_robot_command_t command = {
        .forward_m_s = input.channel[1] * (0.05f / 660.0f),
        .left_m_s = -input.channel[0] * (0.05f / 660.0f),
        .yaw_rad_s = -input.channel[2] * (0.15f / 660.0f),
        .received_ms = now, .enabled = input.switch_right == 1U,
    };
    rmec_message_publish(&chassis->latest, &chassis->ready, &command, sizeof command);
    rmec_chassis_link(chassis, 0, RMEC_ONLINE, now);
    return true;
}

bool rmec_chassis_ingest(rmec_chassis_t *chassis, const uint8_t *packet, size_t size, uint32_t now)
{
    if (size != RMEC_REMOTE_PACKET || rmec_remote_crc(packet, 18U) !=
        ((uint16_t)packet[18] | ((uint16_t)packet[19] << 8))) {
        ++chassis->rejected;
        return false;
    }
    return rmec_chassis_ingest_dbus(chassis, packet, now);
}

bool rmec_chassis_targets(rmec_chassis_t *chassis, uint32_t now, int16_t rpm[4])
{
    for (unsigned int i = 0; i < 4U; ++i) { rpm[i] = 0; }
    rmec_robot_command_t command;
    if (!rmec_message_read(&chassis->latest, chassis->ready, &command, sizeof command)) { return false; }
    if (now - command.received_ms >= RMEC_REMOTE_TIMEOUT_MS) {
        rmec_chassis_link(chassis, 0, RMEC_LOST, now);
        return false;
    }
    if (!command.enabled) { return false; }
    rmec_chassis_mix(&command, rpm);
    return true;
}

void rmec_chassis_mix(const rmec_robot_command_t *command, int16_t rpm[4])
{
    rmec_chassis_mix_geometry(command, 0.05f, 0.18f, 0.16f, 19.0f, rpm);
    rpm[1] = -rpm[1];
    rpm[3] = -rpm[3];
}

void rmec_chassis_mix_geometry(const rmec_robot_command_t *command, float radius,
                               float half_length, float half_width, float reduction, int16_t rpm[4])
{
    (void)rmec_chassis_mix_geometry_checked(command, radius, half_length, half_width, reduction, rpm);
}

bool rmec_chassis_mix_geometry_checked(const rmec_robot_command_t *command, float radius,
                                       float half_length, float half_width, float reduction,
                                       int16_t rpm[4])
{
    const rmec_mecanum_geometry_t geometry = {radius, half_length, half_width, reduction};
    return rmec_mecanum_inverse(geometry, command->forward_m_s, command->left_m_s,
                                 command->yaw_rad_s, 300, rpm);
}
