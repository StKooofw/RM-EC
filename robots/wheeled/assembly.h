#ifndef RMEC_WHEELED_ASSEMBLY_H
#define RMEC_WHEELED_ASSEMBLY_H

#include <stdbool.h>

struct rmec_robot_ports;
/* Startup composition fills the CAN binding and applies any local UART override. */
void rmec_wheeled_configure_board(struct rmec_robot_ports *ports);
/* First call assembles shared port defaults once, before the scheduler starts. */
const struct rmec_robot_ports *rmec_wheeled_board_ports(void);
bool rmec_wheeled_robot_create_task(void);

#endif
