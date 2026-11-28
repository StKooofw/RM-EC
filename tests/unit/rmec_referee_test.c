#include "referee.h"
#include <assert.h>
#include <stddef.h>
int main(void)
{
    static const uint8_t state[] = {0xa5,13,0,1,0x8d,1,2,0,0,0,0,0,0,0,0,0,0,80,0,2,0x75,0xfa};
    static const uint8_t power[] = {0xa5,16,0,1,0xd7,2,2,0,0,0,0,0,0,0xb4,0x42,10,0,0,0,0,0,0,0,0x8a,0xdc};
    rmec_referee_t rx = {0};
    for (size_t i = 0; i < sizeof state; ++i) { rmec_referee_feed(&rx, state[i], 1); }
    assert(rx.enabled && rx.limit_w == 80 && rmec_referee_scale(&rx, 1) == 0);
    for (size_t i = 0; i < sizeof power; ++i) { rmec_referee_feed(&rx, power[i], 2); }
    assert(rx.power_w == 90 && rx.buffer_j == 10);
    assert(rmec_referee_scale(&rx, 2) > .39f && rmec_referee_scale(&rx, 2) < .41f);
    for (size_t i = 0; i < sizeof power; ++i) { rmec_referee_feed(&rx, power[i] ^ (i == 24), 3); }
    assert(rx.rejected == 1 && rx.power_ms == 2);
    assert(rmec_referee_scale(&rx, 501) == 0);
    return 0;
}
