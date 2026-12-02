#include "rmec_dbus.h"
#include "robot_control.h"

enum { REMOTE = 0 };

bool rmec_robot_remote(rmec_robot_control_t *robot, const uint8_t packet[18],
                       uint32_t stamp) {
  rmec_dbus_t input;
  if (!rmec_dbus_decode(packet, 18, &input)) {
    return false;
  }
  const rmec_robot_command_t command = {
      .forward_m_s = input.channel[1] * (robot->config->forward_scale / 660.0f),
      .left_m_s = -input.channel[0] * (robot->config->left_scale / 660.0f),
      .yaw_rad_s = -input.channel[2] * (robot->config->yaw_scale / 660.0f),
      .received_ms = stamp,
      .enabled = input.switch_right == 1,
  };
  rmec_topic_publish(&robot->topic, &command, stamp);
  rmec_daemon_feed(&robot->remote, stamp, REMOTE, &robot->log);
  return true;
}

void rmec_robot_poll_remote(rmec_robot_control_t *robot, uint32_t now,
                            bool gap) {
  rmec_daemon_poll(&robot->remote, now, RMEC_REMOTE_TIMEOUT_MS, gap, REMOTE,
                   &robot->log);
}

void rmec_robot_invalidate_remote(rmec_robot_control_t *robot, uint32_t now) {
  rmec_robot_poll_remote(robot, now, true);
  robot->inhibit = true;
}

rmec_topic_result_t rmec_robot_read_command(const rmec_robot_control_t *robot,
                                            rmec_subscription_t *cursor,
                                            rmec_robot_command_t *command,
                                            uint32_t now) {
  rmec_topic_result_t result =
      robot->topic.ready ? RMEC_TOPIC_STALE : RMEC_TOPIC_EMPTY;
  if (robot->remote.state == RMEC_LINK_ONLINE) {
    result = rmec_topic_read(&robot->topic, cursor, command, now,
                             RMEC_REMOTE_TIMEOUT_MS);
  }
  if (result == RMEC_TOPIC_EMPTY || result == RMEC_TOPIC_STALE) {
    *command = (rmec_robot_command_t){0};
  }
  return result;
}
