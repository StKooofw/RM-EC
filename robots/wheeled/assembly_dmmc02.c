#include "assembly.h"
#include "robot_ports.h"
#include "../../bsp/dmmc02/dmmc02_can.h"
#include "../../bsp/dmmc02/rmec_uart_async.h"

extern const rmec_time_source_t dmmc02_platform_time;

const rmec_robot_ports_t *rmec_wheeled_board_ports(void)
{
    static rmec_robot_ports_t ports = {
        .time = &dmmc02_platform_time,
        .can = &rmec_dmmc02_can1_binding,
        .dbus_profile = {
            .baud_rate = 100000U, .directions = RMEC_UART_ASYNC_RX,
            .data_bits = 8U, .parity = RMEC_UART_PARITY_EVEN,
            .rx_idle = true, .stop_bits = 2U,
        },
        .referee_profile = {
#ifdef RMEC_DMMC02_REFEREE_921600
            .baud_rate = 921600U,
#else
            .baud_rate = 115200U,
#endif
            .directions = RMEC_UART_ASYNC_RX, .data_bits = 8U,
            .parity = RMEC_UART_PARITY_NONE, .stop_bits = 1U,
        },
    };
    ports.dbus = dmmc02_uart_async_dbus();
    ports.referee = dmmc02_uart_async_referee();
    return &ports;
}
