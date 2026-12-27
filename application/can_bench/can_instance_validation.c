#include "FreeRTOS.h"
#include "task.h"
#include "rmec_can_instance.h"

#ifdef RMEC_CAN_BENCH_BOARD_C
#include "board_c_can.h"
#define CAN_BINDING rmec_board_c_can1_binding
#else
#include "dmmc02_can.h"
#define CAN_BINDING rmec_dmmc02_can1_binding
#endif

_Static_assert(configTICK_RATE_HZ == 1000U && sizeof(TickType_t) == sizeof(uint32_t),
               "CAN fixture uses a 32-bit 1 ms tick");

enum {
    SILENT = 1,
    LOOPBACK = 2,
    ACTIVE_ONCE = 3,
    HOLD_RX = 4,
    ACTIVE_FAULT_WINDOW = 5,
    RECOVER = 6,
    ACK_PEER = 7,
    ACK_HOLD_RX = 8,
    ACTIVE_BURST = 9,
    ACTIVE_PEER_ID = 10,
    ACTIVE_REJECT_ID = 11,
    BURST_COUNT = 16,
    PEER_WINDOW_MS = 15000,
    PROBE_ID = 0x6a0,
    PEER_ID = 0x6a1,
    REJECT_ID = 0x6a2,
    RX_BUDGET = 16,
    LOOPBACK_COUNT = 16,
    TX_WAIT_MS = 20,
    PROBE_WINDOW_MS = 100,
    RX_HOLD_MS = 250,
    FAULT_TX_LIMIT = 256,
    FAULT_WINDOW_MS = 1000,
};

typedef struct {
    uint32_t snapshot;
    uint32_t command_number, command, started_ms, finished_ms, now_ms;
    bool running;
    rmec_status_t command_status;
    rmec_status_t stop_status, deinit_status, init_status, start_status;
    rmec_status_t restore_status;
    bool bus_off_detected;
    bool recovery_tracking;
    uint32_t bus_off_detected_ms, bus_off_generation;
    uint32_t recovery_duration_ms, recovery_generation, recovery_rx_frames, recovery_rx_first_ms;
    rmec_can_diagnostics_t can;
    rmec_can_mode_t mode;
    uint32_t start_generation, start_rx_epoch;
    uint32_t rx_probe, rx_peer, rx_unexpected, rx_bad_payload, rx_out_of_order;
    uint32_t rx_first_sequence;
    uint32_t rx_last_sequence, rx_first_ms, rx_last_ms, rx_budget_hits;
    uint32_t rx_hardware_errors, rx_resync_steps, rx_last_empty_ms;
    uint32_t rx_read_paused_ms, rx_read_resumed_ms;
    uint32_t tx_sequence_base;
    uint32_t tx_accepted, tx_terminal, tx_enqueued, tx_controller_terminal, tx_sent, tx_ack;
    uint32_t tx_errors, tx_last_sequence;
    uint32_t tx_failed, tx_unconfirmed, tx_cancelled, tx_fault;
    rmec_can_ticket_t tx_last_ticket;
    rmec_can_tx_result_t last_tx;
} can_validation_report_t;

/* Write one aligned word from the debugger after running becomes false.
 * Read the report between equal, even snapshot values while the target runs. */
volatile uint32_t rmec_can_validation_command;
/* Set to a unique trial sequence before command 3 to bind the line trace. */
volatile uint32_t rmec_can_validation_sequence;
volatile can_validation_report_t rmec_can_validation_report;

static rmec_can_instance_t instance;
static can_validation_report_t report;
static bool rx_sequence_initialized;
static bool can_claimed;
static bool previous_bus_off_detected;
static uint32_t previous_bus_off_detected_ms, previous_bus_off_generation;
static StaticTask_t task_storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t task_stack[384];

static uint32_t now_ms(void)
{
    return (uint32_t)xTaskGetTickCount();
}

static void publish(void)
{
    (void)rmec_can_instance_diagnostics(&instance, &report.can);
    report.now_ms = now_ms();
    report.snapshot = rmec_can_validation_report.snapshot + 1U;
    rmec_can_validation_report.snapshot = report.snapshot;
    rmec_can_validation_report = report;
    rmec_can_validation_report.snapshot = report.snapshot + 1U;
}

