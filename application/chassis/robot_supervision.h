#ifndef RMEC_ROBOT_SUPERVISION_H
#define RMEC_ROBOT_SUPERVISION_H

#include "rmec_motor_supervision.h"
#include "rmec_can_instance.h"
#include "robot_control.h"

enum { RMEC_ROBOT_FEEDBACK_TIMEOUT_MS = 50 };

bool rmec_robot_supervision_start(rmec_motor_supervision_t *supervision,
                                  const rmec_robot_config_t *config,
                                  uint32_t now);
bool rmec_robot_supervision_check(rmec_motor_supervision_t *supervision,
                                  rmec_robot_control_t *robot, uint32_t now,
                                  bool transport_lost);
rmec_status_t rmec_robot_supervision_receive(
    rmec_motor_supervision_t *supervision, rmec_robot_control_t *robot,
    rmec_can_instance_t *can, rmec_can_rx_t *rx, uint32_t now);
void rmec_robot_supervision_stop_output(rmec_robot_control_t *robot,
                                        rmec_can_frame_t frames[2]);

#endif
