#include "rmec_motor_supervision.h"

int main(void)
{
    static rmec_motor_supervision_t service;
    const rmec_motor_supervision_config_t device = {1, 1, 10};
    rmec_motor_supervision_snapshot_t snapshot;
    bool changed;
    uint32_t mask;
    return rmec_motor_supervision_init(&service, &device, 1, 0) != RMEC_OK ||
           rmec_motor_supervision_note_feedback(&service, 1, 1, 0, 0, &changed) != RMEC_OK || !changed ||
           rmec_motor_supervision_invalidate(&service, 1, 1, RMEC_MOTOR_SUPERVISION_DEVICE_FAULT,
                                             1, &changed) != RMEC_OK || !changed ||
           rmec_motor_supervision_poll(&service, 1, 2, false, &mask) != RMEC_OK || mask != 0 ||
           rmec_motor_supervision_snapshot(&service, 1, 1, &snapshot) != RMEC_OK ||
           snapshot.state != RMEC_MOTOR_SUPERVISION_OFFLINE ||
           rmec_motor_supervision_deinit(&service) != RMEC_OK;
}
