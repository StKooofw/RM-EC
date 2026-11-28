#ifndef RMEC_PLATFORM_ROBOT_SERIAL_H
#define RMEC_PLATFORM_ROBOT_SERIAL_H

#include <stdbool.h>
#ifdef RMEC_CAN_BENCH_BOARD_C
#include "stm32f4xx_hal.h"
#else
#include "stm32h7xx_hal.h"
#endif

typedef struct {
    USART_TypeDef *uart;
    GPIO_TypeDef *gpio;
    uint32_t pin, alternate, baud;
    IRQn_Type irq;
} rmec_robot_serial_rx_t;

/* BSP supplies clocked resources on APB1 (DBUS) and APB2 (referee). */
void rmec_platform_robot_serial_start(const rmec_robot_serial_rx_t *dbus,
                                     const rmec_robot_serial_rx_t *referee, bool dbus_two_stop_bits);
void rmec_platform_robot_dbus_irq(USART_TypeDef *uart);
void rmec_platform_robot_referee_irq(USART_TypeDef *uart);
bool rmec_robot_dbus_read(uint8_t frame[18], uint32_t *stamp);
bool rmec_robot_referee_read(uint8_t *byte, uint32_t *stamp, bool *gap);

#endif
