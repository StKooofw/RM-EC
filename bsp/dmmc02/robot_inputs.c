#include "rmec_uart_async.h"

void UART5_IRQHandler(void) { dmmc02_uart_async_dbus_irq(); }
void USART1_IRQHandler(void) { dmmc02_uart_async_referee_irq(); }
