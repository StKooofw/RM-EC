#ifndef RMEC_RS485_H
#define RMEC_RS485_H
#include "rmec_rs485_async.h"
#include "rmec_rs485_port.h"

extern const rmec_rs485_port_t dmmc02_rs485;
rmec_status_t dmmc02_rs485_p4_init(rmec_rs485_async_t *port);
#endif
