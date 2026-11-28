#ifndef RMEC_CAN_RX_H
#define RMEC_CAN_RX_H

#include "rmec_can.h"

enum { RMEC_CAN_RX_BATCH_LIMIT = 8 };

typedef struct {
    uint32_t empty_ms;
    bool empty_seen;
} rmec_can_rx_t;

typedef struct {
    rmec_can_frame_t frames[RMEC_CAN_RX_BATCH_LIMIT];
    uint32_t stamp;
    unsigned int count;
} rmec_can_rx_batch_t;

/* One receiver owns the FIFO. The previous empty observation bounds the age
 * of the whole batch. Establish a new boundary after loss or a sampling gap. */
static inline rmec_status_t rmec_can_rx_collect(rmec_can_rx_t *rx, const rmec_can_port_t *can,
                                                uint32_t now, uint32_t timeout,
                                                rmec_can_rx_batch_t *batch)
{
    const bool trusted = rx->empty_seen && now - rx->empty_ms < timeout;
    batch->stamp = rx->empty_ms;
    batch->count = 0;
    rx->empty_seen = false;
    for (unsigned int i = 0; i <= RMEC_CAN_RX_BATCH_LIMIT; ++i) {
        rmec_can_frame_t frame;
        const rmec_status_t status = can->receive(&frame);
        if (status == RMEC_ERROR_BUSY) {
            rx->empty_ms = now;
            rx->empty_seen = true;
            batch->count = trusted ? i : 0;
            return trusted ? RMEC_OK : RMEC_ERROR_NOT_INITIALIZED;
        }
        if (status != RMEC_OK) { return status; }
        if (i < RMEC_CAN_RX_BATCH_LIMIT && trusted) { batch->frames[i] = frame; }
    }
    return RMEC_ERROR_TIMEOUT;
}

#endif
