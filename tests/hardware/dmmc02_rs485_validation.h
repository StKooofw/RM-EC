#ifndef DMMC02_RS485_VALIDATION_H
#define DMMC02_RS485_VALIDATION_H

#include "rmec_rs485_async.h"

typedef enum {
    RMEC_RS485_BENCH_IDLE,
    RMEC_RS485_BENCH_RESTART_RX,
    RMEC_RS485_BENCH_ARM_TX,
    RMEC_RS485_BENCH_CANCEL_PREFIX,
    RMEC_RS485_BENCH_TIMEOUT_PREFIX,
    RMEC_RS485_BENCH_SEND_PATTERN,
} rmec_rs485_bench_command_t;

typedef struct {
    bool seen;
    uint8_t byte;
    uint32_t generation;
    uint32_t observed_ms;
    uint32_t gap_flags;
} rmec_rs485_bench_first_rx_t;

typedef struct {
    rmec_status_t run_status;
    rmec_status_t command_status;
    uint32_t commands;
    bool tx_armed;
    uint32_t rx_bytes;
    uint32_t rx_gaps;
    uint32_t gap_flags;
    uint32_t rx_generation;
    uint8_t last_rx_byte;
    uint32_t rcc_mux_initial;
    uint32_t rcc_mux_last;
    bool rcc_mux_changed;
    uint32_t tx_started_ms; /* Submission time of the published terminal. */
    uint32_t tx_terminal_ms;
    rmec_status_t tx_submit_status;
    uint32_t tx_accepted;
    uint32_t terminals;
    rmec_rs485_tx_result_t terminal;
    rmec_rs485_bench_first_rx_t first_rx;
} rmec_rs485_bench_observation_t;

/* The debugger posts one word while the CPU is running. The foreground owns
 * the port and clears the word after reading it. */
extern volatile uint32_t rmec_rs485_bench_command;
extern volatile rmec_rs485_bench_observation_t rmec_rs485_bench_observation;
/* Last four RX bytes in wire order, newest in bits 7:0. Cleared on GAP. */
extern volatile uint32_t rmec_rs485_bench_rx_tail;

void dmmc02_rs485_observe_start(void);
void dmmc02_rs485_observe_poll(void);

#endif
