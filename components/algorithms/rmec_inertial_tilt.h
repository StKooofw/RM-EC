#ifndef RMEC_INERTIAL_TILT_H
#define RMEC_INERTIAL_TILT_H
#include <stdbool.h>
#include <float.h>
#include <math.h>

typedef struct {
    float up[3];
    float uncorrected_s;
    bool valid;
    float elapsed_error_s;
} rmec_tilt_t;

static inline bool rmec_tilt_normalize(float vector[3])
{
    const float norm = sqrtf(vector[0] * vector[0] + vector[1] * vector[1] + vector[2] * vector[2]);
    if (!isfinite(norm) || norm <= 0.0f) { return false; }
    for (unsigned int axis = 0; axis < 3U; ++axis) { vector[axis] /= norm; }
    return true;
}

/* Specific force (m/s^2) and angular rate (rad/s) use the same right-handed
 * frame. Estimate its upward direction when linear acceleration permits.
 * dt=0 seeds a new estimate. Yaw is not observed by this filter. */
static inline bool rmec_tilt_step(rmec_tilt_t *tilt, const float accel[3],
                                  const float gyro[3], float dt)
{
    const float g = 9.80665f;
    float magnitude_squared = 0.0f;
    if (!isfinite(dt) || dt < 0.0f || (tilt->valid && dt <= 0.0f) || dt > 0.1f) {
        tilt->valid = false;
        return false;
    }
    for (unsigned int axis = 0; axis < 3U; ++axis) {
        if (!isfinite(accel[axis]) || !isfinite(gyro[axis])) {
            tilt->valid = false;
            return false;
        }
        magnitude_squared += accel[axis] * accel[axis];
    }
    const bool use_accel = magnitude_squared >= 0.85f * 0.85f * g * g &&
                           magnitude_squared <= 1.15f * 1.15f * g * g;
    if (!tilt->valid && !use_accel) { return false; }
    if (use_accel) {
        tilt->uncorrected_s = 0.0f;
        tilt->elapsed_error_s = 0.0f;
    } else {
        /* Compensate rounding so mixed sample periods expire at 500 ms. */
        const float increment = dt - tilt->elapsed_error_s;
        const float elapsed = tilt->uncorrected_s + increment;
        tilt->elapsed_error_s = (elapsed - tilt->uncorrected_s) - increment;
        tilt->uncorrected_s = elapsed;
    }
    /* Allow one relative epsilon for rounding of the input intervals. */
    if (tilt->uncorrected_s >= 0.5f * (1.0f - FLT_EPSILON)) {
        tilt->valid = false;
        return false;
    }
    float next[3];
    if (tilt->valid) {
        const float *up = tilt->up;
        next[0] = up[0] + dt * (up[1] * gyro[2] - up[2] * gyro[1]);
        next[1] = up[1] + dt * (up[2] * gyro[0] - up[0] * gyro[2]);
        next[2] = up[2] + dt * (up[0] * gyro[1] - up[1] * gyro[0]);
        if (!rmec_tilt_normalize(next)) {
            tilt->valid = false;
            return false;
        }
    }
    if (use_accel) {
        const float norm = sqrtf(magnitude_squared);
        const float weight = tilt->valid ? dt / (0.5f + dt) : 1.0f;
        for (unsigned int axis = 0; axis < 3U; ++axis) {
            const float measured = accel[axis] / norm;
            next[axis] = tilt->valid ? next[axis] + weight * (measured - next[axis]) : measured;
        }
    }
    tilt->valid = rmec_tilt_normalize(next);
    if (tilt->valid) {
        for (unsigned int axis = 0; axis < 3U; ++axis) { tilt->up[axis] = next[axis]; }
    }
    return tilt->valid;
}
#endif
