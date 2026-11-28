#include "dm_listen.h"

rmec_status_t rmec_dm_listen_start(rmec_dm_listen_t *bench, const rmec_can_port_t *can,
                                   const rmec_dm_config_t *config)
{
    *bench = (rmec_dm_listen_t){0};
    bench->start_status = rmec_dm_init(&bench->motor, config);
    if (bench->start_status == RMEC_OK) {
        bench->start_status = can->start_listen(config->feedback_id);
    }
    return bench->start_status;
}

void rmec_dm_listen_step(rmec_dm_listen_t *bench, const rmec_can_port_t *can, uint32_t now)
{
    if (bench->start_status != RMEC_OK) { return; }
    rmec_can_rx_batch_t batch;
    const rmec_status_t status = rmec_can_rx_collect(&bench->rx, can, now,
                                                    bench->motor.config.feedback_timeout_ms, &batch);
    if (status != RMEC_OK) {
        bench->bus_errors += status != RMEC_ERROR_NOT_INITIALIZED;
        bench->motor.online = false;
        return;
    }
    for (unsigned int i = 0; i < batch.count; ++i) {
        if (rmec_dm_receive(&bench->motor, &batch.frames[i], batch.stamp) == RMEC_OK) { ++bench->accepted; }
        else { ++bench->rejected; }
    }
    (void)rmec_dm_poll(&bench->motor, can, now);
}
