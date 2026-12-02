#ifndef RMEC_DM_LISTEN_H
#define RMEC_DM_LISTEN_H

#include "rmec_dm_motor.h"
#include "rmec_can_rx.h"
#include "rmec_motor_supervision.h"

enum { RMEC_DM_LISTEN_OWNER_KEY = 1, RMEC_DM_LISTEN_DEVICE_KEY = 1 };
enum { RMEC_DM_LISTEN_START_RETRY_MS = 100U };

/* These values are observed by the board task and debugger. */
typedef struct {
    rmec_dm_motor_t motor;
    rmec_can_rx_t rx;
    rmec_motor_supervision_t supervision;
    rmec_motor_supervision_snapshot_t supervision_state;
    rmec_status_t start_status;
    rmec_status_t supervision_status;
    uint32_t accepted, rejected, bus_errors;
} rmec_dm_listen_t;

rmec_status_t rmec_dm_listen_start(rmec_dm_listen_t *bench, const rmec_can_port_t *can,
                                   const rmec_dm_config_t *config, uint32_t now_ms);
void rmec_dm_listen_step(rmec_dm_listen_t *bench, const rmec_can_port_t *can, uint32_t now);

#endif