static void take_tx(void)
{
    rmec_can_tx_result_t result;
    if (rmec_can_instance_take_tx(&instance, &result) != RMEC_OK) { return; }
    report.last_tx = result;
    ++report.tx_terminal;
    report.tx_enqueued += result.controller_enqueued;
    report.tx_controller_terminal += result.controller_terminal;
    report.tx_sent += result.outcome == RMEC_CAN_TX_SENT;
    report.tx_ack += result.link_ack;
    report.tx_failed += result.outcome == RMEC_CAN_TX_FAILED;
    report.tx_unconfirmed += result.outcome == RMEC_CAN_TX_UNCONFIRMED;
    report.tx_cancelled += result.outcome == RMEC_CAN_TX_CANCELLED;
    report.tx_fault += result.outcome == RMEC_CAN_TX_FAULT;
    if (result.ticket.generation != report.tx_last_ticket.generation ||
        result.ticket.request != report.tx_last_ticket.request) {
        ++report.tx_errors;
    }
}

static rmec_status_t enter_mode(rmec_can_mode_t mode)
{
    const rmec_can_config_t config = {.filter_id = PROBE_ID, .filter_mask = 0x7fe, .mode = mode};
    if (can_claimed) {
        report.stop_status = rmec_can_instance_stop(&instance);
        take_tx();
        if (report.stop_status != RMEC_OK) { return report.stop_status; }
        report.deinit_status = rmec_can_instance_deinit(&instance);
        if (report.deinit_status != RMEC_OK) { return report.deinit_status; }
        can_claimed = false;
    }
    report.init_status = rmec_can_instance_init(&instance, &CAN_BINDING);
    if (report.init_status != RMEC_OK) { return report.init_status; }
    can_claimed = true;
    report.start_status = rmec_can_instance_start(&instance, &config);
    if (report.start_status == RMEC_OK) { report.mode = mode; }
    return report.start_status;
}

static rmec_can_frame_t probe_frame(uint32_t sequence)
{
    return (rmec_can_frame_t){.id = PROBE_ID, .length = 8,
        .data = {0x52, 0x4d, 0xec, 0x04, (uint8_t)sequence, (uint8_t)(sequence >> 8U),
                 (uint8_t)(sequence >> 16U), (uint8_t)(sequence >> 24U)}};
}

static bool record_rx(const rmec_can_rx_result_t *rx)
{
    const rmec_can_frame_t *frame = &rx->frame;
    if (frame->id == PROBE_ID) { ++report.rx_probe; }
    else if (frame->id == PEER_ID) { ++report.rx_peer; }
    else {
        ++report.rx_unexpected;
        return false;
    }
    if (frame->length != 8U || frame->data[0] != 0x52U || frame->data[1] != 0x4dU ||
        frame->data[2] != 0xecU || frame->data[3] != 0x04U) {
        ++report.rx_bad_payload;
        return false;
    }
    const uint32_t sequence = (uint32_t)frame->data[4] | ((uint32_t)frame->data[5] << 8U) |
                              ((uint32_t)frame->data[6] << 16U) | ((uint32_t)frame->data[7] << 24U);
    const uint32_t received_ms = now_ms();
    if (!rx_sequence_initialized) {
        report.rx_first_sequence = sequence;
        report.rx_first_ms = received_ms;
        rx_sequence_initialized = true;
    } else if (sequence != report.rx_last_sequence + 1U) {
        ++report.rx_out_of_order;
    }
    report.rx_last_sequence = sequence;
    report.rx_last_ms = received_ms;
    return true;
}

static void receive(bool capture)
{
    for (unsigned int i = 0U; i < RX_BUDGET; ++i) {
        rmec_can_rx_result_t rx;
        const rmec_status_t status = rmec_can_instance_receive(&instance, &rx);
        if (!capture && (status == RMEC_OK || status == RMEC_ERROR_NOT_INITIALIZED)) { continue; }
        if (!capture) { return; }
        if (status == RMEC_OK) {
            const bool valid = record_rx(&rx);
            if (valid && report.recovery_tracking && rx.generation == report.recovery_generation &&
                report.recovery_rx_frames == 0U) {
                report.recovery_rx_first_ms = report.rx_last_ms;
            }
            if (valid && report.recovery_tracking && rx.generation == report.recovery_generation) {
                ++report.recovery_rx_frames;
            }
        }
        else if (status == RMEC_ERROR_NOT_INITIALIZED) { ++report.rx_resync_steps; }
        else {
            if (status == RMEC_ERROR_BUSY) { report.rx_last_empty_ms = now_ms(); }
            if (status == RMEC_ERROR_HARDWARE) { ++report.rx_hardware_errors; }
            return;
        }
    }
    if (capture) { ++report.rx_budget_hits; }
}

