#ifndef RMEC_PID_H
#define RMEC_PID_H
#include <stdbool.h>
#include <math.h>

typedef struct {
    float kp, ki, kd;
    float integral, previous_error;
    bool running;
    /* Last demand before output clipping, after the integral update decision.
     * Valid only while running. */
    float unclamped_output;
} rmec_pid_t;

static inline float rmec_pid_clamp(float value, float limit)
{
    if (value > limit) { return limit; }
    if (value < -limit) { return -limit; }
    return value;
}

static inline float rmec_pid_reset(rmec_pid_t *pid)
{
    pid->integral = 0.0f;
    pid->previous_error = 0.0f;
    pid->running = false;
    pid->unclamped_output = 0.0f;
    return 0.0f;
}

/* Disabled or non-finite steps reset the controller before output clipping. */
static inline float rmec_pid_step(rmec_pid_t *pid, float error, float dt, float limit, bool fresh)
{
    if (!fresh || !isfinite(error) || !isfinite(dt) || !(dt > 0.0f) ||
        !isfinite(limit) || !(limit > 0.0f) ||
        !isfinite(pid->kp) || !isfinite(pid->ki) || !isfinite(pid->kd)) {
        return rmec_pid_reset(pid);
    }
    const float rate = pid->running && pid->kd != 0.0f ? (error - pid->previous_error) / dt : 0.0f;
    pid->previous_error = error;
    pid->running = true;
    const float accumulated = pid->integral + pid->ki * error * dt;
    if (!isfinite(accumulated)) { return rmec_pid_reset(pid); }
    const float next = rmec_pid_clamp(accumulated, limit);
    const float candidate = pid->kp * error + next + pid->kd * rate;
    if (!isfinite(candidate)) {
        return rmec_pid_reset(pid);
    }
    if (candidate == rmec_pid_clamp(candidate, limit) || (candidate > limit && error < 0.0f) ||
        (candidate < -limit && error > 0.0f)) {
        pid->integral = next;
    } else if ((pid->integral > 0.0f && next < 0.0f) || (pid->integral < 0.0f && next > 0.0f)) {
        /* Unwind to zero without accumulating into the opposite saturation. */
        pid->integral = 0.0f;
    } else {
        /* Keep only decreases in magnitude, including a reduced effort limit. */
        pid->integral = rmec_pid_clamp(next, fabsf(pid->integral));
    }
    pid->unclamped_output = pid->kp * error + pid->integral + pid->kd * rate;
    if (!isfinite(pid->unclamped_output)) { return rmec_pid_reset(pid); }
    return rmec_pid_clamp(pid->unclamped_output, limit);
}
#endif
