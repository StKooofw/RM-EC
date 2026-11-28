#include "referee.h"
#include <string.h>

static uint16_t le16(const uint8_t *data)
{
    return (uint16_t)(data[0] | ((uint16_t)data[1] << 8));
}

static unsigned int crc(const uint8_t *data, unsigned int size,
                        unsigned int value, unsigned int polynomial)
{
    for (unsigned int i = 0; i < size; ++i) {
        value ^= data[i];
        for (unsigned int j = 0; j < 8U; ++j) {
            value = (value >> 1) ^ ((value & 1U) != 0U ? polynomial : 0U);
        }
    }
    return value;
}

void rmec_referee_feed(rmec_referee_t *rx, uint8_t byte, uint32_t now)
{
    if (rx->used == 0U && byte != 0xa5U) { return; }
    rx->frame[rx->used++] = byte;
    if (rx->used < 5U) { return; }
    const unsigned int payload = le16(&rx->frame[1]);
    const unsigned int total = payload + 9U;
    if (total > sizeof rx->frame || crc(rx->frame, 4U, 0xffU, 0x8cU) != rx->frame[4]) {
        ++rx->rejected;
        rx->used = 0;
        return;
    }
    if (rx->used < total) { return; }
    rx->used = 0;
    if (crc(rx->frame, total - 2U, 0xffffU, 0x8408U) != le16(&rx->frame[total - 2U])) {
        ++rx->rejected;
        return;
    }
    const uint16_t command = le16(&rx->frame[5]);
    const uint8_t *data = &rx->frame[7];
    if (command == 0x0201U && payload == 13U) {
        rx->limit_w = le16(&data[10]);
        rx->enabled = (data[12] & 2U) != 0U;
        rx->state_ms = now;
        rx->state_seen = true;
    } else if (command == 0x0202U && payload == 16U) {
        _Static_assert(sizeof(float) == 4, "Referee wire float requires binary32");
        const uint32_t bits = le16(&data[4]) | ((uint32_t)le16(&data[6]) << 16);
        float power;
        memcpy(&power, &bits, sizeof power);
        if (!(power >= 0.0f && power <= 2000.0f)) { ++rx->rejected; return; }
        rx->power_w = power;
        rx->buffer_j = le16(&data[8]);
        rx->power_ms = now;
        rx->power_seen = true;
    }
}

float rmec_referee_scale(const rmec_referee_t *rx, uint32_t now)
{
    if (!rx->state_seen || !rx->power_seen || !rx->enabled || rx->limit_w == 0U ||
        now - rx->state_ms >= 500U || now - rx->power_ms >= 500U) { return 0.0f; }
    const float budget = 0.9f * (float)rx->limit_w;
    float scale = rx->power_w > budget ? budget / rx->power_w : 1.0f;
    if (rx->buffer_j < 20U) { scale *= (float)rx->buffer_j / 20.0f; }
    return scale;
}
