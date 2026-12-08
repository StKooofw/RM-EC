#ifndef RMEC_POWER_LIMIT_H
#define RMEC_POWER_LIMIT_H
#include <math.h>

/* Scale actuator effort by a power budget (W) and an energy reserve (J).
 * The caller supplies source validity, freshness and application policy. */
static inline float rmec_power_effort_scale(float budget_w, float measured_w,
                                            float reserve_j, float full_reserve_j)
{
    if (!isfinite(budget_w) || budget_w <= 0.0f ||
        !isfinite(measured_w) || measured_w < 0.0f ||
        !isfinite(reserve_j) || reserve_j <= 0.0f ||
        !isfinite(full_reserve_j) || full_reserve_j <= 0.0f) {
        return 0.0f;
    }
    const float power_scale = measured_w > budget_w ? budget_w / measured_w : 1.0f;
    const float reserve_scale = reserve_j < full_reserve_j ? reserve_j / full_reserve_j : 1.0f;
    return power_scale * reserve_scale;
}
#endif
