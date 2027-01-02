#include "assembly.h"
#include "robot_ports.h"
#include "../../bsp/dmmc02/dmmc02_can.h"

void rmec_wheeled_configure_board(rmec_robot_ports_t *ports)
{
    ports->can = &rmec_dmmc02_can1_binding;
#ifdef RMEC_DMMC02_REFEREE_921600
    ports->referee_profile.baud_rate = 921600U;
#endif
}
