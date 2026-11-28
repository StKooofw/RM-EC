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
/* Zero is a no-op. Nonzero waits require an initialized source and its supported
 * foreground/task context. Never wait in an ISR or with the required tick masked. */
void rmec_delay_ms(const rmec_time_source_t *source, uint32_t duration_ms);

#endif
