#include "dmmc02_rs485_validation.h"

#include "rmec_rs485.h"
#include "stm32h7xx_hal.h"

enum {
    ECHO_TIMEOUT_MS = 30U,
    PREFIX_TIMEOUT_MS = 2U,
};

volatile uint32_t rmec_rs485_bench_command;
volatile uint32_t rmec_rs485_bench_rx_tail;
volatile rmec_rs485_bench_observation_t rmec_rs485_bench_observation;

static rmec_rs485_async_t port;
static bool claim_held;
static bool tx_pending;
static uint32_t pending_started_ms;
static bool hold_prefix;
static bool waiting_first_rx;
#ifdef RMEC_RS485_ECHO_BENCH
enum { ECHO_INTERBYTE_TIMEOUT_MS = 10U };

static const uint8_t echo_request[] = {0xa5, 0x5a, 0x52};
static size_t matched;
static uint32_t last_frame_byte_ms;
#endif

static uint32_t read_clock_mux(void)
{
    return RCC->D2CCIP2R & RCC_D2CCIP2R_USART28SEL;
}

static void sample_clock_mux(void)
{
    const uint32_t mux = read_clock_mux();
    rmec_rs485_bench_observation.rcc_mux_last = mux;
    if (mux != rmec_rs485_bench_observation.rcc_mux_initial) {
        rmec_rs485_bench_observation.rcc_mux_changed = true;
    }
}

static rmec_status_t start_port(bool enable_tx, uint32_t now)
{
    rmec_rs485_bench_observation.tx_armed = false;
    waiting_first_rx = false;
#ifdef RMEC_RS485_ECHO_BENCH
    matched = 0U;
#endif
    if (claim_held) {
        rmec_status_t status = rmec_rs485_async_stop(&port, now);
        if (status == RMEC_ERROR_HARDWARE) { status = rmec_rs485_async_recover_quiesce(&port); }
        if (status != RMEC_OK) { return status; }
        status = rmec_rs485_async_deinit(&port);
        if (status != RMEC_OK) { return status; }
        claim_held = false;
    }

    const rmec_status_t status = dmmc02_rs485_p4_init(&port);
    if (status != RMEC_OK) { return status; }
    claim_held = true;
    const rmec_status_t started = rmec_rs485_async_start(&port, enable_tx);
    if (started == RMEC_OK) { rmec_rs485_bench_observation.tx_armed = enable_tx; }
    return started;
}

void dmmc02_rs485_observe_start(void)
{
    rmec_rs485_bench_observation.command_status = RMEC_ERROR_NOT_INITIALIZED;
    rmec_rs485_bench_observation.tx_submit_status = RMEC_ERROR_NOT_INITIALIZED;
    rmec_rs485_bench_observation.rcc_mux_initial = read_clock_mux();
    rmec_rs485_bench_observation.run_status = start_port(false, HAL_GetTick());
    sample_clock_mux();
}

#ifdef RMEC_RS485_ECHO_BENCH
static rmec_status_t submit(const uint8_t *bytes, size_t size, uint32_t now, uint32_t timeout,
                            rmec_rs485_ticket_t *ticket)
{
    const rmec_status_t status = rmec_rs485_async_submit(&port, bytes, size, now, timeout, ticket);
    rmec_rs485_bench_observation.tx_submit_status = status;
    if (status == RMEC_OK) {
        pending_started_ms = now;
        ++rmec_rs485_bench_observation.tx_accepted;
        tx_pending = true;
        waiting_first_rx = false;
    }
    return status;
}

static rmec_status_t submit_prefix(bool cancel, uint32_t now)
{
    if (!rmec_rs485_bench_observation.tx_armed) { return RMEC_ERROR_NOT_SUPPORTED; }
    const uint8_t bytes[] = {cancel ? 0xc3U : 0x3cU, 0x69U, 0x96U};
    rmec_rs485_ticket_t ticket;
    const rmec_status_t status = submit(bytes, sizeof bytes, now,
                                        cancel ? ECHO_TIMEOUT_MS : PREFIX_TIMEOUT_MS, &ticket);
    if (status != RMEC_OK) { return status; }
    const rmec_status_t serviced = rmec_rs485_async_service(&port, now);
    if (serviced != RMEC_OK) { return serviced; }
    if (cancel) { return rmec_rs485_async_cancel(&port, ticket, now); }
    hold_prefix = true;
    return RMEC_OK;
}
#endif

