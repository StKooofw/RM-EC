#include "robot_control.h"
#include "bench.inc"
/* Synthetic acceptance fixture. */
const rmec_robot_config_t rmec_robot_fixture_config = {
    .radius=.08f,.half_length=.21f,.half_width=.19f,.reduction=12,
    .forward_scale=.04f,.left_scale=.03f,.yaw_scale=.12f,
    .wheels = {
        {.id = 7, .direction = -1, .gains = {.kp = 3}, .model = RMEC_DJI_C610},
        {.id = 2, .direction = 1, .gains = {.kp = 2}, .model = RMEC_DJI_C620},
        {.id = 5, .direction = 1, .gains = {.kp = 4}},
        {.id = 4, .direction = -1, .gains = {.kp = 1}},
    },
};
#ifndef RMEC_ASSEMBLY_HOST
#include "assembly.h"
#include "robot_ports.h"
#include "rmec_uart_inputs.h"

const rmec_robot_ports_t *rmec_wheeled_board_ports(void)
{
    static rmec_robot_ports_t ports;
    if (!ports.time) {
        ports.time = rmec_board_uart_inputs.time;
        ports.dbus = rmec_board_uart_inputs.dbus;
        ports.referee = rmec_board_uart_inputs.referee;
        ports.dbus_profile = rmec_board_uart_inputs.dbus_profile;
        ports.referee_profile = rmec_board_uart_inputs.referee_profile;
        rmec_wheeled_configure_board(&ports);
    }
    return &ports;
}

bool rmec_wheeled_robot_create_task(void)
{
#ifdef RMEC_ROBOT_FIXTURE
    const rmec_robot_config_t *config = &rmec_robot_fixture_config;
#else
    const rmec_robot_config_t *config = &rmec_robot_bench_config;
#endif
#ifdef RMEC_CAN_BENCH_ACTIVE
    const bool silent = false;
#else
    const bool silent = true;
#endif
    return rmec_robot_create_task(rmec_wheeled_board_ports(), config, silent);
}
#endif
