#ifndef RMEC_CPU_WINDOW_H
#define RMEC_CPU_WINDOW_H
#include <stdint.h>
/* UINT32_MAX denotes a missing or inconsistent window. */
static inline uint32_t rmec_cpu_permille(uint64_t current, uint64_t previous, uint64_t window)
{
    const uint64_t delta = current - previous;
    if (!window || delta > window || delta > UINT64_MAX / 1000U) { return UINT32_MAX; }
    return (uint32_t)(delta * 1000U / window);
}
#endif
