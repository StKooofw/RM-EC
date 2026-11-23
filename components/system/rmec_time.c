#include "rmec_time.h"

uint32_t rmec_time_now_ms(const rmec_time_source_t *source)
{
    return source->now_ms();
}

uint32_t rmec_time_elapsed_ms(const rmec_time_source_t *source, uint32_t start_ms)
{
    return rmec_time_now_ms(source) - start_ms;
}

void rmec_delay_ms(const rmec_time_source_t *source, uint32_t duration_ms)
{
    if (duration_ms != 0U) {
        source->delay_ms(duration_ms);
    }
}
