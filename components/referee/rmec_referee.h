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
    uint8_t feed_constraints;
} rmec_referee_t;
enum { RMEC_REFEREE_STATE = 1, RMEC_REFEREE_POWER = 2 };
enum {
    RMEC_REFEREE_OUTPUT_DISABLED = 1,
    RMEC_REFEREE_ZERO_LIMIT = 2,
    RMEC_REFEREE_EMPTY_BUFFER = 4
};
/* Call periodically with the time sampled before observing an empty RX queue.
 * Only unfinished input expires. Previously decoded fields retain their timestamps. */
void rmec_referee_expire_partial(rmec_referee_t *rx, uint32_t now);
/* Returns updated fields. feed_constraints records constraints across all
 * frames decoded by this call, including frames recovered from bad framing. */
unsigned int rmec_referee_feed(rmec_referee_t *rx, uint8_t byte, uint32_t now);
#endif
