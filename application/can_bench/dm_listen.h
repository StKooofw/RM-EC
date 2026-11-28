#ifndef RMEC_DM_LISTEN_H
#define RMEC_DM_LISTEN_H

#include "rmec_dm_motor.h"
#include "rmec_can_rx.h"

/* These values are observed by the board task and debugger. */
typedef struct {
    rmec_dm_motor_t motor;
    rmec_can_rx_t rx;
    rmec_status_t start_status;
    uint32_t accepted, rejected, bus_errors;
} rmec_dm_listen_t;

rmec_status_t rmec_dm_listen_start(rmec_dm_listen_t *bench, const rmec_can_port_t *can,
                                   const rmec_dm_config_t *config);
void rmec_dm_listen_step(rmec_dm_listen_t *bench, const rmec_can_port_t *can, uint32_t now);

#endif
