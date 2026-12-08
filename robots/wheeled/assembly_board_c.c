#include "assembly.h"
#include "robot_ports.h"
#include "../../bsp/board_c/board_c_can.h"
#include "../../bsp/board_c/rmec_uart_async.h"

extern const rmec_time_source_t board_c_platform_time;

const rmec_robot_ports_t *rmec_wheeled_board_ports(void)
{
    static const rmec_robot_ports_t ports = {
        .time = &board_c_platform_time,
        .can = &rmec_board_c_can1_binding,
        .dbus = &rmec_board_c_dbus_uart,
        .referee = &rmec_board_c_referee_uart,
        .dbus_profile = {
            .baud_rate = 100000U, .directions = RMEC_UART_ASYNC_RX,
            .data_bits = 8U, .parity = RMEC_UART_PARITY_EVEN,
            .rx_idle = true, .stop_bits = 1U,
        },
        .referee_profile = {
            .baud_rate = 115200U, .directions = RMEC_UART_ASYNC_RX,
            .data_bits = 8U, .parity = RMEC_UART_PARITY_NONE, .stop_bits = 1U,
        },
    };
    return &ports;
}
