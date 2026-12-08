#include "FreeRTOS.h"
#include "rmec_isr_diagnostics.h"
#include "rmec_task_registry.h"
#include "robot_diagnostics.h"
#include "robot_ports.h"
#include "robot_supervision.h"
#include "robot_tx.h"
#include "task.h"
static const rmec_robot_ports_t *io;
static bool monitor_only;
static rmec_robot_control_t robot;
static rmec_motor_supervision_t supervision;
static rmec_robot_input_t input;
static StaticTask_t storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t stack[512];
volatile uint32_t rmec_robot_arm;
static const rmec_task_contract_t contract = {.name = "Robot control",
                                              .period_ms = 3,
                                              .budget_ms = 2,
                                              .stack_words = 512,
                                              .priority = 1};
rmec_task_registry_t rmec_robot_tasks;
rmec_fault_slot_t rmec_robot_can_rx_fault, rmec_robot_can_tx_fault,
    rmec_robot_deadline_fault;
volatile rmec_status_t rmec_robot_can_status = RMEC_ERROR_NOT_INITIALIZED;
rmec_robot_input_stats_t rmec_robot_input_stats;

static void record_recovery(rmec_fault_slot_t *fault, uint32_t now) {
  if (rmec_fault_recover(fault, now)) {
    (void)rmec_diag_event_write(RMEC_EVENT_RECOVER, now, fault->record.source,
                                rmec_robot_record_line, NULL);
  }
}

static void run(void *argument) {
  (void)argument;
  const bool silent = monitor_only;
  rmec_status_t startup;
  do {
    rmec_robot_arm = 0;
    startup = io->can->start(silent);
    /* The bound ports return TIMEOUT only from the H7 HSE wait,
     * before FDCAN configuration. Other errors may leave partial setup. */
    if (startup == RMEC_ERROR_TIMEOUT) {
      rmec_robot_can_status = startup;
      rmec_robot_arm = 0;
      rmec_delay_ms(io->time, 100U);
    }
  } while (startup == RMEC_ERROR_TIMEOUT);
  uint32_t previous = 0;
  if (startup == RMEC_OK) {
    previous = rmec_time_now_ms(io->time);
    if (!rmec_robot_supervision_start(&supervision, robot.config, previous)) {
      startup = RMEC_ERROR_INTERNAL;
    }
  }
  if (startup != RMEC_OK) {
    rmec_robot_can_status = startup;
    for (;;) {
      rmec_robot_arm = 0;
      vTaskDelay(pdMS_TO_TICKS(1000));
    }
  }
  rmec_robot_start_input(&input, io, &rmec_robot_input_stats);
  rmec_robot_arm = 0;
  rmec_robot_can_status = RMEC_OK;
  rmec_robot_tx_t tx = {
      .last_queued = {previous, previous},
      .groups = rmec_dji_group_set_mask(&robot.motors.group_set),
  };
  bool was_armed = false;
  rmec_can_rx_t rx = {0};
  uint32_t gap_report_ms = 0;
  bool gap_reported = false;
  for (;;) {
    const uint32_t now = rmec_time_now_ms(io->time);
    (void)rmec_task_start(&rmec_robot_tasks, 0, now);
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
    const rmec_status_t rx_status =
        rmec_robot_supervision_receive(&supervision, &robot, io->can, &rx, now);
    if (rx_status == RMEC_OK) {
      record_recovery(&rmec_robot_can_rx_fault, now);
    } else if (rx_status != RMEC_ERROR_NOT_INITIALIZED &&
               rmec_fault_report(&rmec_robot_can_rx_fault, 1,
                                 (uint16_t)rx_status, RMEC_DIAG_ERROR, now,
                                 1000)) {
      (void)rmec_fault_write(&rmec_robot_can_rx_fault.record,
                             rmec_robot_record_line, NULL);
    }
    const uint32_t rx_decision_ms = rmec_time_now_ms(io->time);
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
        !silent && rmec_robot_tx_arm_allowed(&tx, rmec_robot_arm), command);
    const uint32_t output_ms = rmec_time_now_ms(io->time);
    const bool output_deadline_missed = output_ms - now > contract.budget_ms;
    if (output_deadline_missed) {
      rx.empty_seen = false;
    }
    const bool feedback_ready = rmec_robot_supervision_check(
        &supervision, &robot, output_ms, !rx.empty_seen);
    const bool tx_expired = !silent && rmec_robot_tx_expired(&tx, output_ms);
    if (tx_expired) {
      rmec_robot_tx_trip(&tx, io->can);
    }
    const bool armed = requested && feedback_ready && !tx.faulted;
    if (requested && !armed) {
      rmec_robot_supervision_stop_output(&robot, command);
    }
    rmec_robot_tx_update_arm(&tx, io->can, &rmec_robot_arm, was_armed, armed);
    was_armed = armed;
    if (!silent) {
      const bool recovering = tx.faulted;
      const rmec_status_t status =
          rmec_robot_tx_send(&tx, io->can, command, robot.safe_motor_frames, output_ms);
      if (tx_expired &&
          rmec_fault_report(&rmec_robot_can_tx_fault, 2, RMEC_ERROR_TIMEOUT,
                            RMEC_DIAG_ERROR, output_ms, 1000)) {
        (void)rmec_fault_write(&rmec_robot_can_tx_fault.record,
                               rmec_robot_record_line, NULL);
      }
      if (status == RMEC_OK && !tx.faulted) {
        if (recovering) {
          rmec_robot_arm = 0;
        }
        record_recovery(&rmec_robot_can_tx_fault, output_ms);
      } else if (status != RMEC_OK && status != RMEC_ERROR_BUSY) {
        if (rmec_fault_report(&rmec_robot_can_tx_fault, 2, (uint16_t)status,
                              RMEC_DIAG_ERROR, output_ms, 1000)) {
          (void)rmec_fault_write(&rmec_robot_can_tx_fault.record,
                                 rmec_robot_record_line, NULL);
        }
        rmec_robot_arm = 0;
        was_armed = false;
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
    const uint32_t finish_ms = rmec_time_now_ms(io->time);
    (void)rmec_task_finish(&rmec_robot_tasks, 0, finish_ms,
                           uxTaskGetStackHighWaterMark(NULL));
    /* Classify the cycle once. Preserve the output timestamp when it was
     * already late. */
    if (output_deadline_missed || finish_ms - now > contract.budget_ms) {
      const uint32_t fault_ms = output_deadline_missed ? output_ms : finish_ms;
      if (rmec_fault_report(&rmec_robot_deadline_fault, 3, RMEC_ERROR_TIMEOUT,
                            RMEC_DIAG_ERROR, fault_ms, 1000)) {
        (void)rmec_diag_event_write(RMEC_EVENT_TIMEOUT, fault_ms,
                                    rmec_robot_deadline_fault.record.count,
                                    rmec_robot_record_line, NULL);
      }
    } else if (!gap) {
      record_recovery(&rmec_robot_deadline_fault, finish_ms);
    }
    rmec_delay_ms(io->time, 2U);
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
