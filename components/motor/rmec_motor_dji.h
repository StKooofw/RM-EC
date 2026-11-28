#ifndef RMEC_MOTOR_DJI_H
#define RMEC_MOTOR_DJI_H
#include "rmec_motor.h"
#include "rmec_dji_motor.h"

/* Speed mode is a local PID over decoded shaft RPM. The transport continues
 * to use the existing grouped DJI command encoder. */
static inline rmec_motor_capabilities_t rmec_motor_dji_capabilities(bool gm6020, rmec_dji_model_t model)
{
    if (!gm6020 && model != RMEC_DJI_C610 && model != RMEC_DJI_C620) {
        return (rmec_motor_capabilities_t){0};
    }
    return (rmec_motor_capabilities_t){
        .modes = (1U << RMEC_MOTOR_EFFORT) | (1U << RMEC_MOTOR_SPEED),
        .effort_unit = gm6020 ? RMEC_MOTOR_VOLTAGE_COUNTS : RMEC_MOTOR_CURRENT_COUNTS,
        .effort_limit = gm6020 ? 25000U : model == RMEC_DJI_C610 ? 10000U : 16384U,
        .counts_per_turn = 8192U,
    };
}
#endif
