#ifndef RMEC_TIME_H
#define RMEC_TIME_H

#include <stdint.h>

typedef struct {
    uint32_t (*now_ms)(void);
    void (*delay_ms)(uint32_t duration_ms);
} rmec_time_source_t;

/* Use an initialized source from foreground code. Millisecond counters wrap modulo 2^32. */
uint32_t rmec_time_now_ms(const rmec_time_source_t *source);
uint32_t rmec_time_elapsed_ms(const rmec_time_source_t *source, uint32_t start_ms);
void rmec_delay_ms(const rmec_time_source_t *source, uint32_t duration_ms);

#endif
