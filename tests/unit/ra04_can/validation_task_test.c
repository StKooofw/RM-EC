#include <setjmp.h>

#include "check.h"
#include "rmec_can_backend.h"
/* Exercise the actual firmware task without publishing its private debugger layout. */
#include "../../../application/can_bench/can_instance_validation.c"

#define INITIAL_TICK (UINT32_MAX - 1U)

static jmp_buf done;
static TaskFunction_t entry;
static TickType_t tick = INITIAL_TICK;
static rmec_can_mode_t controller_mode;
static rmec_can_hw_tx_t controller_tx;
static rmec_can_frame_t fifo;
static rmec_can_frame_t last_tx_frame;
static bool rx_pending, peer_ack, inject_bus_off;
static bool bus_off_on_restore, bus_off_in_receive, fail_silent_start;
static bool recovery_bad_sent;
static bool repeated_recovery_rx_sent;
static bool advance_tick_after_rx_timestamp;
static unsigned int events, submissions, starts, stage;
static uint32_t fault_generation, successful_recovery_generation;

static rmec_status_t start(void *context, const rmec_can_config_t *config)
{
    (void)context;
    CHECK(config->filter_id == PROBE_ID && config->filter_mask == 0x7feU);
    controller_mode = config->mode;
    controller_tx = RMEC_CAN_HW_PENDING;
    ++starts;
    if (controller_mode == RMEC_CAN_SILENT && fail_silent_start) { return RMEC_ERROR_TIMEOUT; }
    return RMEC_OK;
}

static bool quiesce(void *context)
{
    (void)context;
    rx_pending = false;
    return true;
}

static unsigned int read_events(void *context)
{
    (void)context;
    /* The final running snapshot precedes stop's last hardware observation. */
    if (bus_off_on_restore && controller_mode == RMEC_CAN_ACTIVE &&
        rmec_can_validation_report.tx_terminal == 1U) {
        bus_off_on_restore = false;
        return RMEC_CAN_HW_BUS_OFF;
    }
    const unsigned int result = events;
    events = 0U;
    return result;
}

static rmec_status_t read_fifo(void *context, rmec_can_frame_t *frame)
{
    (void)context;
    if (bus_off_in_receive && controller_mode == RMEC_CAN_ACTIVE) {
        bus_off_in_receive = false;
        events = RMEC_CAN_HW_BUS_OFF;
    }
    if (!rx_pending) { return RMEC_ERROR_BUSY; }
    *frame = fifo;
    rx_pending = false;
    if (stage == 9U && frame->data[4] == 12U) {
        /* The first valid recovery frame crosses a tick after its timestamp is sampled. */
        advance_tick_after_rx_timestamp = true;
    }
    return RMEC_OK;
}

static rmec_status_t enqueue(void *context, const rmec_can_frame_t *frame)
{
    (void)context;
    CHECK(controller_mode != RMEC_CAN_SILENT && frame->length == 8U);
    CHECK(frame->id == (stage == 17U ? 0x6a2U : stage == 18U ? 0x6a1U : 0x6a0U));
    last_tx_frame = *frame;
    ++submissions;
    if (controller_mode == RMEC_CAN_INTERNAL_LOOPBACK) {
        CHECK(!rx_pending);
        fifo = *frame;
        rx_pending = true;
        controller_tx = RMEC_CAN_HW_SENT;
    } else if (bus_off_in_receive) {
        controller_tx = RMEC_CAN_HW_PENDING;
    } else if (inject_bus_off) {
        events = RMEC_CAN_HW_BUS_OFF;
        controller_tx = RMEC_CAN_HW_UNCONFIRMED;
    } else {
        controller_tx = peer_ack ? RMEC_CAN_HW_SENT : RMEC_CAN_HW_UNCONFIRMED;
    }
    return RMEC_OK;
}

static rmec_can_hw_tx_t tx_state(void *context) { (void)context; return controller_tx; }
static void abort_tx(void *context) { (void)context; CHECK(false); }

static rmec_can_claim_t claim;
static const rmec_can_backend_t backend = {start, quiesce, read_events, read_fifo, enqueue, tx_state, abort_tx};
const rmec_can_binding_t CAN_BINDING = {.claim = &claim, .backend = &backend};

