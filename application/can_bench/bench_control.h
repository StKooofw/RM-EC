#ifndef RMEC_CAN_BENCH_CONTROL_H
#define RMEC_CAN_BENCH_CONTROL_H
#include "rmec_dji_motor.h"
#include "rmec_can_rx.h"

enum { RMEC_BENCH_MOTORS = 4, RMEC_BENCH_TIMEOUT_MS = 50, RMEC_BENCH_MAX_RPM = 300 };
rmec_status_t rmec_bench_read_can(rmec_dji_bank_t *bank, const rmec_can_port_t *can,
                                 rmec_can_rx_t *rx, uint32_t now, unsigned int *accepted);
rmec_can_frame_t rmec_bench_step(rmec_motor_pid_t pids[4], const rmec_dji_bank_t *bank,
                                 const int16_t targets[4], uint32_t elapsed, bool armed);
#endif
