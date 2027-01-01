#include "FreeRTOS.h"
#include "rmec_isr_diagnostics.h"
#include "rmec_task_registry.h"
#include "robot_diagnostics.h"
#include "robot_ports.h"
#include "robot_supervision.h"
#include "robot_tx.h"
#include "task.h"
#ifdef RMEC_BMI088_EXAMPLE
#include "wheeled_imu.h"
#endif
static const rmec_robot_ports_t *io;
static bool monitor_only;
static rmec_robot_control_t robot;
static rmec_can_instance_t can;
static rmec_motor_supervision_t supervision;
static rmec_robot_input_t input;
static StaticTask_t storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t stack[512];
volatile uint32_t rmec_robot_arm;
volatile rmec_diag_critical_history_t rmec_robot_critical;
static const rmec_task_contract_t contract = {.name = "Robot control",
                                              .period_ms = RMEC_ROBOT_PERIOD_MS,
                                              .budget_ms = 2,
                                              .stack_words = 512,
                                              .priority = 1};
rmec_task_registry_t rmec_robot_tasks;
rmec_fault_slot_t rmec_robot_can_rx_fault, rmec_robot_can_tx_fault,
    rmec_robot_deadline_fault;
volatile rmec_status_t rmec_robot_can_status = RMEC_ERROR_NOT_INITIALIZED;
volatile rmec_can_fault_t rmec_robot_can_last_fault;
volatile uint32_t rmec_robot_can_generation;
rmec_robot_input_stats_t rmec_robot_input_stats;
enum {
  CAN_RETRY_MS = 100,
  CAN_START_SOURCE = 4,
  SUPERVISION_START_SOURCE = 5,
  CAN_START_ISOLATION_SOURCE = 6,
};

static void record_recovery(rmec_fault_slot_t *fault, uint32_t now) {
  if (rmec_fault_recover(fault, now)) {
    rmec_diag_retain_critical(&rmec_robot_critical, &fault->record);
    /* Preserve the final aggregate after rate-limited repeat reports. */
    if (fault->record.count > 1U) {
      (void)rmec_fault_write(&fault->record, rmec_robot_record_line, NULL);
    }
    (void)rmec_diag_event_write(RMEC_EVENT_RECOVER, now, fault->record.source,
                                rmec_robot_record_line, NULL);
  }
}

static void report_fault(rmec_fault_slot_t *fault, uint16_t source,
                         rmec_status_t status, rmec_diag_level_t level,
                         uint32_t now) {
  if (rmec_fault_report(fault, source, (uint16_t)status, level, now, 1000)) {
    rmec_diag_retain_critical(&rmec_robot_critical, &fault->record);
    (void)rmec_fault_write(&fault->record, rmec_robot_record_line, NULL);
  }
}

static void record_fault(rmec_fault_slot_t *fault, uint16_t source,
                         rmec_status_t status, uint32_t now) {
  report_fault(fault, source, status, RMEC_DIAG_ERROR, now);
}

static rmec_can_state_t can_state(void) {
  rmec_can_diagnostics_t diagnostics;
  (void)rmec_can_instance_diagnostics(&can, &diagnostics);
  rmec_robot_can_generation = diagnostics.generation;
  if (diagnostics.last_fault != RMEC_CAN_NO_FAULT) {
    rmec_robot_can_last_fault = diagnostics.last_fault;
  }
  return diagnostics.state;
}

static rmec_status_t start_can(const rmec_can_config_t *config) {
  rmec_status_t status = rmec_can_instance_init(&can, io->can);
  if (status == RMEC_OK) {
    status = rmec_can_instance_start(&can, config);
    (void)can_state();
  }
  return status;
}

static rmec_status_t release_can(void) {
  if (can_state() == RMEC_CAN_UNINITIALIZED) {
    return RMEC_OK;
  }
  rmec_status_t status = rmec_can_instance_stop(&can);
  if (status != RMEC_OK) {
    return status;
  }
  rmec_can_tx_result_t discarded;
  status = rmec_can_instance_take_tx(&can, &discarded);
  if (status != RMEC_OK && status != RMEC_ERROR_BUSY) {
    return status;
  }
  return rmec_can_instance_deinit(&can);
}

static rmec_status_t restart_can(const rmec_can_config_t *config) {
  const rmec_status_t status = release_can();
  return status == RMEC_OK ? start_can(config) : status;
}

