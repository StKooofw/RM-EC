#ifndef RMEC_UART_INPUTS_H
#define RMEC_UART_INPUTS_H

#include "rmec_time.h"
#include "rmec_uart_async.h"

/* Static BSP bindings. Taking a pointer does not claim a port. Use the
 * supplied clock for event ages, and copy a profile before changing it. */
typedef struct {
    const rmec_time_source_t *time;
    rmec_uart_async_t *dbus, *referee;
    rmec_uart_async_profile_t dbus_profile, referee_profile;
} rmec_uart_inputs_t;

extern const rmec_uart_inputs_t rmec_board_uart_inputs;

#endif
