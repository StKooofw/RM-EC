#ifndef RMEC_CAN_BACKEND_H
#define RMEC_CAN_BACKEND_H

#include <stdatomic.h>

#include "rmec_can_instance.h"

typedef struct {
    _Atomic(const void *) owner;
} rmec_can_claim_t;

typedef enum {
    RMEC_CAN_HW_PENDING,
    RMEC_CAN_HW_SENT,
    RMEC_CAN_HW_CANCELLED,
    RMEC_CAN_HW_FAILED,
    RMEC_CAN_HW_UNCONFIRMED,
} rmec_can_hw_tx_t;

enum {
    RMEC_CAN_HW_BUS_OFF = 1U,
    RMEC_CAN_HW_RX_OVERRUN = 2U,
    RMEC_CAN_HW_INIT = 4U,
    RMEC_CAN_HW_CLOCK_LOST = 8U,
};

typedef struct {
    rmec_status_t (*start)(void *context, const rmec_can_config_t *config);
    /* Idempotent, bounded. Isolates pins/events and leaves TX evidence readable. */
    bool (*quiesce)(void *context);
    unsigned int (*events)(void *context);
    rmec_status_t (*receive)(void *context, rmec_can_frame_t *frame);
    /* BUSY and errors leave the request unposted. */
    rmec_status_t (*enqueue)(void *context, const rmec_can_frame_t *frame);
    rmec_can_hw_tx_t (*tx_state)(void *context);
    void (*abort)(void *context);
} rmec_can_backend_t;

struct rmec_can_binding {
    rmec_can_claim_t *claim; /* The same object for every alias of a physical controller. */
    const rmec_can_backend_t *backend;
    void *context;
};

bool rmec_can_claim_acquire(rmec_can_claim_t *claim, const void *owner);
bool rmec_can_claim_owned(const rmec_can_claim_t *claim, const void *owner);

#endif
