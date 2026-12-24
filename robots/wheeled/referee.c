#include "referee.h"
#include "rmec_power_limit.h"

float rmec_referee_scale(const rmec_referee_t *rx, uint32_t now)
{
    if (!rx->state_seen || !rx->power_seen || !rx->enabled ||
        now - rx->state_ms >= 500U || now - rx->power_ms >= 500U) { return 0.0f; }
    return rmec_power_effort_scale(0.9f * rx->limit_w, rx->power_w, rx->buffer_j, 20.0f);
}
