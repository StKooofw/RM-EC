#ifndef RMEC_FILTER_H
#define RMEC_FILTER_H
#include <stdbool.h>

typedef struct { float value; bool ready; } rmec_lowpass_t;

/* Caller supplies alpha in [0, 1]. Zero-initialize to seed from the first sample. */
static inline float rmec_lowpass_step(rmec_lowpass_t *filter, float sample, float alpha)
{
    if (!filter->ready) {
        filter->value = sample;
        filter->ready = true;
    } else {
        filter->value += alpha * (sample - filter->value);
    }
    return filter->value;
}
#endif
