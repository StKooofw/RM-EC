#include "robot_supervision.h"

enum { ROBOT_CAN_OWNER = 1 };

bool rmec_robot_supervision_start(rmec_motor_supervision_t *supervision,
                                  const rmec_robot_config_t *config,
                                  uint32_t now) {
  rmec_motor_supervision_config_t devices[4];
  for (unsigned int i = 0; i < 4; ++i) {
    devices[i] = (rmec_motor_supervision_config_t){
        .owner_key = ROBOT_CAN_OWNER,
        .device_key = config->wheels[i].id,
        .feedback_timeout_ms = RMEC_ROBOT_FEEDBACK_TIMEOUT_MS,
    };
  }
  return rmec_motor_supervision_init(supervision, devices, 4, now) == RMEC_OK;
}

bool rmec_robot_supervision_check(rmec_motor_supervision_t *supervision,
                                  rmec_robot_control_t *robot, uint32_t now,
                                  bool transport_lost) {
  uint32_t transitions;
  bool ready =
      rmec_motor_supervision_poll(supervision, ROBOT_CAN_OWNER, now,
                                  transport_lost, &transitions) == RMEC_OK;
  for (unsigned int i = 0; i < 4; ++i) {
    const uint8_t id = robot->config->wheels[i].id;
    rmec_motor_supervision_snapshot_t sample;
    const bool online =
        rmec_motor_supervision_snapshot(supervision, ROBOT_CAN_OWNER, id,
                                        &sample) == RMEC_OK &&
        sample.state == RMEC_MOTOR_SUPERVISION_ONLINE;
    if (!online) {
      rmec_motor_check_feedback(&robot->wheel_motor[i], now, true);
      rmec_daemon_poll(&robot->motors.watchdogs[id - 1U], now,
                       RMEC_ROBOT_FEEDBACK_TIMEOUT_MS, true, id, &robot->log);
      robot->motors.requests[id - 1U] = 0;
    }
    ready &= online;
  }
  return ready;
}

static void accept_batch(rmec_motor_supervision_t *supervision,
                         rmec_robot_control_t *robot,
                         const rmec_can_rx_batch_t *batch, uint32_t now) {
  for (unsigned int i = 0; i < 4; ++i) {
    const uint8_t id = robot->config->wheels[i].id;
    /* One FIFO timestamp per device. Replay valid frames into a single staged
     * axis. */
    rmec_motor_t staged = robot->wheel_motor[i];
    const rmec_can_frame_t *last = NULL;
    for (unsigned int j = 0; j < batch->count; ++j) {
      rmec_dji_feedback_t feedback;
      const rmec_can_frame_t *frame = &batch->frames[j];
      if (rmec_dji_feedback(frame, id, &feedback) &&
          rmec_motor_feedback(&staged, feedback.angle, feedback.rpm,
                              batch->stamp) == RMEC_OK) {
        last = frame;
      }
    }
    bool transitioned;
    if (last && rmec_motor_supervision_note_feedback(
                    supervision, ROBOT_CAN_OWNER, id, batch->stamp, now,
                    &transitioned) == RMEC_OK) {
      (void)rmec_motor_receive(&robot->motors, last, batch->stamp, &robot->log);
      robot->wheel_motor[i] = staged;
    }
  }
}

rmec_status_t rmec_robot_supervision_receive(
    rmec_motor_supervision_t *supervision, rmec_robot_control_t *robot,
    const rmec_can_port_t *can, rmec_can_rx_t *rx, uint32_t now) {
  rmec_can_rx_batch_t batch;
  const rmec_status_t status =
      rmec_can_rx_collect(rx, can, now, RMEC_ROBOT_FEEDBACK_TIMEOUT_MS, &batch);
  if (status == RMEC_OK) {
    if (batch.count != 0U) {
      accept_batch(supervision, robot, &batch, now);
    }
  } else {
    (void)rmec_robot_supervision_check(supervision, robot, now, true);
    robot->inhibit = true;
    if (status == RMEC_ERROR_NOT_INITIALIZED && rx->empty_seen) {
      /* FIFO is empty, but that boundary cannot certify the discarded batch. */
      (void)rmec_robot_supervision_check(supervision, robot, rx->empty_ms,
                                         false);
    } else {
      rmec_robot_poll(robot, now, true);
    }
  }
  return status;
}

void rmec_robot_supervision_stop_output(rmec_robot_control_t *robot,
                                        rmec_can_frame_t frames[2]) {
  for (unsigned int i = 0; i < 4; ++i) {
    (void)rmec_motor_enable(&robot->wheel_motor[i], false);
    robot->motors.requests[robot->config->wheels[i].id - 1U] = 0;
  }
  (void)rmec_motor_group(&robot->motors, 1, false, &frames[0]);
  (void)rmec_motor_group(&robot->motors, 5, false, &frames[1]);
}