StaticTask_t *xTaskCreateStatic(TaskFunction_t function, const char *name, uint32_t stack_depth,
                              void *arg, unsigned int priority, StackType_t *stack, StaticTask_t *storage)
{
    CHECK(name != NULL && stack_depth > 0U && arg == NULL && priority == 1U && stack != NULL && storage != NULL);
    entry = function;
    return storage;
}

TickType_t xTaskGetTickCount(void)
{
    const TickType_t sampled = tick;
    if (advance_tick_after_rx_timestamp) {
        ++tick;
        advance_tick_after_rx_timestamp = false;
    }
    return sampled;
}

static void post_peer(uint32_t sequence)
{
    fifo = probe_frame(sequence);
    fifo.id = PEER_ID;
    rx_pending = true;
}

static void issue(uint32_t command)
{
    CHECK(!rmec_can_validation_report.running && rmec_can_validation_command == 0U);
    rmec_can_validation_command = command;
    ++stage;
}

void vTaskDelay(TickType_t ticks)
{
    const can_validation_report_t evidence = rmec_can_validation_report;
    CHECK((evidence.snapshot & 1U) == 0U && tick - INITIAL_TICK < 2U * PEER_WINDOW_MS + 2000U);
    tick += ticks;
    if (!evidence.running && evidence.command == RECOVER && stage == 9U) {
        CHECK(!rx_pending);
        if (!recovery_bad_sent) {
            post_peer(11U);
            fifo.data[0] = 0U;
            recovery_bad_sent = true;
        } else if (evidence.rx_bad_payload == 1U && evidence.recovery_rx_frames == 0U) {
            post_peer(12U);
        } else if (evidence.recovery_rx_frames == 1U) {
            post_peer(13U);
        }
    } else if (!evidence.running && evidence.command == RECOVER && stage == 10U &&
               evidence.command_status == RMEC_ERROR_BUSY && !repeated_recovery_rx_sent) {
        CHECK(!rx_pending);
        post_peer(14U);
        repeated_recovery_rx_sent = true;
    }
    if (evidence.running) {
        if (evidence.command == ACK_PEER) {
            CHECK(controller_mode == RMEC_CAN_ACTIVE && submissions == 20U);
            if (stage == 13U) { events = RMEC_CAN_HW_BUS_OFF; }
            else if (tick - evidence.started_ms == PEER_WINDOW_MS - 1U) {
                fifo = probe_frame(0x12345678U);
                rx_pending = true;
            }
        }
        if (evidence.command == ACK_HOLD_RX) {
            CHECK(controller_mode == RMEC_CAN_ACTIVE && submissions == 20U);
            if (ticks == RX_HOLD_MS) {
                CHECK(evidence.rx_peer == 1U && evidence.rx_read_paused_ms == evidence.now_ms);
                events = RMEC_CAN_HW_RX_OVERRUN;
                post_peer(101U);
            } else if (evidence.rx_peer == 0U) {
                post_peer(100U);
            } else if (evidence.rx_peer == 1U && evidence.rx_resync_steps >= 2U) {
                post_peer(200U);
            }
        } else if (ticks == RX_HOLD_MS) {
            CHECK(evidence.command == HOLD_RX && evidence.rx_read_paused_ms == evidence.now_ms);
            events = RMEC_CAN_HW_RX_OVERRUN;
            post_peer(9U);
        }
        return;
    }
    switch (stage) {
    case 0:
        CHECK(evidence.command == SILENT && evidence.command_status == RMEC_OK);
        CHECK(controller_mode == RMEC_CAN_SILENT && starts == 1U && submissions == 0U);
        post_peer(41U);
        fifo.data[0] = 0U;
        ++stage;
        break;
    case 1:
        CHECK(evidence.rx_bad_payload == 1U && evidence.tx_accepted == 0U);
        if (evidence.rx_peer == 1U) {
            CHECK(evidence.now_ms == UINT32_MAX && evidence.rx_last_ms == 0U);
            post_peer(42U);
            break;
        }
        if (evidence.rx_peer == 2U) {
            CHECK(evidence.now_ms == 0U && evidence.rx_last_sequence == 42U);
            CHECK(evidence.rx_first_ms == 0U && evidence.rx_last_ms == 0U && evidence.rx_out_of_order == 0U);
            post_peer(43U);
            break;
        }
        if (evidence.rx_peer == 3U) {
            CHECK(evidence.rx_last_sequence == 43U && evidence.rx_last_ms == 1U);
            CHECK(evidence.rx_first_ms == 0U && evidence.rx_out_of_order == 0U);
            post_peer(45U);
            break;
        }
        CHECK(evidence.rx_peer == 4U && evidence.rx_last_sequence == 45U);
        CHECK(evidence.rx_first_ms == 0U && evidence.rx_last_ms == 2U && evidence.rx_out_of_order == 1U);
        issue(LOOPBACK);
        break;
    case 2:
        CHECK(evidence.command == LOOPBACK && evidence.restore_status == RMEC_OK && evidence.mode == RMEC_CAN_SILENT);
        CHECK(evidence.tx_accepted == 16U && evidence.tx_terminal == 16U && evidence.tx_enqueued == 16U);
        CHECK(evidence.tx_controller_terminal == 16U && evidence.tx_sent == 16U && evidence.tx_ack == 0U);
        CHECK(evidence.rx_probe == 16U && evidence.rx_last_sequence == 15U && evidence.rx_out_of_order == 0U);
        rmec_can_validation_sequence = 0x10203040U;
        issue(ACTIVE_ONCE);
        break;
    case 3:
        CHECK(evidence.tx_accepted == 1U && evidence.tx_terminal == 1U &&
              evidence.tx_enqueued == 1U);
        CHECK(evidence.tx_unconfirmed == 1U && evidence.tx_sent == 0U && evidence.tx_ack == 0U);
        CHECK(evidence.tx_sequence_base == 0x10203040U && evidence.tx_last_sequence == 0x10203040U);
        CHECK(last_tx_frame.data[4] == 0x40U && last_tx_frame.data[5] == 0x30U &&
              last_tx_frame.data[6] == 0x20U && last_tx_frame.data[7] == 0x10U);
        peer_ack = true;
        issue(ACTIVE_ONCE);
        break;
    case 4:
        CHECK(evidence.tx_sent == 1U && evidence.tx_ack == 1U && evidence.last_tx.link_ack);
        CHECK(evidence.tx_last_ticket.generation == evidence.start_generation);
        CHECK(evidence.tx_last_sequence == 0x10203040U);
        CHECK(evidence.last_tx.ticket.generation == evidence.tx_last_ticket.generation &&
              evidence.last_tx.ticket.request == evidence.tx_last_ticket.request);
        issue(HOLD_RX);
        break;
    case 5:
        CHECK(evidence.rx_read_resumed_ms - evidence.rx_read_paused_ms == RX_HOLD_MS);
        CHECK(evidence.can.rx_overrun_events == 1U && evidence.can.rx_epoch != evidence.start_rx_epoch);
        CHECK(evidence.rx_peer == 0U && evidence.rx_resync_steps >= 2U);
        post_peer(10U);
        ++stage;
        break;
    case 6:
        CHECK(evidence.rx_peer == 1U && evidence.rx_first_sequence == 10U && evidence.rx_last_sequence == 10U);
        inject_bus_off = true;
        issue(ACTIVE_FAULT_WINDOW);
        break;
    case 7:
        CHECK(evidence.can.state == RMEC_CAN_FAULTED && evidence.can.last_fault == RMEC_CAN_BUS_OFF);
        CHECK(evidence.tx_accepted == 1U && evidence.tx_terminal == 1U && evidence.tx_ack == 0U);
        fault_generation = evidence.can.generation;
        inject_bus_off = false;
        ++stage;
        break;
    case 8:
        CHECK(evidence.can.generation == fault_generation && evidence.can.state == RMEC_CAN_FAULTED);
        CHECK(submissions == 19U);
        issue(RECOVER);
        break;
    case 9:
        if (evidence.recovery_rx_frames < 2U) {
            CHECK(rx_pending);
            break;
        }
        CHECK(evidence.can.state == RMEC_CAN_RUNNING && evidence.can.generation != fault_generation);
        CHECK(evidence.mode == RMEC_CAN_SILENT && submissions == 19U && evidence.tx_accepted == 0U);
        CHECK(evidence.stop_status == RMEC_OK && evidence.deinit_status == RMEC_OK);
        CHECK(evidence.init_status == RMEC_OK && evidence.start_status == RMEC_OK);
        CHECK(evidence.bus_off_detected && evidence.bus_off_generation == fault_generation);
        CHECK(evidence.recovery_tracking);
        CHECK(evidence.recovery_generation == evidence.can.generation);
        CHECK(evidence.recovery_duration_ms == evidence.finished_ms - evidence.started_ms);
        CHECK(evidence.recovery_rx_frames == 2U && evidence.rx_peer == 3U && evidence.rx_bad_payload == 1U);
        CHECK(evidence.rx_first_sequence == 12U && evidence.rx_last_sequence == 13U);
        CHECK(evidence.recovery_rx_first_ms == evidence.rx_first_ms);
        CHECK(evidence.rx_last_ms - evidence.rx_first_ms == 2U);
        CHECK(evidence.rx_out_of_order == 0U);
        successful_recovery_generation = evidence.recovery_generation;
        issue(RECOVER);
        break;
    case 10:
        CHECK(evidence.command == RECOVER && evidence.command_status == RMEC_ERROR_BUSY);
        CHECK(!evidence.recovery_tracking && evidence.recovery_generation == 0U);
        CHECK(evidence.can.state == RMEC_CAN_RUNNING && evidence.can.generation == successful_recovery_generation);
        if (evidence.rx_peer == 0U) {
            CHECK(rx_pending && repeated_recovery_rx_sent);
            break;
        }
        CHECK(evidence.rx_peer == 1U && evidence.rx_first_sequence == 14U && evidence.rx_last_sequence == 14U);
        CHECK(evidence.recovery_rx_frames == 0U && evidence.recovery_rx_first_ms == 0U);
        issue(ACTIVE_ONCE);
        break;
    case 11:
        CHECK(evidence.tx_terminal == 1U && evidence.tx_ack == 1U && submissions == 20U);
        CHECK(evidence.last_tx.ticket.generation != fault_generation && evidence.mode == RMEC_CAN_SILENT);
        CHECK(!evidence.recovery_tracking && evidence.recovery_rx_frames == 0U);
        CHECK(evidence.recovery_generation != evidence.last_tx.ticket.generation);
        issue(ACK_PEER);
        break;
    case 12:
        CHECK(evidence.finished_ms - evidence.started_ms == PEER_WINDOW_MS);
        CHECK(evidence.command_status == RMEC_OK && evidence.restore_status == RMEC_OK);
        CHECK(evidence.mode == RMEC_CAN_SILENT && controller_mode == RMEC_CAN_SILENT);
        CHECK(evidence.rx_probe == 1U && evidence.rx_last_sequence == 0x12345678U);
        CHECK(evidence.tx_accepted == 0U && submissions == 20U);
        issue(ACK_PEER);
        break;
    case 13:
        CHECK(evidence.command_status == RMEC_ERROR_HARDWARE && evidence.bus_off_detected);
        CHECK(evidence.can.state == RMEC_CAN_FAULTED && submissions == 20U);
        issue(RECOVER);
        break;
    case 14:
        CHECK(evidence.command_status == RMEC_OK);
        issue(ACK_HOLD_RX);
        break;
    case 15:
        CHECK(evidence.rx_read_resumed_ms - evidence.rx_read_paused_ms == RX_HOLD_MS);
        CHECK(evidence.can.rx_overrun_events == 2U && evidence.rx_resync_steps >= 2U);
        CHECK(evidence.rx_peer == 2U && evidence.rx_first_sequence == 100U && evidence.rx_last_sequence == 200U);
        CHECK(evidence.tx_accepted == 0U && evidence.mode == RMEC_CAN_SILENT);
        rmec_can_validation_sequence = 500U;
        issue(ACTIVE_BURST);
        break;
    case 16:
        CHECK(evidence.tx_accepted == 16U && evidence.tx_terminal == 16U && evidence.tx_ack == 16U);
        CHECK(evidence.tx_last_sequence == 515U && submissions == 36U && evidence.mode == RMEC_CAN_SILENT);
        rmec_can_validation_sequence = 600U;
        issue(ACTIVE_REJECT_ID);
        break;
    case 17:
        CHECK(evidence.tx_ack == 1U && submissions == 37U && evidence.mode == RMEC_CAN_SILENT);
        CHECK(last_tx_frame.id == 0x6a2U && last_tx_frame.data[4] == 0x58U);
        rmec_can_validation_sequence = 601U;
        issue(ACTIVE_PEER_ID);
        break;
    case 18:
        CHECK(evidence.tx_ack == 1U && submissions == 38U && evidence.mode == RMEC_CAN_SILENT);
        CHECK(last_tx_frame.id == 0x6a1U && last_tx_frame.data[4] == 0x59U);
        /* A passive fault can occur between two commands, including after recovery. */
        events = RMEC_CAN_HW_BUS_OFF;
        ++stage;
        break;
    case 19:
        CHECK(evidence.can.state == RMEC_CAN_FAULTED && evidence.bus_off_detected);
        CHECK(evidence.bus_off_generation == evidence.can.generation && evidence.tx_ack == 1U);
        fault_generation = evidence.can.generation;
        issue(RECOVER);
        break;
    case 20:
        CHECK(evidence.recovery_tracking && evidence.bus_off_generation == fault_generation);
        CHECK(evidence.recovery_generation != fault_generation);
        events = RMEC_CAN_HW_BUS_OFF;
        ++stage;
        break;
    case 21:
        CHECK(evidence.can.state == RMEC_CAN_FAULTED && !evidence.recovery_tracking);
        CHECK(evidence.bus_off_detected && evidence.bus_off_generation == evidence.recovery_generation);
        CHECK(evidence.bus_off_generation != fault_generation && evidence.bus_off_detected_ms == evidence.now_ms);
        issue(RECOVER);
        break;
    case 22:
        CHECK(evidence.command_status == RMEC_OK && evidence.recovery_tracking);
        CHECK(evidence.can.state == RMEC_CAN_RUNNING && evidence.mode == RMEC_CAN_SILENT);
        longjmp(done, 1);
    default: CHECK(false);
    }
}

