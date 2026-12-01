#ifndef RMEC_BOARD_C_UART_ASYNC_H
#define RMEC_BOARD_C_UART_ASYNC_H

#include "../../components/uart/rmec_uart_async.h"

/* RX-only fixed profiles, each claiming its entire USART until deinit.
 * DBUS: USART3, 100000 8E1, rx_idle=true.
 * Referee: USART6, 115200 8N1, rx_idle=false.
 * Route the corresponding hardware vector to the dispatch before starting RX. */
extern rmec_uart_async_t rmec_board_c_dbus_uart;
extern rmec_uart_async_t rmec_board_c_referee_uart;
void rmec_board_c_dbus_uart_irq(void);
void rmec_board_c_referee_uart_irq(void);

#endif
