#include "rmec_referee.h"
#include <string.h>

static uint16_t le16(const uint8_t *data)
{
    return (uint16_t)(data[0] | ((uint16_t)data[1] << 8));
}

/* Four reflected 0x8c steps per lookup. Keep the checks at header arrival,
 * frame completion and every candidate encountered during resynchronization. */
static uint8_t header_crc8(const uint8_t *header)
{
    static const uint8_t nibble[16] = {
        0x00, 0x9d, 0x23, 0xbe, 0x46, 0xdb, 0x65, 0xf8,
        0x8c, 0x11, 0xaf, 0x32, 0xca, 0x57, 0xe9, 0x74
    };
    uint8_t crc = 0xffU;
    for (size_t i = 0; i < 4U; ++i) {
        crc ^= header[i];
        crc = (uint8_t)((crc >> 4) ^ nibble[crc & 15U]);
        crc = (uint8_t)((crc >> 4) ^ nibble[crc & 15U]);
    }
    return crc;
}

/* Fold one reflected 0x8408 byte at a time, with no final XOR. */
static uint16_t frame_crc16(const uint8_t *data, size_t size)
{
    uint16_t crc = 0xffffU;
    for (size_t i = 0; i < size; ++i) {
        uint8_t x = (uint8_t)(crc ^ data[i]);
        x ^= (uint8_t)(x << 4);
        crc = (uint16_t)((crc >> 8) ^ (x << 8) ^ (x << 3) ^ (x >> 4));
    }
    return crc;
}

static unsigned int accept(rmec_referee_t *rx, unsigned int payload, uint32_t now)
{
    const uint16_t command = le16(&rx->frame[5]);
    const uint8_t *data = &rx->frame[7];
    if (command == 0x0201U && payload == 13U) {
        rx->limit_w = le16(&data[10]);
        rx->enabled = (data[12] & 2U) != 0U;
        rx->state_ms = now;
        rx->state_seen = true;
        if (!rx->enabled) { rx->feed_constraints |= RMEC_REFEREE_OUTPUT_DISABLED; }
        if (rx->limit_w == 0U) { rx->feed_constraints |= RMEC_REFEREE_ZERO_LIMIT; }
        return RMEC_REFEREE_STATE;
    } else if (command == 0x0202U && payload == 16U) {
        _Static_assert(sizeof(float) == 4, "Referee wire float requires binary32");
        const uint32_t bits = le16(&data[4]) | ((uint32_t)le16(&data[6]) << 16);
        float power;
        memcpy(&power, &bits, sizeof power);
        if (!(power >= 0.0f && power <= 2000.0f)) { ++rx->rejected; return 0; }
        rx->power_w = power;
        rx->buffer_j = le16(&data[8]);
        rx->power_ms = now;
        rx->power_seen = true;
        if (rx->buffer_j == 0U) { rx->feed_constraints |= RMEC_REFEREE_EMPTY_BUFFER; }
        return RMEC_REFEREE_POWER;
    }
    return 0;
}


void rmec_referee_expire_partial(rmec_referee_t *rx, uint32_t now)
{
    if (rx->used && now - rx->byte_ms >= 30U) {
        ++rx->rejected;
        rx->used = 0;
    }
}

unsigned int rmec_referee_feed(rmec_referee_t *rx, uint8_t byte, uint32_t now)
{
    rx->feed_constraints = 0;
    rmec_referee_expire_partial(rx, now);
    if (rx->used == 0U && byte != 0xa5U) { return 0; }
    rx->byte_ms = now;
    rx->stamps[rx->used] = now;
    rx->frame[rx->used++] = byte;
    /* A retained header already passed CRC8. Recheck on completion and
     * always validate a new candidate found by the resync loop below. */
    if (rx->used > 5U) {
        const unsigned int total = le16(&rx->frame[1]) + 9U;
        if (total <= sizeof rx->frame && rx->used < total) { return 0; }
    }
    unsigned int accepted = 0;
    while (rx->used >= 5U) {
        const unsigned int payload = le16(&rx->frame[1]);
        const unsigned int total = payload + 9U;
        unsigned int skip = 1;
        if (total <= sizeof rx->frame && header_crc8(rx->frame) == rx->frame[4]) {
            if (rx->used < total) { return accepted; }
            if (frame_crc16(rx->frame, total - 2U) == le16(&rx->frame[total - 2U])) {
                accepted |= accept(rx, payload, rx->stamps[total - 1U]);
                skip = total;
            }
        }
        if (skip == 1U) { ++rx->rejected; }
        /* A truncated candidate may have consumed the next frame's SOF. */
        while (skip < rx->used && rx->frame[skip] != 0xa5U) { ++skip; }
        rx->used = (uint8_t)(rx->used - skip);
        if (!rx->used) { break; }
        memmove(rx->frame, rx->frame + skip, rx->used);
        memmove(rx->stamps, rx->stamps + skip, rx->used * sizeof rx->stamps[0]);
    }
    return accepted;
}