static void check_late_faults(void)
{
    /* The last TX completed, but stop observes bus-off before silent restart. */
    bus_off_on_restore = true;
    run(ACTIVE_ONCE);
    CHECK(!bus_off_on_restore && report.tx_terminal == 1U && report.tx_ack == 1U);
    CHECK(report.restore_status == RMEC_ERROR_HARDWARE && report.command_status == RMEC_ERROR_HARDWARE);
    CHECK(report.can.state == RMEC_CAN_FAULTED && report.bus_off_detected);
    CHECK(report.bus_off_generation == report.start_generation && report.can.generation == report.start_generation);
    const uint32_t failed = report.bus_off_generation;
    const uint32_t detected = report.bus_off_detected_ms;

    /* A failed start can roll back to STOPPED. Only a successful 6 closes the fault. */
    fail_silent_start = true;
    run(RECOVER);
    CHECK(report.command_status == RMEC_ERROR_TIMEOUT && report.can.state == RMEC_CAN_STOPPED);
    CHECK(!report.recovery_tracking && report.bus_off_generation == failed);
    fail_silent_start = false;
    const unsigned int attempts = starts;
    run(ACTIVE_ONCE);
    CHECK(report.command_status == RMEC_ERROR_HARDWARE && starts == attempts);
    run(RECOVER);
    CHECK(report.command_status == RMEC_OK && report.mode == RMEC_CAN_SILENT);
    CHECK(report.recovery_tracking && report.recovery_generation != failed);
    CHECK(report.bus_off_generation == failed && report.bus_off_detected_ms == detected);

    /* RX observation can settle a still pending TX after service has returned. */
    bus_off_in_receive = true;
    run(ACTIVE_ONCE);
    CHECK(!bus_off_in_receive && report.command_status == RMEC_ERROR_HARDWARE && report.bus_off_detected);
    CHECK(report.tx_accepted == 1U && report.tx_terminal == 1U && report.tx_unconfirmed == 1U);
    CHECK(report.last_tx.stop_reason == RMEC_CAN_TX_BUS_OFF && report.tx_errors == 0U);
    CHECK(report.last_tx.ticket.generation == report.bus_off_generation);
    run(RECOVER);
    CHECK(report.command_status == RMEC_OK && report.recovery_tracking);
    CHECK(report.tx_accepted == 0U && report.tx_terminal == 0U && report.tx_errors == 0U);
}

int main(void)
{
    CHECK(rmec_can_bench_create_task() && entry != NULL);
    if (setjmp(done) == 0) { entry(NULL); CHECK(false); }
    stage = 0U;
    check_late_faults();
    return 0;
}
