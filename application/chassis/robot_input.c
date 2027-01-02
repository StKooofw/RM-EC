#include "FreeRTOS.h"
#include "task.h"
#include "robot_ports.h"
#include "rmec_dbus.h"

#include <string.h>

enum { DBUS_EVENT_LIMIT = 63, RX_BATCH = 8, RX_RECOVERY_INTERVAL_MS = 100 };
/* Amortize RX service checks only in the high-rate build. Each critical section
 * still covers one event, and the task's DATA budget is unchanged. */
#ifdef RMEC_ROBOT_REFEREE_HIGH_RATE
enum { REFEREE_BATCH = 24 };
#else
enum { REFEREE_BATCH = RX_BATCH };
#endif

/* Round up to a whole scheduler tick at the configured rate. */
#define RX_RECOVERY_INTERVAL_TICKS (((uint64_t)RX_RECOVERY_INTERVAL_MS * configTICK_RATE_HZ + 999U) / 1000U)
_Static_assert(sizeof(TickType_t) == sizeof(uint32_t), "Robot recovery uses a 32-bit scheduler tick");
_Static_assert(RX_RECOVERY_INTERVAL_TICKS > 0U && RX_RECOVERY_INTERVAL_TICKS <= UINT32_MAX,
               "Robot recovery interval must fit in one scheduler tick counter cycle");

static rmec_status_t release_port(rmec_robot_rx_stream_t *stream, rmec_uart_async_t *uart)
{
    if (!stream->owned) { return RMEC_OK; }
    (void)rmec_uart_async_stop(uart);
    const rmec_status_t result = rmec_uart_async_deinit(uart);
    if (result == RMEC_OK) { stream->owned = false; }
    return result;
}

static bool retry_start(rmec_status_t status)
{
    return status == RMEC_ERROR_BUSY || status == RMEC_ERROR_NOT_INITIALIZED ||
           status == RMEC_ERROR_TIMEOUT || status == RMEC_ERROR_HARDWARE;
}

static rmec_status_t start_port(rmec_uart_async_t *uart, const rmec_uart_async_profile_t *profile,
                                rmec_robot_rx_stream_t *stream)
{
    /* Explicit restart and fault recovery must both finish our previous release. */
    const rmec_status_t released = release_port(stream, uart);
    if (released != RMEC_OK) {
        stream->recovery_pending = true;
        return released;
    }
    /* Deinit clears the UART counters. Start alone preserves them. */
    stream->observed_gaps = 0U;
    const rmec_status_t configured = rmec_uart_async_init(uart, profile);
    stream->owned = configured == RMEC_OK || configured == RMEC_ERROR_HARDWARE;
    if (configured != RMEC_OK) {
        /* Unsupported profiles at initial startup are permanent errors. */
        stream->recovery_pending = retry_start(configured);
        if (configured == RMEC_ERROR_HARDWARE) { (void)release_port(stream, uart); }
        return configured;
    }

    const rmec_status_t started = rmec_uart_async_start(uart);
    stream->recovery_pending = retry_start(started);
    if (started != RMEC_OK) { (void)release_port(stream, uart); }
    return started;
}

void rmec_robot_start_input(rmec_robot_input_t *input, const rmec_robot_ports_t *ports,
                            rmec_robot_input_stats_t *stats)
{
    stats->dbus_start = start_port(ports->dbus, &ports->dbus_profile, &input->dbus);
    input->dbus.started = stats->dbus_start == RMEC_OK;
    input->dbus.last_recovery_tick = xTaskGetTickCount();
    input->dbus.recovery_attempted = input->dbus.recovery_pending;
    stats->referee_start = start_port(ports->referee, &ports->referee_profile,
                                     &input->referee);
    input->referee.started = stats->referee_start == RMEC_OK;
    input->referee.last_recovery_tick = xTaskGetTickCount();
    input->referee.recovery_attempted = input->referee.recovery_pending;
}

void rmec_robot_stop_input(rmec_robot_input_t *input, const rmec_robot_ports_t *ports)
{
    input->referee.started = false;
    input->dbus.started = false;
    input->referee.recovery_pending = false;
    input->dbus.recovery_pending = false;
    (void)release_port(&input->referee, ports->referee);
    (void)release_port(&input->dbus, ports->dbus);
}

static void reset_dbus(rmec_robot_input_t *input)
{
    input->dbus_used = 0;
    input->dbus_aligned = false;
    input->dbus_ready = false;
    input->dbus_disarm_seen = false;
}

static void reset_referee(rmec_robot_input_t *input)
{
    input->referee_parser.used = 0;
    input->referee_parser.state_seen = false;
    input->referee_parser.power_seen = false;
    input->referee_accepted = 0;
    input->referee_inhibit = false;
}