static rmec_can_state_t state(void)
{
    rmec_can_diagnostics_t diagnostics;
    (void)rmec_can_instance_diagnostics(&instance, &diagnostics);
    return diagnostics.state;
}

static void remember_bus_off(void)
{
    rmec_can_diagnostics_t diagnostics;
    (void)rmec_can_instance_diagnostics(&instance, &diagnostics);
    if (diagnostics.last_fault != RMEC_CAN_BUS_OFF) { return; }

    report.bus_off_detected = true;
    report.bus_off_detected_ms = now_ms();
    report.bus_off_generation = diagnostics.generation;
    previous_bus_off_detected = true;
    previous_bus_off_detected_ms = report.bus_off_detected_ms;
    previous_bus_off_generation = diagnostics.generation;
}

static void remember_generation(void)
{
    rmec_can_diagnostics_t diagnostics;
    (void)rmec_can_instance_diagnostics(&instance, &diagnostics);
    report.start_generation = diagnostics.generation;
    report.start_rx_epoch = diagnostics.rx_epoch;
}

static void probe(rmec_can_mode_t mode, uint32_t limit, uint32_t window_ms)
{
    report.command_status = enter_mode(mode);
    if (report.command_status != RMEC_OK) { return; }
    remember_generation();
    const uint32_t begin = now_ms();
    bool hold_pending = report.command == ACK_HOLD_RX;
    do {
        const uint32_t now = now_ms();
        const bool in_window = now - begin < window_ms;
        if (in_window && report.tx_accepted < limit && report.tx_accepted == report.tx_terminal) {
            report.tx_last_sequence = report.tx_sequence_base + report.tx_accepted;
            rmec_can_frame_t frame = probe_frame(report.tx_last_sequence);
            if (report.command == ACTIVE_PEER_ID) { frame.id = PEER_ID; }
            if (report.command == ACTIVE_REJECT_ID) { frame.id = REJECT_ID; }
            const rmec_status_t status = rmec_can_instance_submit(&instance, &frame, now, TX_WAIT_MS,
                                                                 &report.tx_last_ticket);
            if (status == RMEC_OK) { ++report.tx_accepted; }
            else { ++report.tx_errors; report.command_status = status; }
        }
        (void)rmec_can_instance_service(&instance, now);
        take_tx();
        if (state() == RMEC_CAN_FAULTED) {
            remember_bus_off();
            report.command_status = RMEC_ERROR_HARDWARE;
            return;
        }
        receive(true);
        if (state() == RMEC_CAN_FAULTED) {
            remember_bus_off();
            report.command_status = RMEC_ERROR_HARDWARE;
            return;
        }
        if (hold_pending && rx_sequence_initialized && now_ms() - begin < PEER_WINDOW_MS - RX_HOLD_MS) {
            hold_pending = false;
            report.rx_read_paused_ms = now_ms();
            publish();
            vTaskDelay(RX_HOLD_MS);
            report.rx_read_resumed_ms = now_ms();
            continue;
        }
        publish();
        if (report.command_status != RMEC_OK || !in_window) { break; }
        /* A zero TX budget keeps the controller receiving and ACKing for the full window. */
        if (limit != 0U && report.tx_terminal == limit &&
            (mode != RMEC_CAN_INTERNAL_LOOPBACK || report.rx_probe >= limit)) { break; }
        vTaskDelay(1U);
    } while (true);

    /* End the deliberate transmit window in silent mode. A fault keeps the claim. */
    report.restore_status = enter_mode(RMEC_CAN_SILENT);
    if (report.restore_status != RMEC_OK) { report.command_status = report.restore_status; }
}

