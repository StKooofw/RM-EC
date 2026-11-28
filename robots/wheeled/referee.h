#ifndef RMEC_REFEREE_H
#define RMEC_REFEREE_H
#include <stdint.h>
#include <stdbool.h>
typedef struct {
    uint8_t frame[137], used;
    uint16_t limit_w, buffer_j;
    uint32_t state_ms, power_ms, rejected;
    float power_w;
    bool state_seen, power_seen, enabled;
} rmec_referee_t;
void rmec_referee_feed(rmec_referee_t *rx, uint8_t byte, uint32_t now);
float rmec_referee_scale(const rmec_referee_t *rx, uint32_t now);
#endif
