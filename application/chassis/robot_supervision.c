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
      rmec_robot_motor_offline(robot, i, now);
    }
    ready &= online;
  }
  return ready;
}

static void accept_batch(rmec_motor_supervision_t *supervision,
                         rmec_robot_control_t *robot,
                         const rmec_can_rx_batch_t *batch, uint32_t now) {
    for (unsigned int i = 0; i < 4U; ++i) {
        const uint8_t id = robot->config->wheels[i].id;
        /* Keep only one staged L5 motor on the task stack. The FIFO batch has one
         * conservative timestamp, so valid frames for this logical wheel replay
         * into the same temporary axis before it is committed. */
        rmec_motor_t staged = robot->wheel_motor[i];
        rmec_dji_feedback_t last;
        bool accepted = false;
        for (unsigned int j = 0; j < batch->count; ++j) {
            uint8_t logical_key;
            rmec_dji_feedback_t feedback;
            const rmec_can_frame_t *const frame = &batch->frames[j];
            if (rmec_dji_group_set_decode(&robot->motors.group_set, frame, &logical_key,
                                          &feedback) &&
                logical_key == i + 1U &&
                rmec_motor_feedback(&staged, feedback.angle, feedback.rpm, batch->stamp) ==
                    RMEC_OK) {
                last = feedback;
                accepted = true;
            }
        }
        bool transitioned;
        if (accepted &&
            rmec_motor_supervision_note_feedback(supervision, ROBOT_CAN_OWNER, id, batch->stamp,
                                                 now, &transitioned) == RMEC_OK) {
            rmec_robot_motor_observe(robot, i, last, batch->stamp);
            robot->wheel_motor[i] = staged;
        }
    }
}

static rmec_status_t collect(rmec_can_instance_t *can, rmec_can_rx_t *rx,
                             rmec_can_rx_batch_t *batch, uint32_t now) {
  const bool trusted =
      rx->empty_seen && now - rx->empty_ms < RMEC_ROBOT_FEEDBACK_TIMEOUT_MS;
  batch->stamp = rx->empty_ms;
  batch->count = 0;
  rx->empty_seen = false;
  for (unsigned int i = 0; i <= RMEC_CAN_RX_BATCH_LIMIT; ++i) {
    rmec_can_rx_result_t sample;
    const rmec_status_t status = rmec_can_instance_receive(can, &sample);
    if (status == RMEC_ERROR_BUSY) {
      rx->empty_ms = now;
      rx->empty_seen = true;
      batch->count = trusted ? i : 0;
      return trusted ? RMEC_OK : RMEC_ERROR_NOT_INITIALIZED;
    }
    /* During resync, the instance uses the same status for an old frame
     * and its first empty observation. Require a subsequent confirmed BUSY. */
    if (status != RMEC_OK) {
      return status;
    }
    if (i < RMEC_CAN_RX_BATCH_LIMIT && trusted) {
      batch->frames[i] = sample.frame;
    }
  }
  return RMEC_ERROR_TIMEOUT;
}

rmec_status_t rmec_robot_supervision_receive(
    rmec_motor_supervision_t *supervision, rmec_robot_control_t *robot,
    rmec_can_instance_t *can, rmec_can_rx_t *rx, uint32_t now) {
  rmec_can_rx_batch_t batch;
  const rmec_status_t status = collect(can, rx, &batch, now);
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
      rmec_robot_poll_inputs(robot, now, true);
    }
  }
  return status;
}

void rmec_robot_supervision_stop_output(rmec_robot_control_t *robot,
                                        rmec_can_frame_t frames[2]) {
  for (unsigned int i = 0; i < 4; ++i) {
    (void)rmec_motor_enable(&robot->wheel_motor[i], false);
    robot->motors.requests[i] = 0;
  }
  (void)rmec_robot_motor_frames(robot, false, frames);
}