static void run(void *argument) {
  (void)argument;
  const bool silent = monitor_only;
  const rmec_can_config_t config = {
      .filter_id = 0x200U, .filter_mask = 0x7f0U,
      .mode = silent ? RMEC_CAN_SILENT : RMEC_CAN_ACTIVE,
  };
  rmec_robot_arm = 0;
  rmec_fault_slot_t startup_fault = {0};
  rmec_status_t startup = start_can(&config);
  /* The instance classifies a start timeout as recoverable only when
   * the backend has confirmed isolation. */
  while (startup == RMEC_ERROR_TIMEOUT && can_state() == RMEC_CAN_STOPPED) {
    rmec_robot_can_status = startup;
    rmec_robot_arm = 0;
    record_fault(&startup_fault, CAN_START_SOURCE, startup,
                 rmec_time_now_ms(io->time));
    rmec_delay_ms(io->time, CAN_RETRY_MS);
    rmec_robot_arm = 0;
    startup = restart_can(&config);
  }
  const bool can_started = startup == RMEC_OK;
  uint32_t previous = rmec_time_now_ms(io->time);
  if (can_started) {
    record_recovery(&startup_fault, previous);
    if (!rmec_robot_supervision_start(&supervision, robot.config, previous)) {
      startup = RMEC_ERROR_INTERNAL;
    }
  }
  if (startup != RMEC_OK) {
    rmec_robot_can_status = startup;
    report_fault(&startup_fault,
                 can_started ? SUPERVISION_START_SOURCE : CAN_START_SOURCE,
                 startup, RMEC_DIAG_FATAL, previous);
    const rmec_status_t isolation = release_can();
    if (isolation != RMEC_OK) {
      const uint32_t now = rmec_time_now_ms(io->time);
      const rmec_fault_t fault = {
          .first_ms = now, .last_ms = now, .count = 1,
          .source = CAN_START_ISOLATION_SOURCE, .code = (uint16_t)isolation,
          .level = RMEC_DIAG_FATAL,
      };
      rmec_diag_retain_critical(&rmec_robot_critical, &fault);
      (void)rmec_fault_write(&fault, rmec_robot_record_line, NULL);
    }
    for (;;) {
      rmec_robot_arm = 0;
      vTaskDelay(pdMS_TO_TICKS(1000));
    }
  }
  rmec_robot_start_input(&input, io, &rmec_robot_input_stats);
  rmec_robot_arm = 0;
  rmec_robot_can_status = RMEC_OK;
  rmec_robot_tx_t tx = {
      .last_confirmed = {previous, previous},
      .groups = rmec_dji_group_set_mask(&robot.motors.group_set),
  };
  bool was_armed = false;
  rmec_can_rx_t rx = {0};
  bool can_down = false;
  uint32_t can_retry_at = 0;
  uint32_t gap_report_ms = 0;
  bool gap_reported = false;
  TickType_t release = xTaskGetTickCount();
  for (;;) {
    const uint32_t now = rmec_time_now_ms(io->time);
    (void)rmec_task_start(&rmec_robot_tasks, 0, now);
#ifdef RMEC_BMI088_EXAMPLE
    rmec_wheeled_imu_observe(io->time);
#endif
    const uint32_t elapsed = now - previous;
    previous = now;
    const bool gap = elapsed >= RMEC_ROBOT_FEEDBACK_TIMEOUT_MS;
    if (gap) {
      rx.empty_seen = false;
    }
    const bool previously_ready = rmec_robot_supervision_check(
        &supervision, &robot, now, !rx.empty_seen);
    rmec_robot_poll_inputs(&robot, now, gap);
    robot.inhibit |= !previously_ready;
    const uint32_t previous_gaps = rmec_robot_input_stats.stream_gaps;
    rmec_robot_read_input(&input, io, now, gap, &rmec_robot_input_stats);
    rmec_status_t rx_status = RMEC_ERROR_HARDWARE;
    if (!can_down) {
      rx_status =
          rmec_robot_supervision_receive(&supervision, &robot, &can, &rx, now);
      if (rx_status == RMEC_OK) {
        record_recovery(&rmec_robot_can_rx_fault, now);
      } else if (rx_status != RMEC_ERROR_NOT_INITIALIZED) {
        record_fault(&rmec_robot_can_rx_fault, 1, rx_status, now);
        if (can_state() == RMEC_CAN_FAULTED) {
          can_down = true;
          can_retry_at = now;
          rmec_robot_can_status = RMEC_ERROR_HARDWARE;
          rmec_robot_tx_trip(&tx);
        }
      }
    }
    const uint32_t rx_decision_ms = rmec_time_now_ms(io->time);
    if (!can_down && !silent && tx.pending) {
      const bool recovering = tx.faulted;
      const rmec_status_t status = rmec_robot_tx_collect(&tx, &can, rx_decision_ms);
      if (status == RMEC_OK && recovering && !tx.faulted) {
        rmec_robot_arm = 0;
        record_recovery(&rmec_robot_can_tx_fault, rx_decision_ms);
      } else if (status != RMEC_OK && status != RMEC_ERROR_BUSY) {
        rmec_robot_arm = 0;
        record_fault(&rmec_robot_can_tx_fault, 2, status, rx_decision_ms);
      }
    }
    if (rx_decision_ms - now > contract.budget_ms) {
      rmec_robot_poll_inputs(&robot, rx_decision_ms, true);
      robot.inhibit = true;
      rx.empty_seen = false;
      (void)rmec_robot_supervision_check(&supervision, &robot, rx_decision_ms,
                                         true);
    }
    rmec_can_frame_t command[2];
    const uint32_t input_decision_ms = rmec_time_now_ms(io->time);
    const bool input_deadline_missed =
        input_decision_ms - now > contract.budget_ms;
    rmec_robot_commit_input(&robot, &input, io, input_decision_ms,
                            input_deadline_missed, &rmec_robot_input_stats);
    if (rx_status != RMEC_OK && rx_status != RMEC_ERROR_NOT_INITIALIZED) {
      rmec_robot_invalidate_remote(&robot, input_decision_ms);
      rmec_robot_invalidate_referee(&robot, input_decision_ms);
    }
    if (input_decision_ms != now && rx.empty_seen) {
      robot.inhibit |= !rmec_robot_supervision_check(
          &supervision, &robot, input_decision_ms, false);
    }
    const bool requested = rmec_robot_control_step(
        &robot, input_decision_ms, elapsed,
        !silent && !can_down && !tx.faulted && rmec_robot_arm == 1U, command);
    const uint32_t output_ms = rmec_time_now_ms(io->time);
    const bool output_deadline_missed = output_ms - now > contract.budget_ms;
    if (output_deadline_missed) {
      rx.empty_seen = false;
    }
    const bool feedback_ready = rmec_robot_supervision_check(
        &supervision, &robot, output_ms, !rx.empty_seen);
    const bool tx_expired =
        !silent && !can_down && rmec_robot_tx_expired(&tx, output_ms);
    if (tx_expired) {
      rmec_robot_tx_trip(&tx);
      record_fault(&rmec_robot_can_tx_fault, 2, RMEC_ERROR_TIMEOUT, output_ms);
    }
    /* Inputs can reach their age limit during command calculation. */
    const bool inputs_fresh =
        output_ms - robot.command.received_ms < RMEC_REMOTE_TIMEOUT_MS &&
        output_ms - robot.referee_status.last_ms < RMEC_ROBOT_REFEREE_TIMEOUT_MS &&
        output_ms - robot.referee_power.last_ms < RMEC_ROBOT_REFEREE_TIMEOUT_MS;
    const bool armed = requested && inputs_fresh && feedback_ready && !tx.faulted;
    if (requested && !armed) {
      rmec_robot_supervision_stop_output(&robot, command);
    }
    rmec_robot_tx_update_arm(&tx, &rmec_robot_arm, was_armed, armed);
    was_armed = armed;
    if (!silent && !can_down) {
      const rmec_status_t status =
          rmec_robot_tx_send(&tx, &can, command, robot.safe_motor_frames, output_ms);
      if (status != RMEC_OK && status != RMEC_ERROR_BUSY) {
        rmec_robot_tx_trip(&tx);
        rmec_robot_arm = 0;
        was_armed = false;
        /* Service can observe an RX overrun after the output decision. */
        if (tx.pending && !tx.pending_safe &&
            can_state() == RMEC_CAN_RUNNING) {
          (void)rmec_can_instance_cancel(&can, tx.ticket, output_ms);
        }
        can_down = can_state() == RMEC_CAN_FAULTED;
        if (can_down) {
          can_retry_at = output_ms;
          rmec_robot_can_status = status;
        }
        rx.empty_seen = false;
        (void)rmec_robot_supervision_check(&supervision, &robot, output_ms, true);
        rmec_robot_supervision_stop_output(&robot, command);
        record_fault(&rmec_robot_can_tx_fault, 2, status, output_ms);
      }
    }
    if (rmec_robot_input_stats.stream_gaps != previous_gaps &&
        (!gap_reported || now - gap_report_ms >= 1000U)) {
      (void)rmec_diag_event_write(RMEC_EVENT_DROP, now,
                                  rmec_robot_input_stats.stream_gaps,
                                  rmec_robot_record_line, NULL);
      gap_reported = true;
      gap_report_ms = now;
    }
    rmec_robot_recover_input(&input, io, &rmec_robot_input_stats);
    /* A TX fault can be observed after the cycle's initial clock sample. */
    if (can_down && output_ms - can_retry_at >= CAN_RETRY_MS) {
      can_retry_at = output_ms;
      const rmec_status_t status = restart_can(&config);
      rmec_robot_can_status = status;
      rmec_robot_arm = 0;
      if (status == RMEC_OK) {
        can_down = false;
        rx.empty_seen = false;
        tx.pending = false;
        rmec_robot_tx_trip(&tx);
      }
    }
    const uint32_t stack_free_words = uxTaskGetStackHighWaterMark(NULL);
    const uint32_t finish_ms = rmec_time_now_ms(io->time);
    (void)rmec_task_finish(&rmec_robot_tasks, 0, finish_ms, stack_free_words);
    /* Classify the cycle once. Preserve the output timestamp when it was
     * already late. */
    if (output_deadline_missed || finish_ms - now > contract.budget_ms) {
      const uint32_t fault_ms = output_deadline_missed ? output_ms : finish_ms;
      if (was_armed) {
        rmec_robot_tx_update_arm(&tx, &rmec_robot_arm, was_armed, false);
        was_armed = false;
        /* Leave the ticket pending until CAN supplies its terminal result. */
        if (tx.pending && !tx.pending_safe) {
          const rmec_status_t cancelled =
              rmec_can_instance_cancel(&can, tx.ticket, finish_ms);
          if (can_state() == RMEC_CAN_FAULTED) {
            can_down = true;
            can_retry_at = finish_ms;
            rmec_robot_can_status = cancelled;
            record_fault(&rmec_robot_can_tx_fault, 2, cancelled, finish_ms);
          }
        }
        rx.empty_seen = false;
        (void)rmec_robot_supervision_check(&supervision, &robot, finish_ms, true);
        rmec_robot_supervision_stop_output(&robot, command);
      }
      /* An earlier output decision may already have revoked the arm request. */
      rmec_robot_invalidate_remote(&robot, finish_ms);
      rmec_robot_invalidate_referee(&robot, finish_ms);
      input.require_fresh_pair = true;
      if (rmec_fault_report(&rmec_robot_deadline_fault, 3, RMEC_ERROR_TIMEOUT,
                            RMEC_DIAG_ERROR, fault_ms, 1000)) {
        rmec_diag_retain_critical(&rmec_robot_critical,
                                  &rmec_robot_deadline_fault.record);
        (void)rmec_diag_event_write(RMEC_EVENT_TIMEOUT, fault_ms,
                                    rmec_robot_deadline_fault.record.count,
                                    rmec_robot_record_line, NULL);
      }
    } else if (!gap) {
      record_recovery(&rmec_robot_deadline_fault, finish_ms);
    }
    (void)xTaskPeriodicDelay(&release, pdMS_TO_TICKS(RMEC_ROBOT_PERIOD_MS));
  }
}

bool rmec_robot_create_task(const rmec_robot_ports_t *ports,
                            const rmec_robot_config_t *config, bool silent) {
  if (!ports || !config ||
      !rmec_task_register(&rmec_robot_tasks, 0, RMEC_TASK_PERIODIC, contract)) {
    return false;
  }
  if (rmec_robot_init(&robot, config)) {
    io = ports;
    monitor_only = silent;
    if (xTaskCreateStatic(run, "Robot control", 512U, NULL, 1U, stack,
                          &storage) != NULL) {
      return true;
    }
    io = NULL;
    monitor_only = false;
  }
  /* The application owns this registry slot and no task was created. */
  rmec_robot_tasks.slots[0] = (rmec_task_slot_t){0};
  return false;
}
