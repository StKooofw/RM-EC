#ifndef RMEC_ROBOT_SERIAL_H
#define RMEC_ROBOT_SERIAL_H
#include <stdbool.h>
#include <stdint.h>
void rmec_robot_serial_start(void);
bool rmec_robot_dbus_read(uint8_t frame[18], uint32_t *stamp);
bool rmec_robot_referee_read(uint8_t *byte, uint32_t *stamp, bool *gap);
#endif
