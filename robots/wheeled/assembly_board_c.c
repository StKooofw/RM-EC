#include "assembly.h"
#include "robot_ports.h"
#include "../../bsp/board_c/board_c_can.h"

void rmec_wheeled_configure_board(rmec_robot_ports_t *ports)
{
    ports->can = &rmec_board_c_can1_binding;
}
