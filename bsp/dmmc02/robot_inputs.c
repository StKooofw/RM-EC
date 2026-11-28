#include "robot_ports.h"
#include "robot_serial.h"

extern const rmec_can_port_t rmec_robot_can;
extern const rmec_time_source_t dmmc02_platform_time;

#ifdef RMEC_DMMC02_REFEREE_921600
enum { REFEREE_BAUD = 921600 };
#else
enum { REFEREE_BAUD = 115200 };
#endif

void UART5_IRQHandler(void) { rmec_platform_robot_dbus_irq(UART5); }
void USART1_IRQHandler(void) { rmec_platform_robot_referee_irq(USART1); }

static void start(void)
{
    static const rmec_robot_serial_rx_t dbus = {UART5, GPIOD, GPIO_PIN_2, 8, 100000, UART5_IRQn};
    static const rmec_robot_serial_rx_t referee = {USART1, GPIOA, GPIO_PIN_10, 7, REFEREE_BAUD, USART1_IRQn};
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_UART5_CLK_ENABLE();
    __HAL_RCC_USART1_CLK_ENABLE();
    rmec_platform_robot_serial_start(&dbus, &referee, true);
}

const rmec_robot_ports_t rmec_board_robot_ports = {
    .time = &dmmc02_platform_time, .can = &rmec_robot_can, .start_input = start,
    .dbus_read = rmec_robot_dbus_read, .referee_read = rmec_robot_referee_read,
};