static bool observe(rmec_robot_rx_stream_t *stream, const rmec_uart_async_status_t *status)
{
    const bool interrupted = status->state != RMEC_UART_ASYNC_RUNNING ||
        (stream->observed ? stream->state != status->state || stream->generation != status->rx_generation
                          : status->rx_gaps != 0U);
    stream->observed = true;
    stream->state = status->state;
    stream->generation = status->rx_generation;
    return interrupted;
}

static void observe_gap(rmec_robot_rx_stream_t *stream, uint32_t generation)
{
    /* Commit can see the generation change before the next drain sees its GAP.
     * Always reset framing, but invalidate only once for the same loss. */
    if (stream->generation != generation) {
        stream->reject = true;
        stream->generation = generation;
    }
}

static bool observe_inputs(rmec_robot_input_t *input, const rmec_robot_ports_t *ports,
                           rmec_robot_input_stats_t *stats)
{
    rmec_uart_async_status_t status;
    bool idle_pending = false;
    if (!input->dbus.owned || rmec_uart_async_get_status(ports->dbus, &status) != RMEC_OK ||
        observe(&input->dbus, &status)) {
        input->dbus.reject = true;
        reset_dbus(input);
    } else {
        idle_pending = status.rx_idle_pending &&
            input->dbus_used + status.rx_pending_bytes >= sizeof input->dbus_candidate;
    }
    const bool status_valid = input->referee.owned && rmec_uart_async_get_status(ports->referee, &status) == RMEC_OK;
    if (!status_valid || observe(&input->referee, &status)) {
        input->referee.reject = true;
        reset_referee(input);
    }
    if (!status_valid) { return idle_pending; }
    /* Include IRQs that arrived before the first observation of a new claim. */
    if (status.state != RMEC_UART_ASYNC_UNINITIALIZED) {
        stats->stream_gaps += status.rx_gaps - input->referee.observed_gaps;
    }
    input->referee.observed_gaps = status.rx_gaps;
    /* A suffix can still revoke permission, even below the hardware FIFO IRQ threshold. */
    if (input->referee_budget_exhausted) {
        const bool pending = status.rx_pending_bytes != 0U || status.rx_fifo_pending;
        input->referee_inhibit |= pending;
        if (!input->referee.reject) {
            ++stats->drain_limit_checked;
            stats->drain_pending_hits += pending;
            stats->drain_fifo_hits += status.rx_fifo_pending;
        }
    }
    stats->referee_rx_gaps = status.rx_gaps;
    stats->referee_rx_dropped = status.rx_known_dropped;
    stats->referee_rx_high_water = status.rx_high_water;
    return idle_pending;
}

static bool before_cutoff(rmec_robot_rx_stream_t *stream, uint32_t stamp, uint32_t cutoff)
{
    if (!stream->discard_before) { return false; }
    /* Queued events are ordered. Drop through the cutoff millisecond, even across wrap. */
    const uint32_t since = stamp - cutoff;
    if (since == 0U || since > UINT32_MAX / 2U) { return true; }
    stream->discard_before = false;
    return false;
}

static void reset_after_stall(rmec_robot_input_t *input, uint32_t now)
{
    input->cutoff_ms = now;
    input->dbus.discard_before = true;
    input->referee.discard_before = true;
    input->dbus.reject = true;
    input->referee.reject = true;
    reset_dbus(input);
    reset_referee(input);
}

