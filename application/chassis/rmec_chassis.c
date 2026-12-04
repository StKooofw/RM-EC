#include "rmec_chassis.h"
#include "rmec_message_center.h"
#include <math.h>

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
    const uint32_t low = (uint32_t)packet[0] | ((uint32_t)packet[1] << 8) |
                         ((uint32_t)packet[2] << 16) | ((uint32_t)packet[3] << 24);
    const uint32_t high = ((uint32_t)packet[2] >> 6) | ((uint32_t)packet[3] << 2) |
                          ((uint32_t)packet[4] << 10) | ((uint32_t)packet[5] << 18);
    const int channels[] = {(int)(low & 2047U) - 1024, (int)((low >> 11) & 2047U) - 1024,
                            (int)(high & 2047U) - 1024, (int)((high >> 11) & 2047U) - 1024};
    const unsigned int switch_a = (packet[5] >> 4) & 3U;
    const unsigned int switch_b = packet[5] >> 6;
    for (unsigned int i = 0; i < 4U; ++i) {
        if (channels[i] < -660 || channels[i] > 660 || switch_a == 0U || switch_b == 0U) {
            ++chassis->rejected;
            return false;
        }
    }
    const rmec_robot_command_t command = {
        .forward_m_s = channels[1] * (0.05f / 660.0f),
        .left_m_s = -channels[0] * (0.05f / 660.0f),
        .yaw_rad_s = -channels[2] * (0.15f / 660.0f),
        .received_ms = now, .enabled = switch_b == 1U,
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
    /* X rollers. Motor RPM uses M3508 19:1 assumed reduction and 50 mm wheel radius. */
    for (unsigned int i = 0; i < 4U; ++i) { rpm[i] = 0; }
    const float rotation = (half_length + half_width) * command->yaw_rad_s;
    const float x = command->forward_m_s;
    const float y = command->left_m_s;
    const float speed[] = {x-y-rotation, x+y+rotation, x+y-rotation, x-y+rotation};
    const float conversion = reduction * 60.0f / (6.2831853f * radius);
    if (!isfinite(conversion) || conversion <= 0.0f) { return false; }
    float motor_rpm[4];
    float peak = 300.0f;
    for (unsigned int i = 0; i < 4U; ++i) {
        motor_rpm[i] = speed[i] * conversion;
        if (!isfinite(motor_rpm[i])) { return false; }
        const float absolute = fabsf(motor_rpm[i]);
        if (absolute > peak) { peak = absolute; }
    }
    for (unsigned int i = 0; i < 4U; ++i) {
        rpm[i] = (int16_t)(motor_rpm[i] * (300.0f / peak));
    }
    return true;
}
