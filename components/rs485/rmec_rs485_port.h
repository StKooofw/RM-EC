#ifndef RMEC_RS485_PORT_H
#define RMEC_RS485_PORT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "rmec_status.h"

/* One foreground/task owner. BUSY from receive denotes an empty input.
 * Transmission requires explicit opt-in at start. */
typedef struct {
    rmec_status_t (*start)(bool enable_tx);
    rmec_status_t (*receive)(uint8_t *byte);
    rmec_status_t (*send)(const uint8_t *data, size_t size);
    void (*stop)(void);
} rmec_rs485_port_t;

#endif
