#include "bench_control.h"

rmec_status_t rmec_bench_read_can(rmec_dji_bank_t *bank, const rmec_can_port_t *can,
                                 rmec_can_rx_t *rx, uint32_t now, unsigned int *accepted)
{
    rmec_can_rx_batch_t batch;
    const rmec_status_t status = rmec_can_rx_collect(rx, can, now, RMEC_BENCH_TIMEOUT_MS, &batch);
    *accepted = 0;
    if (status == RMEC_OK) {
        for (unsigned int i = 0; i < batch.count; ++i) {
            *accepted += rmec_dji_accept(bank, &batch.frames[i], batch.stamp);
        }
    }
    return status;
}

rmec_can_frame_t rmec_bench_step(rmec_motor_pid_t pids[4], const rmec_dji_bank_t *bank,
                                 const int16_t targets[4], uint32_t elapsed, bool armed)
{
    int16_t current[4];
    for (unsigned int i = 0; i < RMEC_BENCH_MOTORS; ++i) {
        const bool allowed = armed && targets[i] != 0 && targets[i] >= -RMEC_BENCH_MAX_RPM &&
                             targets[i] <= RMEC_BENCH_MAX_RPM && bank->slots[i].state == RMEC_DJI_ONLINE;
        current[i] = rmec_motor_current(&pids[i], targets[i], bank->slots[i].feedback.rpm,
                                        (float)elapsed * 0.001f, allowed);
    }
    return rmec_dji_command(current);
}
