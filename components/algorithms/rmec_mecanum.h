#ifndef RMEC_MECANUM_H
#define RMEC_MECANUM_H
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float radius_m;
    float half_length_m;
    float half_width_m;
    float reduction; /* Motor revolutions per wheel revolution. */
} rmec_mecanum_geometry_t;

/* X rollers, +X forward, +Y left and positive yaw counterclockwise.
 * Outputs are motor RPM in FL, FR, RL, RR order before wiring polarity.
 * Scale all wheels together, then truncate toward zero. Failure clears all four. */
static inline bool rmec_mecanum_inverse(rmec_mecanum_geometry_t geometry,
                                        float forward_m_s, float left_m_s, float yaw_rad_s,
                                        int16_t max_motor_rpm, int16_t motor_rpm[4])
{
    for (unsigned int i = 0; i < 4U; ++i) { motor_rpm[i] = 0; }
    if (max_motor_rpm <= 0 ||
        !isfinite(geometry.radius_m) || geometry.radius_m <= 0.0f ||
        !isfinite(geometry.half_length_m) || geometry.half_length_m <= 0.0f ||
        !isfinite(geometry.half_width_m) || geometry.half_width_m <= 0.0f ||
        !isfinite(geometry.reduction) || geometry.reduction <= 0.0f) {
        return false;
    }
    const float rotation = (geometry.half_length_m + geometry.half_width_m) * yaw_rad_s;
    const float x = forward_m_s;
    const float y = left_m_s;
    const float speed[] = {x - y - rotation, x + y + rotation, x + y - rotation, x - y + rotation};
    const float conversion = geometry.reduction * 60.0f / (6.2831853f * geometry.radius_m);
    if (!isfinite(conversion) || conversion <= 0.0f) { return false; }
    float rpm[4];
    float peak = (float)max_motor_rpm;
    for (unsigned int i = 0; i < 4U; ++i) {
        rpm[i] = speed[i] * conversion;
        if (!isfinite(rpm[i])) { return false; }
        const float absolute = fabsf(rpm[i]);
        if (absolute > peak) { peak = absolute; }
    }
    const float scale = (float)max_motor_rpm / peak;
    for (unsigned int i = 0; i < 4U; ++i) {
        motor_rpm[i] = (int16_t)(rpm[i] * scale);
    }
    return true;
}
#endif
