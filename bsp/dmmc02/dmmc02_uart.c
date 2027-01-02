#include "dmmc02_uart.h"

#include "stm32h7_uart.h"
#include "stm32h723xx.h"

/* P10 signals from the V1.0 schematic. Verify the connector pin order on the board. */
enum { USART1_TX_PIN = 9, USART1_RX_PIN = 10, USART1_AF = 7 };

static const stm32h7_uart_binding_t uart1_binding = {
    .instance = USART1,
    .port = GPIOA,
    .tx_pin = 1U << USART1_TX_PIN,
    .rx_pin = 1U << USART1_RX_PIN,
    .alternate = USART1_AF,
};

rmec_uart_t dmmc02_uart1 = {
    .backend = &stm32h7_uart_backend,
    .binding = &uart1_binding,
};
rmec_uart_t *const rmec_board_uart_console = &dmmc02_uart1;
