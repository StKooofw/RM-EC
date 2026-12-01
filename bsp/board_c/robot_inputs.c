#include "rmec_uart_async.h"

void USART3_IRQHandler(void) { rmec_board_c_dbus_uart_irq(); }
void USART6_IRQHandler(void) { rmec_board_c_referee_uart_irq(); }