static void drain_dbus(rmec_robot_input_t *input, const rmec_robot_ports_t *ports,
                       uint32_t cycle_ms, rmec_uart_async_event_t events[RX_BATCH])
{
    for (size_t left = DBUS_EVENT_LIMIT; left != 0U;) {
        const size_t capacity = left < RX_BATCH ? left : RX_BATCH;
        size_t count;
        if (rmec_uart_async_rx_drain(ports->dbus, events, capacity, &count) != RMEC_OK) {
            input->dbus.reject = true;
            reset_dbus(input);
            return;
        }
        for (size_t i = 0; i < count; ++i) {
            const rmec_uart_async_event_t *event = &events[i];
            if (event->type == RMEC_UART_ASYNC_GAP) {
                observe_gap(&input->dbus, event->rx_generation);
                reset_dbus(input);
            } else if (before_cutoff(&input->dbus, event->timestamp_ms, input->cutoff_ms)) {
                continue;
            } else if (event->type == RMEC_UART_ASYNC_IDLE) {
                if (input->dbus_aligned && input->dbus_used == sizeof input->dbus_candidate &&
                    input->dbus_byte_ms - input->dbus_first_ms < RMEC_REMOTE_TIMEOUT_MS) {
                    memcpy(input->dbus_frame, input->dbus_candidate, sizeof input->dbus_frame);
                    input->dbus_frame_ms = input->dbus_byte_ms;
                    input->dbus_ready = true;
                    /* A later motion command in the same drain must not hide a stop. */
                    rmec_dbus_t decoded;
                    if (rmec_dbus_decode(input->dbus_frame, sizeof input->dbus_frame, &decoded) &&
                        decoded.switch_right != 1U) {
                        input->dbus_disarm_seen = true;
                        input->dbus_disarm_ms = input->dbus_frame_ms;
                    }
                }
                input->dbus_aligned = true;
                input->dbus_used = 0;
            } else if (input->dbus_aligned && input->dbus_used <= sizeof input->dbus_candidate) {
                if (input->dbus_used < sizeof input->dbus_candidate) {
                    if (input->dbus_used == 0U) { input->dbus_first_ms = event->timestamp_ms; }
                    input->dbus_candidate[input->dbus_used] = event->byte;
                    input->dbus_byte_ms = event->timestamp_ms;
                }
                ++input->dbus_used;
            }
        }
        if (count < capacity) {
            /* A short drain proves the queue emptied. Only retire the cutoff
             * if this cycle began after it, before timestamp order can alias. */
            if (cycle_ms != input->cutoff_ms) { input->dbus.discard_before = false; }
            return;
        }
        left -= count;
    }
}

static void drain_referee(rmec_robot_input_t *input, const rmec_robot_ports_t *ports,
                          rmec_robot_input_stats_t *stats, uint32_t cycle_ms, rmec_uart_async_event_t events[REFEREE_BATCH])
{
    rmec_referee_t *parser = &input->referee_parser;
    size_t data_left = RMEC_ROBOT_REFEREE_DRAIN_LIMIT;
    /* Allow one coalesced GAP beyond the DATA budget. Bound work even under repeated IRQ faults. */
    for (size_t event_left = RMEC_ROBOT_REFEREE_DRAIN_LIMIT + 1U;
         event_left != 0U && data_left != 0U;) {
        size_t capacity = data_left < REFEREE_BATCH ? data_left : REFEREE_BATCH;
        if (event_left < capacity) { capacity = event_left; }
        size_t count;
        if (rmec_uart_async_rx_drain(ports->referee, events, capacity, &count) != RMEC_OK) {
            input->referee.reject = true;
            reset_referee(input);
            return;
        }
        /* Only a first empty batch proves silence since the previous cycle.
         * A queued suffix must be judged by its arrival time, not task latency. */
        if (count == 0U && event_left == RMEC_ROBOT_REFEREE_DRAIN_LIMIT + 1U) {
            rmec_referee_expire_partial(parser, cycle_ms);
        }
        const uint32_t now = rmec_time_now_ms(ports->time);
        for (size_t i = 0; i < count; ++i) {
            const rmec_uart_async_event_t *event = &events[i];
            if (event->type == RMEC_UART_ASYNC_GAP) {
                observe_gap(&input->referee, event->rx_generation);
                reset_referee(input);
                continue;
            }
            if (event->type != RMEC_UART_ASYNC_DATA) { continue; }
            --data_left;
            const uint32_t age = now - event->timestamp_ms;
            if (age > stats->max_age_ms) { stats->max_age_ms = age; }
            if (before_cutoff(&input->referee, event->timestamp_ms, input->cutoff_ms) ||
                age >= RMEC_ROBOT_REFEREE_TIMEOUT_MS) {
                ++stats->stale_bytes;
                parser->used = 0;
                continue;
            }
            const unsigned int accepted = rmec_referee_feed(parser, event->byte, event->timestamp_ms);
            input->referee_accepted |= accepted;
            input->referee_inhibit |= parser->feed_constraints != 0U;
        }
        if (count < capacity) {
            if (cycle_ms != input->cutoff_ms) { input->referee.discard_before = false; }
            break;
        }
        event_left -= count;
    }
    if (data_left == 0U) {
        ++stats->drain_limit_hits;
        input->referee_budget_exhausted = true;
    }
}

void rmec_robot_read_input(rmec_robot_input_t *input, const rmec_robot_ports_t *ports,
                           uint32_t now, bool scheduler_gap, rmec_robot_input_stats_t *stats)
{
    input->dbus.reject = false;
    input->referee.reject = false;
    input->dbus_ready = false;
    input->dbus_disarm_seen = false;
    input->referee_accepted = 0;
    input->referee_inhibit = false;
    input->referee_budget_exhausted = false;
    (void)observe_inputs(input, ports, stats);
    if (scheduler_gap || input->require_fresh_pair) {
        reset_after_stall(input, now);
        input->require_fresh_pair = false;
    }
    rmec_uart_async_event_t events[REFEREE_BATCH];
    if (input->dbus.owned) { drain_dbus(input, ports, now, events); }
    /* Retire only the unfinished tail, preserving a stop already decoded in this batch. */
    if (input->dbus_used != 0U &&
        rmec_time_now_ms(ports->time) - input->dbus_first_ms >= RMEC_REMOTE_TIMEOUT_MS) {
        input->dbus_used = 0U;
        input->dbus_aligned = false;
    }
    if (input->referee.owned) { drain_referee(input, ports, stats, now, events); }
}