static rmec_status_t handle_command(uint32_t command, uint32_t now)
{
    if (tx_pending) { return RMEC_ERROR_BUSY; }
    switch (command) {
    case RMEC_RS485_BENCH_RESTART_RX:
        rmec_rs485_bench_observation.run_status = start_port(false, now);
        return rmec_rs485_bench_observation.run_status;
#ifdef RMEC_RS485_ECHO_BENCH
    case RMEC_RS485_BENCH_ARM_TX:
        if (rmec_rs485_bench_observation.run_status != RMEC_OK) { return RMEC_ERROR_HARDWARE; }
        if (rmec_rs485_bench_observation.tx_armed) { return RMEC_ERROR_BUSY; }
        rmec_rs485_bench_observation.run_status = start_port(true, now);
        return rmec_rs485_bench_observation.run_status;
    case RMEC_RS485_BENCH_CANCEL_PREFIX:
        return submit_prefix(true, now);
    case RMEC_RS485_BENCH_TIMEOUT_PREFIX:
        return submit_prefix(false, now);
    case RMEC_RS485_BENCH_SEND_PATTERN: {
        if (!rmec_rs485_bench_observation.tx_armed) { return RMEC_ERROR_NOT_SUPPORTED; }
        static const uint8_t pattern[] = {0x00U, 0x55U, 0xa5U, 0xffU};
        rmec_rs485_ticket_t ticket;
        return submit(pattern, sizeof pattern, now, ECHO_TIMEOUT_MS, &ticket);
    }
#endif
    default:
        return RMEC_ERROR_NOT_SUPPORTED;
    }
}

static void service_tx(uint32_t now)
{
    if (hold_prefix && now - pending_started_ms < PREFIX_TIMEOUT_MS) {
        return;
    }
    hold_prefix = false;
    const rmec_status_t status = rmec_rs485_async_service(&port, now);
    rmec_rs485_tx_result_t result;
    if (rmec_rs485_async_take_result(&port, &result) == RMEC_OK) {
        rmec_rs485_bench_observation.first_rx = (rmec_rs485_bench_first_rx_t){0};
        rmec_rs485_bench_observation.terminal = result;
        rmec_rs485_bench_observation.tx_started_ms = pending_started_ms;
        rmec_rs485_bench_observation.tx_terminal_ms = now;
        ++rmec_rs485_bench_observation.terminals;
        tx_pending = false;
        waiting_first_rx = result.rx_turnaround_observed;
        sample_clock_mux();
    }
    if (status != RMEC_OK) {
        rmec_rs485_bench_observation.run_status = status;
        rmec_rs485_bench_observation.tx_armed = false;
    }
}

static void receive_one(uint32_t now)
{
    rmec_rs485_rx_event_t event;
    const rmec_status_t status = rmec_rs485_async_receive(&port, &event);
    if (status == RMEC_ERROR_HARDWARE) {
        rmec_rs485_bench_observation.run_status = status;
        rmec_rs485_bench_observation.tx_armed = false;
    }
    if (status != RMEC_OK) { return; }
    rmec_rs485_bench_observation.rx_generation = event.generation;
    if (event.gap) {
        rmec_rs485_bench_rx_tail = 0U;
        ++rmec_rs485_bench_observation.rx_gaps;
        rmec_rs485_bench_observation.gap_flags = event.gap;
        if (waiting_first_rx) { rmec_rs485_bench_observation.first_rx.gap_flags |= event.gap; }
#ifdef RMEC_RS485_ECHO_BENCH
        matched = 0U;
#endif
        return;
    }
    rmec_rs485_bench_rx_tail = (rmec_rs485_bench_rx_tail << 8) | event.byte;
    rmec_rs485_bench_observation.last_rx_byte = event.byte;
    if (waiting_first_rx) {
        rmec_rs485_bench_observation.first_rx.byte = event.byte;
        rmec_rs485_bench_observation.first_rx.generation = event.generation;
        rmec_rs485_bench_observation.first_rx.observed_ms = now;
        rmec_rs485_bench_observation.first_rx.seen = true;
        waiting_first_rx = false;
    }
    ++rmec_rs485_bench_observation.rx_bytes;
#ifdef RMEC_RS485_ECHO_BENCH
    if (tx_pending || !rmec_rs485_bench_observation.tx_armed) { return; }
    if (matched == sizeof echo_request) {
        const uint8_t reply[] = {0xa5, 0x5a, 0x72, event.byte};
        rmec_rs485_ticket_t ticket;
        (void)submit(reply, sizeof reply, now, ECHO_TIMEOUT_MS, &ticket);
        matched = 0U;
    } else if (event.byte == echo_request[matched]) {
        ++matched;
    } else {
        matched = event.byte == echo_request[0] ? 1U : 0U;
    }
    if (matched != 0U) { last_frame_byte_ms = now; }
#endif
}

void dmmc02_rs485_observe_poll(void)
{
    const uint32_t now = HAL_GetTick();
#ifdef RMEC_RS485_ECHO_BENCH
    if (matched != 0U && now - last_frame_byte_ms >= ECHO_INTERBYTE_TIMEOUT_MS) {
        matched = 0U;
    }
#endif
    if (tx_pending) { service_tx(now); }
    if (claim_held) { receive_one(now); }
    const uint32_t command = rmec_rs485_bench_command;
    if (command != RMEC_RS485_BENCH_IDLE) {
        rmec_rs485_bench_command = RMEC_RS485_BENCH_IDLE;
        sample_clock_mux();
        rmec_rs485_bench_observation.command_status = handle_command(command, now);
        sample_clock_mux();
        ++rmec_rs485_bench_observation.commands;
    }
}
