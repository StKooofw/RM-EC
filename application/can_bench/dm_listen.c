#include "dm_listen.h"

static void refresh_supervision(rmec_dm_listen_t *bench)
{
    bench->supervision_status =
        rmec_motor_supervision_snapshot(&bench->supervision, RMEC_DM_LISTEN_OWNER_KEY,
                                        RMEC_DM_LISTEN_DEVICE_KEY, &bench->supervision_state);
    if (bench->supervision_status == RMEC_OK &&
        bench->supervision_state.state != RMEC_MOTOR_SUPERVISION_ONLINE) {
        bench->motor.online = false;
    }
}

rmec_status_t rmec_dm_listen_start(rmec_dm_listen_t *bench, const rmec_can_port_t *can,
                                   const rmec_dm_config_t *config, uint32_t now_ms)
{
    if (bench == NULL || can == NULL || config == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    *bench = (rmec_dm_listen_t){0};
    bench->start_status = rmec_dm_init(&bench->motor, config);
    if (bench->start_status != RMEC_OK) {
        return bench->start_status;
    }

    const rmec_motor_supervision_config_t device = {
        .owner_key = RMEC_DM_LISTEN_OWNER_KEY,
        .device_key = RMEC_DM_LISTEN_DEVICE_KEY,
        .feedback_timeout_ms = config->feedback_timeout_ms,
    };
    bench->supervision_status =
        rmec_motor_supervision_init(&bench->supervision, &device, 1U, now_ms);
    if (bench->supervision_status != RMEC_OK) {
        bench->start_status = bench->supervision_status;
        return bench->start_status;
    }
    if (can->start_listen == NULL) {
        bench->start_status = RMEC_ERROR_NOT_SUPPORTED;
    } else {
        bench->start_status = can->start_listen(config->feedback_id);
    }
    if (bench->start_status != RMEC_OK) {
        (void)rmec_motor_supervision_deinit(&bench->supervision);
        return bench->start_status;
    }
    refresh_supervision(bench);
    return bench->start_status;
}

void rmec_dm_listen_step(rmec_dm_listen_t *bench, const rmec_can_port_t *can, uint32_t now)
{
    if (bench == NULL || can == NULL || bench->start_status != RMEC_OK) {
        return;
    }
    rmec_can_rx_batch_t batch;
    const rmec_status_t status =
        rmec_can_rx_collect(&bench->rx, can, now, bench->motor.config.feedback_timeout_ms, &batch);
    const bool clean_empty = status == RMEC_ERROR_NOT_INITIALIZED && bench->rx.empty_seen;
    const bool transport_lost = status != RMEC_OK && !clean_empty;
    uint32_t transition_mask;
    bench->supervision_status = rmec_motor_supervision_poll(
        &bench->supervision, RMEC_DM_LISTEN_OWNER_KEY, now, transport_lost, &transition_mask);
    if (bench->supervision_status != RMEC_OK) {
        return;
    }

    if (status != RMEC_OK) {
        bench->bus_errors += status != RMEC_ERROR_NOT_INITIALIZED;
        refresh_supervision(bench);
        (void)rmec_dm_poll(&bench->motor, can, now);
        refresh_supervision(bench);
        return;
    }

    rmec_dm_motor_t staged = bench->motor;
    uint32_t valid_frames = 0U;
    for (unsigned int i = 0; i < batch.count; ++i) {
        if (rmec_dm_receive(&staged, &batch.frames[i], batch.stamp) == RMEC_OK) {
            ++valid_frames;
        } else {
            ++bench->rejected;
        }
    }
    if (valid_frames != 0U) {
        bool transitioned;
        const rmec_status_t feedback_status = rmec_motor_supervision_note_feedback(
            &bench->supervision, RMEC_DM_LISTEN_OWNER_KEY, RMEC_DM_LISTEN_DEVICE_KEY, batch.stamp,
            now, &transitioned);
        if (feedback_status == RMEC_OK) {
            bench->motor = staged;
            bench->accepted += valid_frames;
        } else {
            bench->rejected += valid_frames;
        }
    }
    (void)rmec_dm_poll(&bench->motor, can, now);
    refresh_supervision(bench);
}