void rmec_robot_commit_input(rmec_robot_control_t *robot, rmec_robot_input_t *input,
                             const rmec_robot_ports_t *ports, uint32_t now, bool deadline_missed,
                             rmec_robot_input_stats_t *stats)
{
    if (deadline_missed) { reset_after_stall(input, now); }
    /* A silent clock or IRQ loss after parsing cannot update the cached status.
     * Probe both receivers without consuming the next cycle's events. */
    size_t count;
    if (!input->dbus.owned || rmec_uart_async_rx_drain(ports->dbus, NULL, 0U, &count) != RMEC_OK) {
        input->dbus.reject = true;
        reset_dbus(input);
    }
    if (!input->referee.owned || rmec_uart_async_rx_drain(ports->referee, NULL, 0U, &count) != RMEC_OK) {
        input->referee.reject = true;
        reset_referee(input);
    }
    /* The generation snapshots define this decision's RX boundary. Later IRQs
     * are observed by the next task cycle. */
    /* A queued IDLE can close a disarm frame even with zero unread DATA. */
    if (observe_inputs(input, ports, stats)) { robot->inhibit = true; }
    if (input->dbus.reject) {
        rmec_robot_invalidate_remote(robot, now);
    } else if (input->dbus_ready && now - input->dbus_frame_ms < RMEC_REMOTE_TIMEOUT_MS) {
        (void)rmec_robot_remote(robot, input->dbus_frame, input->dbus_frame_ms);
    }
    if (input->dbus_disarm_seen && now - input->dbus_disarm_ms < RMEC_REMOTE_TIMEOUT_MS) {
        robot->inhibit = true;
    }
    if (input->referee.reject) {
        rmec_robot_invalidate_referee(robot, now);
    } else {
        rmec_robot_publish_referee(robot, &input->referee_parser, input->referee_accepted, now);
        robot->inhibit |= input->referee_inhibit;
    }
}

static bool recover_port(rmec_robot_rx_stream_t *stream, rmec_uart_async_t *uart,
                         const rmec_uart_async_profile_t *profile,
                         rmec_robot_uart_recovery_stats_t *stats)
{
    if (!stream->recovery_pending && (!stream->started || stream->state != RMEC_UART_ASYNC_FAULTED)) { return false; }
    const uint32_t tick = xTaskGetTickCount();
    if (stream->recovery_attempted && tick - stream->last_recovery_tick < RX_RECOVERY_INTERVAL_TICKS) {
        return false;
    }

    rmec_uart_async_status_t status;
    if (rmec_uart_async_get_status(uart, &status) != RMEC_OK) { return false; }
    if ((stream->owned && status.state == RMEC_UART_ASYNC_RUNNING) ||
        (!stream->recovery_pending && status.state != RMEC_UART_ASYNC_FAULTED)) {
        stream->recovery_pending = false;
        return false;
    }
    if (!stream->recovery_pending) {
        stats->fault = status.fault_status;
        stream->recovery_pending = true;
    }
    stream->recovery_attempted = true;
    stream->last_recovery_tick = tick;
    ++stats->attempts;

    stats->last_result = start_port(uart, profile, stream);
    if (stats->last_result == RMEC_OK) {
        stream->started = true;
        ++stats->restarts;
        return true;
    }
    /* The same fixed profile ran before the fault. Its shared clock source
     * may still be unavailable when the port is first reclaimed. */
    if (stream->started && stats->last_result == RMEC_ERROR_NOT_SUPPORTED) {
        stream->recovery_pending = true;
    }
    return false;
}

void rmec_robot_recover_input(rmec_robot_input_t *input, const rmec_robot_ports_t *ports,
                              rmec_robot_input_stats_t *stats)
{
    const bool dbus_restarted = recover_port(&input->dbus, ports->dbus, &ports->dbus_profile,
                                             &stats->dbus_recovery);
    const bool referee_restarted = recover_port(&input->referee, ports->referee, &ports->referee_profile,
                                                &stats->referee_recovery);
    /* Requalify both inputs without restarting the healthy port. */
    if (dbus_restarted || referee_restarted) { input->require_fresh_pair = true; }
}
