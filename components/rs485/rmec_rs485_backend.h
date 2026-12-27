#ifndef RMEC_RS485_BACKEND_H
#define RMEC_RS485_BACKEND_H

#include "rmec_rs485_async.h"

typedef struct {
    rmec_rs485_link_t link;
    bool tx_ready;
    bool tc;
    bool hardware_fault; /* The link cannot safely accept another byte. */
} rmec_rs485_sample_t;

typedef struct {
    rmec_status_t (*claim)(const void *hardware);
    void (*release)(const void *hardware);
    /* On failure, rolled_back certifies that the port is still quiescent.
     * A failed preflight may certify this without touching the peripheral. */
    rmec_status_t (*start)(const void *hardware, bool enable_tx, bool *rolled_back);
    rmec_status_t (*quiesce)(const void *hardware, rmec_rs485_link_t *link);
    rmec_rs485_sample_t (*sample)(const void *hardware);
    /* Each write starts a new TC observation. A requested RX flush returns
     * the GAP reasons for any errors found and cleared with the stale byte. */
    uint32_t (*write)(const void *hardware, uint8_t byte, bool flush_rx);
    /* OK yields one byte or one hardware GAP. BUSY denotes no event. */
    rmec_status_t (*receive)(const void *hardware, bool tx_enabled, rmec_rs485_rx_event_t *event);
} rmec_rs485_backend_t;

struct rmec_rs485_binding {
    const rmec_rs485_backend_t *ops;
    const void *hardware;
    uint32_t abort_window_ms;
};

#endif
