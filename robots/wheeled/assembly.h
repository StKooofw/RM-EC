#ifndef RMEC_WHEELED_ASSEMBLY_H
#define RMEC_WHEELED_ASSEMBLY_H

#include <stdbool.h>

struct rmec_robot_ports;
/* The selected board composition supplies ports with static storage. */
const struct rmec_robot_ports *rmec_wheeled_board_ports(void);
bool rmec_wheeled_robot_create_task(void);

#endif
