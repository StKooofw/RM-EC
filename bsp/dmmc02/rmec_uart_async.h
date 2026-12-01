#ifndef RMEC_DMMC02_UART_ASYNC_H
#define RMEC_DMMC02_UART_ASYNC_H

#include "../../components/uart/rmec_uart_async.h"

/* UART5/PD2: 100000 8E2 with IDLE. USART1/PA10: 115200 or 921600 8N1.
 * Select exactly one owner per physical port in the image composition.
 * USART1 is also used by the synchronous V1 diagnostic. */
rmec_uart_async_t *dmmc02_uart_async_dbus(void);
rmec_uart_async_t *dmmc02_uart_async_referee(void);

/* Call only from the corresponding vector after selecting the async owner. */
void dmmc02_uart_async_dbus_irq(void);
void dmmc02_uart_async_referee_irq(void);

#endif
