#include "rmec_dm_motor.h"
#include "rmec_motor_dji.h"
#include "rmec_system.h"

static rmec_motor_t motor;
static rmec_dm_motor_t damiao;

static rmec_status_t check_components(void *context)
{
    (void)context;
    const rmec_can_frame_t dji_frame = {.id = 0x201U, .length = 8U, .data = {0, 0, 0, 12}};
    const rmec_can_frame_t dm_frame = {.id = 0x19U, .length = 8U};
    const rmec_dm_config_t config = {0x31U, 0x19U, 12.5f, 45.0f, 18.0f, 20U};
    rmec_dji_feedback_t feedback;

    if (!rmec_dji_feedback(&dji_frame, 1U, &feedback) ||
        rmec_motor_init(&motor, rmec_motor_dji_capabilities(false, RMEC_DJI_C620),
                        (rmec_pid_t){.kp = 1.0f}, 50U, 2U) != RMEC_OK ||
        rmec_motor_feedback(&motor, feedback.angle, feedback.rpm, 1U) != RMEC_OK ||
        rmec_dm_init(&damiao, &config) != RMEC_OK ||
        rmec_dm_receive(&damiao, &dm_frame, 1U) != RMEC_OK) {
        return RMEC_ERROR_INTERNAL;
    }
    return RMEC_OK;
}

const rmec_system_application_t rmec_application = {.create_task = check_components};
