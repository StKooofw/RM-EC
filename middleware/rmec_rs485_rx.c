#include "rmec_rs485_rx.h"

rmec_status_t rmec_rs485_rx_poll(const rmec_rs485_port_t *port,
                                 const rmec_rs485_rx_sink_t *sink, size_t budget)
{
    if (!port || !port->receive || !sink || !sink->on_byte || !sink->on_gap || !budget) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    for (size_t received = 0; received < budget; ++received) {
        uint8_t byte;
        const rmec_status_t status = port->receive(&byte);
        if (status == RMEC_ERROR_BUSY) {
            return RMEC_OK;
        }
        if (status != RMEC_OK) {
            sink->on_gap(sink->context);
            return status;
        }
        sink->on_byte(sink->context, byte);
    }
    return RMEC_OK;
}