static void run(uint32_t command)
{
    const uint32_t number = report.command_number + 1U;
    const bool bus_off_detected = previous_bus_off_detected;
    const uint32_t bus_off_detected_ms = previous_bus_off_detected_ms;
    const uint32_t bus_off_generation = previous_bus_off_generation;
    report = (can_validation_report_t){
        .command_number = number,
        .command = command,
        .running = true,
        .started_ms = now_ms(),
        .mode = report.mode,
        .stop_status = RMEC_ERROR_NOT_INITIALIZED,
        .tx_sequence_base = rmec_can_validation_sequence,
        .deinit_status = RMEC_ERROR_NOT_INITIALIZED,
        .init_status = RMEC_ERROR_NOT_INITIALIZED,
        .start_status = RMEC_ERROR_NOT_INITIALIZED,
        .restore_status = RMEC_ERROR_NOT_INITIALIZED,
        .bus_off_detected = bus_off_detected,
        .bus_off_detected_ms = bus_off_detected_ms,
        .bus_off_generation = bus_off_generation,
    };
    rx_sequence_initialized = false;
    remember_generation();
    publish();
    if (state() == RMEC_CAN_FAULTED && command != RECOVER) {
        report.command_status = RMEC_ERROR_HARDWARE;
    } else {
        switch (command) {
        case SILENT:
            report.command_status = enter_mode(RMEC_CAN_SILENT);
            remember_generation();
            break;
        case LOOPBACK: probe(RMEC_CAN_INTERNAL_LOOPBACK, LOOPBACK_COUNT, PROBE_WINDOW_MS); break;
        case ACTIVE_ONCE:
        case ACTIVE_PEER_ID:
        case ACTIVE_REJECT_ID: probe(RMEC_CAN_ACTIVE, 1U, PROBE_WINDOW_MS); break;
        case ACK_PEER:
        case ACK_HOLD_RX: probe(RMEC_CAN_ACTIVE, 0U, PEER_WINDOW_MS); break;
        case ACTIVE_BURST: probe(RMEC_CAN_ACTIVE, BURST_COUNT, PROBE_WINDOW_MS); break;
        case HOLD_RX:
            if (state() != RMEC_CAN_RUNNING || report.mode != RMEC_CAN_SILENT) {
                report.command_status = RMEC_ERROR_NOT_INITIALIZED;
                break;
            }
            report.rx_read_paused_ms = now_ms();
            publish();
            vTaskDelay(RX_HOLD_MS);
            report.rx_read_resumed_ms = now_ms();
            break;
        case ACTIVE_FAULT_WINDOW: probe(RMEC_CAN_ACTIVE, FAULT_TX_LIMIT, FAULT_WINDOW_MS); break;
        case RECOVER:
            report.command_status = state() == RMEC_CAN_FAULTED ? enter_mode(RMEC_CAN_SILENT) : RMEC_ERROR_BUSY;
            if (report.command_status == RMEC_OK) {
                rmec_can_diagnostics_t diagnostics;
                (void)rmec_can_instance_diagnostics(&instance, &diagnostics);
                report.recovery_tracking = true;
                report.recovery_generation = diagnostics.generation;
                previous_bus_off_detected = false;
            }
            break;
        default: report.command_status = RMEC_ERROR_INVALID_PARAM; break;
        }
    }
    report.finished_ms = now_ms();
    if (command == RECOVER) { report.recovery_duration_ms = report.finished_ms - report.started_ms; }
    report.running = false;
    publish();
}

static void validation_task(void *context)
{
    (void)context;
    run(SILENT);
    for (;;) {
        const uint32_t command = rmec_can_validation_command;
        if (command != 0U) {
            rmec_can_validation_command = 0U;
            run(command);
        }
        if (state() == RMEC_CAN_RUNNING) {
            (void)rmec_can_instance_service(&instance, now_ms());
            take_tx();
            /* Passive evidence belongs to SILENT, HOLD_RX or RECOVER. Keep
             * completed transmit reports stable until the next command. */
            receive(report.command == SILENT || report.command == HOLD_RX || report.command == RECOVER);
        }
        publish();
        vTaskDelay(1U);
    }
}

bool rmec_can_bench_create_task(void)
{
    return xTaskCreateStatic(validation_task, "CAN validation", sizeof(task_stack) / sizeof(task_stack[0]),
                             NULL, 1U, task_stack, &task_storage) != NULL;
}
