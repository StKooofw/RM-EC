#ifndef DMMC02_UART_VALIDATION_H
#define DMMC02_UART_VALIDATION_H

#include <stdbool.h>

#ifdef RMEC_DMMC02_RTOS
bool dmmc02_uart_validation_create_task(void);
#else
void dmmc02_uart_validation_run(void);
#endif

#endif
