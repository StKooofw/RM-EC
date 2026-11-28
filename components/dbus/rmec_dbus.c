#include "rmec_dbus.h"

static uint16_t word(const uint8_t *bytes)
{
    return (uint16_t)(bytes[0] | ((uint16_t)bytes[1] << 8));
}

static int16_t mouse_axis(const uint8_t *bytes)
{
    const int32_t raw = word(bytes);
    return (int16_t)(raw <= INT16_MAX ? raw : raw - 65536);
}

bool rmec_dbus_decode(const uint8_t *packet, size_t size, rmec_dbus_t *output)
{
    if (size != 18U || packet == NULL || output == NULL) {
        return false;
    }
    const uint32_t low = (uint32_t)packet[0] | ((uint32_t)packet[1] << 8) |
                         ((uint32_t)packet[2] << 16) | ((uint32_t)packet[3] << 24);
    const uint32_t high = ((uint32_t)packet[2] >> 6) | ((uint32_t)packet[3] << 2) |
                          ((uint32_t)packet[4] << 10) | ((uint32_t)packet[5] << 18);
    const rmec_dbus_t decoded = {
        .channel = {(int16_t)((int)(low & 2047U) - 1024), (int16_t)((int)((low >> 11) & 2047U) - 1024),
                    (int16_t)((int)(high & 2047U) - 1024), (int16_t)((int)((high >> 11) & 2047U) - 1024)},
        .switch_left = (packet[5] >> 4) & 3U, .switch_right = packet[5] >> 6,
        .mouse_x = mouse_axis(packet + 6), .mouse_y = mouse_axis(packet + 8),
        .mouse_z = mouse_axis(packet + 10),
        .mouse_left = packet[12] == 1U, .mouse_right = packet[13] == 1U,
        .keyboard = word(packet + 14), .tail_raw = word(packet + 16),
        .yuelu_dial = (int16_t)((int)(word(packet + 16) & 2047U) - 1024),
    };
    if (decoded.switch_left == 0U || decoded.switch_right == 0U ||
        packet[12] > 1U || packet[13] > 1U) {
        return false;
    }
    for (unsigned int i = 0; i < 4U; ++i) {
        if (decoded.channel[i] < -660 || decoded.channel[i] > 660) {
            return false;
        }
    }
    *output = decoded;
    return true;
}
