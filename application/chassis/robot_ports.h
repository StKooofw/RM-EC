#ifndef RMEC_ROBOT_PORTS_H
#define RMEC_ROBOT_PORTS_H
#include "rmec_can_instance.h"
#include "rmec_time.h"
#include "rmec_uart_async.h"
#include "robot_control.h"
typedef struct rmec_robot_ports {
    const rmec_time_source_t *time;
    const rmec_can_binding_t *can;
    rmec_uart_async_t *dbus, *referee;
    rmec_uart_async_profile_t dbus_profile, referee_profile;
} rmec_robot_ports_t;
enum { RMEC_ROBOT_PERIOD_MS = 3, RMEC_ROBOT_REFEREE_DRAIN_LIMIT = 384 };
typedef struct {
    uint32_t attempts, restarts;
    rmec_status_t fault, last_result;
} rmec_robot_uart_recovery_stats_t;

typedef struct {
    uint32_t max_age_ms, stale_bytes, drain_limit_hits, stream_gaps;
    rmec_status_t dbus_start, referee_start;
    uint32_t referee_rx_dropped, referee_rx_high_water, referee_rx_gaps;
    rmec_robot_uart_recovery_stats_t dbus_recovery, referee_recovery;
    /* Unrejected commit snapshots at the DATA limit. FIFO hits are a subset of pending hits. */
    uint32_t drain_limit_checked, drain_pending_hits, drain_fifo_hits;
} rmec_robot_input_stats_t;
typedef struct {
    rmec_uart_async_state_t state;
    uint32_t generation, last_recovery_tick, observed_gaps;
    bool observed, discard_before, reject;
    bool recovery_pending, recovery_attempted, started, owned;
} rmec_robot_rx_stream_t;
typedef struct {
    rmec_robot_rx_stream_t dbus, referee;
    rmec_referee_t referee_parser;
    uint32_t cutoff_ms, dbus_first_ms, dbus_byte_ms, dbus_frame_ms, dbus_disarm_ms;
    uint8_t dbus_candidate[18], dbus_frame[18], dbus_used;
    unsigned int referee_accepted;
    bool referee_budget_exhausted;
    bool dbus_aligned, dbus_ready, dbus_disarm_seen, referee_inhibit, require_fresh_pair;
} rmec_robot_input_t;
void rmec_robot_start_input(rmec_robot_input_t *input, const rmec_robot_ports_t *ports,
                            rmec_robot_input_stats_t *stats);
void rmec_robot_stop_input(rmec_robot_input_t *input, const rmec_robot_ports_t *ports);
void rmec_robot_read_input(rmec_robot_input_t *input, const rmec_robot_ports_t *ports,
                           uint32_t now, bool scheduler_gap, rmec_robot_input_stats_t *stats);
void rmec_robot_commit_input(rmec_robot_control_t *robot, rmec_robot_input_t *input,
                             const rmec_robot_ports_t *ports, uint32_t now, bool deadline_missed,
                             rmec_robot_input_stats_t *stats);
/* The owning task calls this after committing input and handling safe output.
 * Retry timing uses the scheduler tick. Input timestamps keep the port time source. */
void rmec_robot_recover_input(rmec_robot_input_t *input, const rmec_robot_ports_t *ports,
                              rmec_robot_input_stats_t *stats);
bool rmec_robot_create_task(const rmec_robot_ports_t *ports, const rmec_robot_config_t *config, bool silent);
#endif
