#include "robot_ports.h"
#include "robot_serial.h"

extern const rmec_can_port_t rmec_robot_can;
extern const rmec_time_source_t board_c_platform_time;

void USART3_IRQHandler(void) { rmec_platform_robot_dbus_irq(USART3); }
void USART6_IRQHandler(void) { rmec_platform_robot_referee_irq(USART6); }

static void start(void)
{
    static const rmec_robot_serial_rx_t dbus = {USART3, GPIOC, GPIO_PIN_11, 7, 100000, USART3_IRQn};
    static const rmec_robot_serial_rx_t referee = {USART6, GPIOG, GPIO_PIN_9, 8, 115200, USART6_IRQn};
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOG_CLK_ENABLE();
    __HAL_RCC_USART3_CLK_ENABLE();
    __HAL_RCC_USART6_CLK_ENABLE();
    rmec_platform_robot_serial_start(&dbus, &referee, false);
}

const rmec_robot_ports_t rmec_board_robot_ports = {
    .time = &board_c_platform_time, .can = &rmec_robot_can, .start_input = start,
    .dbus_read = rmec_robot_dbus_read, .referee_read = rmec_robot_referee_read,
};
