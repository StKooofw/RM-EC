#ifndef RMEC_REFEREE_H
#define RMEC_REFEREE_H
#include <stdint.h>
#include <stdbool.h>
typedef struct {
    uint8_t frame[137], used;
    uint32_t stamps[137];
    uint16_t limit_w, buffer_j;
    uint32_t byte_ms, state_ms, power_ms, rejected;
    float power_w;
    bool state_seen, power_seen, enabled;
} rmec_referee_t;
enum { RMEC_REFEREE_STATE = 1, RMEC_REFEREE_POWER = 2 };
unsigned int rmec_referee_feed(rmec_referee_t *rx, uint8_t byte, uint32_t now);
#endif
