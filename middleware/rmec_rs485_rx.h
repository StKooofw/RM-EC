#ifndef RMEC_RS485_RX_H
#define RMEC_RS485_RX_H

#include "rmec_rs485_port.h"

typedef struct {
    void (*on_byte)(void *context, uint8_t byte);
    void (*on_gap)(void *context);
    void *context;
} rmec_rs485_rx_sink_t;

/* Call after start, from the port owner only. Callbacks run synchronously
 * and must not access the port. A receive fault resets the consumer via
 * on_gap before returning the fault. Empty input and reaching the budget
 * both return OK. The caller schedules the next poll. */
rmec_status_t rmec_rs485_rx_poll(const rmec_rs485_port_t *port,
                                 const rmec_rs485_rx_sink_t *sink, size_t budget);

#endif
