#ifndef RMEC_CRC_H
#define RMEC_CRC_H
#include <stddef.h>
#include <stdint.h>

/* Reflected, no final XOR. DJI CRC8 uses FF/8C and CRC16 uses FFFF/8408. */
static inline uint16_t rmec_crc_reflected(const uint8_t *data, size_t size,
                                          uint16_t initial, uint16_t polynomial)
{
    uint16_t value = initial;
    for (size_t i = 0; i < size; ++i) {
        value ^= data[i];
        for (unsigned int bit = 0; bit < 8U; ++bit) {
            value = (uint16_t)((value >> 1) ^ ((value & 1U) ? polynomial : 0U));
        }
    }
    return value;
}
#endif
