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

#ifdef STM32F407xx
#include "../../bsp/board_c/board_c_can.h"
#include "../../bsp/board_c/rmec_uart_async.h"
extern const rmec_time_source_t board_c_platform_time;
#else
#include "../../bsp/dmmc02/dmmc02_can.h"
#include "../../bsp/dmmc02/rmec_uart_async.h"
extern const rmec_time_source_t dmmc02_platform_time;
#endif

bool rmec_wheeled_robot_create_task(void)
{
    static rmec_robot_ports_t ports = {
        .dbus_profile = {
            .baud_rate = 100000U, .directions = RMEC_UART_ASYNC_RX,
            .data_bits = 8U, .parity = RMEC_UART_PARITY_EVEN, .rx_idle = true,
#ifdef STM32F407xx
            .stop_bits = 1U,
#else
            .stop_bits = 2U,
#endif
        },
        .referee_profile = {
#ifdef RMEC_DMMC02_REFEREE_921600
            .baud_rate = 921600U,
#else
            .baud_rate = 115200U,
#endif
            .directions = RMEC_UART_ASYNC_RX, .data_bits = 8U,
            .stop_bits = 1U, .parity = RMEC_UART_PARITY_NONE,
        },
#ifdef STM32F407xx
        .can = &rmec_board_c_can1_binding,
        .time = &board_c_platform_time,
        .dbus = &rmec_board_c_dbus_uart,
        .referee = &rmec_board_c_referee_uart,
#else
        .can = &rmec_dmmc02_can1_binding,
        .time = &dmmc02_platform_time,
#endif
    };
#ifndef STM32F407xx
    ports.dbus = dmmc02_uart_async_dbus();
    ports.referee = dmmc02_uart_async_referee();
#endif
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
    return rmec_robot_create_task(&ports, config, silent);
}
#endif
