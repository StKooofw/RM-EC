#include "FreeRTOS.h"
#include "rmec_can_backend.h"
#include "rmec_diagnostics.h"
#include "robot_ports.h"
#include "task.h"
#include <float.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      fprintf(stderr, "line %d: %s\n", __LINE__, #condition);                  \
      exit(1);                                                                 \
    }                                                                          \
  } while (0)

enum { CYCLE_COUNT = 20 };
static const uint8_t dbus[18] = {0, 0xa4, 0x34, 0, 1, 0x58};
static const uint32_t cycle_ms[CYCLE_COUNT] = {
    97,  100, 102, 105, 111, 117, 123, 129, 135, 141,
    149, 152, 155, 158, 161, 164, 167, 170, 173, 176,
};
static const uint32_t runtime_ms[CYCLE_COUNT] = {
    0, 3, 6, 9, 12, 15, 18, 21, 68, 117, 118, 121, 217, 218, 221, 224,
    227, 230, 233, 236,
};
static const unsigned int boundary = 10;
static void (*task_entry)(void *);
static jmp_buf finished;
static unsigned int cycle, clock_reads, rx_cursor, sent_count, cancel_count;
static unsigned int can_starts, startup_delays, input_starts;
static uint32_t offset;
static bool silent, expires, hardware_error, pending_nonzero;
static bool kinematics_overflow;
static bool observation_only;
static bool fail_task_create;
static unsigned int task_create_calls;
static bool recover_can_start, recover_can_runtime, fault_during_tx;
static bool unconfirmed_zero, restart_timeout, late_ack;
static bool inject_cancel_overrun, inject_service_overrun, cancel_overrun_seen;
static enum { NO_INPUT_TIMEOUT, REMOTE_TIMEOUT, REFEREE_STATE_TIMEOUT, REFEREE_POWER_TIMEOUT } late_input;
static unsigned int isolation_calls;
static const void *initial_owner;
static rmec_can_hw_tx_t controller_tx;
static rmec_can_claim_t claim;
static rmec_status_t terminal_start;
static bool reject_startup_isolation;
static unsigned int startup_logs;
static const rmec_robot_config_t *config;
static const rmec_robot_control_t *observed_robot;
static rmec_robot_control_t reference;
static rmec_can_frame_t sent[CYCLE_COUNT];
static unsigned int sent_cycles[CYCLE_COUNT], cancel_cycle;
extern volatile uint32_t rmec_robot_arm;
extern volatile rmec_diag_critical_history_t rmec_robot_critical;
extern volatile rmec_status_t rmec_robot_can_status;
extern volatile rmec_can_fault_t rmec_robot_can_last_fault;
extern volatile uint32_t rmec_robot_can_generation;
extern rmec_fault_slot_t rmec_robot_can_rx_fault, rmec_robot_can_tx_fault,
    rmec_robot_deadline_fault;

typedef enum {
  NO_OVERRUN,
  OUTPUT_OVERRUN,
  ACTIVE_OVERRUN,
  EARLY_OVERRUN,
  WRAP_OVERRUN,
  FINISH_OVERRUN
} overrun_case_t;
static overrun_case_t overrun_case;
static bool stack_probe_overrun, stack_probe_finished;
static unsigned int timeout_events, deadline_summaries, deadline_recoveries;

static bool output_overrun(void) {
  return overrun_case != NO_OVERRUN && overrun_case != FINISH_OVERRUN;
}

static bool inhibits_at_boundary(void) {
  return expires || late_input != NO_INPUT_TIMEOUT || hardware_error ||
         output_overrun() || inject_service_overrun || kinematics_overflow;
}

static bool zero_frame(const rmec_can_frame_t *frame) {
  static const uint8_t zero[8] = {0};
  return frame->length == sizeof zero &&
         memcmp(frame->data, zero, sizeof zero) == 0;
}

static rmec_status_t start(void *context, const rmec_can_config_t *profile) {
  CHECK(context == NULL && profile->mode == (silent ? RMEC_CAN_SILENT : RMEC_CAN_ACTIVE));
  CHECK(profile->filter_id == 0x200U && profile->filter_mask == 0x7f0U);
  const void *owner = atomic_load(&claim.owner);
  CHECK(rmec_robot_arm == 0U && owner != NULL);
  if (recover_can_runtime && can_starts != 0U) {
    CHECK(owner == initial_owner && input_starts == 1U && !pending_nonzero);
    if (restart_timeout && can_starts == 1U) {
      CHECK(cycle == 10U && isolation_calls == 2U);
      ++can_starts;
      return RMEC_ERROR_TIMEOUT;
    }
    CHECK(can_starts == (restart_timeout ? 2U : 1U));
    CHECK(cycle == 13U && isolation_calls == 3U);
    controller_tx = RMEC_CAN_HW_PENDING;
    ++can_starts;
    return RMEC_OK;
  }
  CHECK(input_starts == 0U);
  initial_owner = owner;
  ++can_starts;
  if (terminal_start != RMEC_OK) {
    return terminal_start;
  }
  if (recover_can_start && can_starts <= 2U) {
    CHECK(can_starts == startup_delays + 1U);
    rmec_robot_arm = 1U;
    return RMEC_ERROR_TIMEOUT;
  }
  if (recover_can_start) {
    CHECK(can_starts == 3U && startup_delays == 2U);
    rmec_robot_arm = 1U;
  }
  return RMEC_OK;
}

static rmec_can_frame_t feedback(unsigned int wheel, uint8_t speed) {
  return (rmec_can_frame_t){
      .id = (uint16_t)(0x200U + config->wheels[wheel].id),
      .length = 8,
      .data = {0, 0, 0, speed, 0, 0, 42},
  };
}

static rmec_status_t receive(void *context, rmec_can_frame_t *frame) {
  CHECK(context == NULL);
  CHECK(input_starts == 1U && rmec_robot_can_status == RMEC_OK);
  if (recover_can_start && cycle == 0U) {
    CHECK(rmec_robot_arm == 0U);
  }
  if (recover_can_runtime) {
    CHECK(cycle < (fault_during_tx ? 7U : 6U) || cycle >= 14U);
    if ((cycle == 2U || cycle == 14U || cycle == 15U || cycle == 16U) &&
        rx_cursor < 4U) {
      *frame = feedback(rx_cursor++, cycle == 14U ? 127U : 20U);
      return RMEC_OK;
    }
    return RMEC_ERROR_BUSY;
  }
  if (hardware_error && cycle == boundary) {
    if (rx_cursor++ != 0U) {
      return RMEC_ERROR_HARDWARE;
    }
    *frame = feedback(0, 127);
    return RMEC_OK;
  }
  const bool initial_batch = cycle == 2;
  if (!initial_batch && !(late_input != NO_INPUT_TIMEOUT && cycle == boundary - 1U) &&
      cycle != 12 && cycle != 13 && cycle != 14 &&
      cycle != 17) {
    return RMEC_ERROR_BUSY;
  }
  if (initial_batch && rx_cursor == 0) {
    ++rx_cursor;
    *frame = feedback(0, 123);
    return RMEC_OK;
  }
  const unsigned int wheel = rx_cursor++ - (initial_batch ? 1U : 0U);
  if (wheel < 4) {
    *frame = feedback(wheel, (uint8_t)(wheel + 10U));
    return RMEC_OK;
  }
  if (initial_batch && wheel == 4) {
    *frame = feedback(0, 100);
    frame->length = 7;
    return RMEC_OK;
  }
  return RMEC_ERROR_BUSY;
}

static rmec_status_t send(void *context, const rmec_can_frame_t *frame) {
  CHECK(context == NULL);
  CHECK(!silent && sent_count < CYCLE_COUNT);
  if (observation_only && cycle == 3U) {
    CHECK(!zero_frame(frame));
  }
  sent[sent_count] = *frame;
  sent_cycles[sent_count++] = cycle;
  pending_nonzero = !zero_frame(frame);
  const bool pending_at_fault =
      (inhibits_at_boundary() && cycle == boundary - 1U) ||
      (overrun_case == FINISH_OVERRUN && cycle == boundary);
  controller_tx = pending_at_fault ? RMEC_CAN_HW_PENDING : RMEC_CAN_HW_SENT;
  if (recover_can_runtime) {
    CHECK(cycle < 6U || cycle >= 14U);
    if (cycle >= 14U && cycle < 19U) {
      CHECK(zero_frame(frame));
    }
    if (cycle == 5U || cycle == 14U ||
        (cycle == 16U && !unconfirmed_zero)) {
      controller_tx = RMEC_CAN_HW_PENDING;
    }
  }
  return RMEC_OK;
}

static void cancel(void *context) {
  CHECK(context == NULL);
  CHECK(!silent && pending_nonzero);
  pending_nonzero = false;
  controller_tx = RMEC_CAN_HW_CANCELLED;
  cancel_cycle = cycle;
  ++cancel_count;
}

static bool quiesce(void *context) {
  CHECK(context == NULL && atomic_load(&claim.owner) != NULL);
  if (reject_startup_isolation) {
    ++isolation_calls;
    return false;
  }
  if (recover_can_runtime) {
    CHECK(atomic_load(&claim.owner) == initial_owner);
    ++isolation_calls;
    if (restart_timeout && isolation_calls == 3U) {
      /* The failed start is quiesced in the same retry, with no TX pending. */
      CHECK(cycle == 10U && can_starts == 2U && !pending_nonzero);
      return true;
    }
    CHECK((isolation_calls == 1U && cycle == 6U) ||
          (isolation_calls == 2U && cycle == 10U) ||
          (isolation_calls == 3U && cycle == 13U));
    CHECK(pending_nonzero == !silent);
    if (isolation_calls < (restart_timeout ? 2U : 3U)) {
      return false;
    }
    pending_nonzero = false;
    controller_tx = RMEC_CAN_HW_CANCELLED;
  }
  return true;
}

static unsigned int events(void *context) {
  CHECK(context == NULL);
  if ((inject_cancel_overrun || inject_service_overrun) && !cancel_overrun_seen &&
      cycle == boundary && clock_reads == 4U) {
    CHECK(pending_nonzero && rmec_robot_arm == (inject_service_overrun ? 1U : 0U));
    cancel_overrun_seen = true;
    return RMEC_CAN_HW_RX_OVERRUN;
  }
  if (recover_can_runtime && cycle == 6U &&
      (!fault_during_tx || clock_reads >= 4U)) {
    return RMEC_CAN_HW_BUS_OFF;
  }
  return 0U;
}

static rmec_can_hw_tx_t tx_state(void *context) {
  CHECK(context == NULL);
  if (recover_can_runtime && sent_count != 0U &&
      cycle == 16U && sent_cycles[sent_count - 1U] == 14U) {
    controller_tx = unconfirmed_zero ? RMEC_CAN_HW_UNCONFIRMED : RMEC_CAN_HW_SENT;
  }
  if (recover_can_runtime && sent_count != 0U &&
      cycle == 18U && sent_cycles[sent_count - 1U] == 16U) {
    controller_tx = RMEC_CAN_HW_SENT;
  }
  return controller_tx;
}

static uint32_t now(void) {
  /* Start reads the clock once. Each cycle then reads start, RX decision,
   * input commit, final output decision and finish in that order. */
  if (input_starts == 0U && (terminal_start != RMEC_OK ||
                            (recover_can_start && can_starts <= 2U))) {
    return offset + cycle_ms[0];
  }
  ++clock_reads;
  uint32_t stamp = offset + (recover_can_runtime ? runtime_ms[cycle] : cycle_ms[cycle]);
  if (late_ack && cycle >= 4U) {
    /* Last group confirmation was at 105. RX processing crosses the deadline. */
    return offset + (cycle == 4U ? (clock_reads == 1U ? 124U : 125U) : 127U);
  }
  if (fault_during_tx && ((cycle == 6U && clock_reads >= 4U) ||
                          cycle == 10U || cycle == 13U)) {
    ++stamp;
  }
  if (cycle == boundary) {
    if ((output_overrun() && clock_reads >= 4U) ||
        (overrun_case == EARLY_OVERRUN && clock_reads >= 2U) ||
        (overrun_case == FINISH_OVERRUN && clock_reads == 5U &&
         (!stack_probe_overrun || stack_probe_finished))) {
      stamp += clock_reads == 5U ? 4U : 3U;
    } else if ((expires || late_input != NO_INPUT_TIMEOUT) && clock_reads == 4U) {
      stamp += 1U;
    }
  } else if (overrun_case != NO_OVERRUN && cycle == boundary + 1U &&
             clock_reads >= 4U) {
    stamp += 2U;
  }
  return stamp;
}

static void check_deadline(void) {
  const rmec_fault_slot_t *fault = &rmec_robot_deadline_fault;
  const bool seeded = overrun_case == ACTIVE_OVERRUN;
  if (overrun_case == NO_OVERRUN) {
    CHECK(!fault->active && fault->record.count == 0);
    return;
  }
  if (cycle == boundary) {
    const uint32_t stamp = offset + cycle_ms[boundary] +
                           (overrun_case == FINISH_OVERRUN ? 4U : 3U);
    CHECK(fault->active && fault->record.count == (seeded ? 2U : 1U));
    CHECK(fault->record.source == 3 &&
          fault->record.code == RMEC_ERROR_TIMEOUT);
    CHECK(fault->record.first_ms ==
          (seeded ? offset + cycle_ms[boundary - 1U] : stamp));
    CHECK(fault->record.last_ms == stamp);
    CHECK(fault->recovered_ms == (seeded ? offset + 135U : 0U));
    CHECK(timeout_events == (seeded ? 0U : 1U));
    CHECK(deadline_summaries == 0U && deadline_recoveries == 0U);
    CHECK(!rmec_robot_can_rx_fault.active && !rmec_robot_can_tx_fault.active);
  }
  if (cycle > boundary) {
    CHECK(!fault->active && fault->record.count == (seeded ? 2U : 1U));
    CHECK(fault->recovered_ms == offset + cycle_ms[boundary + 1U] + 2U);
    CHECK(deadline_summaries == (seeded ? 1U : 0U) && deadline_recoveries == 1U);
  }
}

static void delay(uint32_t ms) {
  CHECK(recover_can_start && input_starts == 0U);
  CHECK(ms == 100U && rmec_robot_can_status == RMEC_ERROR_TIMEOUT);
  CHECK(rmec_robot_arm == 0U);
  CHECK(can_starts == startup_delays + 1U && can_starts <= 2U);
  CHECK(cycle == 0U && rx_cursor == 0U && sent_count == 0U && cancel_count == 0U);
  offset += ms;
  ++startup_delays;
  rmec_robot_arm = 1U;
}

static TickType_t next_release;
static bool schedule_started;

TickType_t xTaskGetTickCount(void) {
  CHECK(!schedule_started && input_starts == 1U && cycle == 0U);
  schedule_started = true;
  next_release = UINT32_MAX - 5U;
  return next_release;
}

TickType_t xTaskPeriodicDelay(TickType_t *release, TickType_t period) {
  CHECK(schedule_started && release && *release == next_release);
  CHECK(period == pdMS_TO_TICKS(3U));
  CHECK(clock_reads == (cycle == 0U ? 6U : 5U));
  /* Force a missed release and wrap the RTOS tick independently of board time. */
  const TickType_t elapsed_periods = cycle == 0U ? 0U : (cycle == 2U ? 2U : 1U);
  next_release += elapsed_periods * period;
  *release = next_release;
  if (recover_can_runtime) {
    CHECK(input_starts == 1U);
    if (cycle >= 6U && cycle <= 18U) {
      CHECK(rmec_robot_arm == 0U);
      for (unsigned int wheel = 0; wheel < 4U; ++wheel) {
        CHECK(!observed_robot->wheel_motor[wheel].enabled);
        CHECK(observed_robot->motors.requests[wheel] == 0);
        if (cycle <= 15U) {
          CHECK(!observed_robot->wheel_motor[wheel].online);
        } else {
          CHECK(observed_robot->wheel_motor[wheel].online);
          CHECK(observed_robot->wheel_motor[wheel].speed_rpm == 20);
        }
      }
      CHECK(rmec_robot_can_generation == (cycle < 13U ? 1U : 2U));
      const bool start_failed = restart_timeout && cycle >= 10U;
      const rmec_status_t status = start_failed ? RMEC_ERROR_TIMEOUT : RMEC_ERROR_HARDWARE;
      CHECK(rmec_robot_can_status == (cycle < 13U ? status : RMEC_OK));
      CHECK(rmec_robot_can_last_fault == (start_failed ? RMEC_CAN_START_FAILED : RMEC_CAN_BUS_OFF));
      if (restart_timeout && cycle >= 10U && cycle < 13U) {
        CHECK(can_starts == 2U && sent_count == 6U);
        CHECK(atomic_load(&claim.owner) == initial_owner);
      }
    }
    if (++cycle == CYCLE_COUNT) {
      longjmp(finished, 1);
    }
    if (cycle == 3U || cycle == 7U || cycle == 15U || cycle == 18U ||
        cycle == 19U || (unconfirmed_zero && cycle == 17U)) {
      rmec_robot_arm = 1U;
    }
    clock_reads = 0;
    rx_cursor = 0;
    return elapsed_periods;
  }
  if (late_ack && cycle >= 4U) {
    CHECK(rmec_robot_arm == 0U && !zero_frame(&sent[3]));
    CHECK(sent_count == cycle + 1U && zero_frame(&sent[cycle]));
    CHECK(rmec_robot_can_tx_fault.record.code == RMEC_ERROR_TIMEOUT);
    CHECK(rmec_robot_can_tx_fault.active == (cycle == 4U));
    if (cycle == 5U) { longjmp(finished, 1); }
    rmec_robot_arm = 1U; /* A request before safe-frame confirmation must be cleared. */
  }
  check_deadline();
  if (overrun_case == FINISH_OVERRUN && cycle == boundary) {
    CHECK(rmec_robot_arm == 0U && cancel_count == 1U &&
          cancel_cycle == boundary && !pending_nonzero);
    CHECK(observed_robot->inhibit);
    for (unsigned int wheel = 0; wheel < 4U; ++wheel) {
      CHECK(!observed_robot->wheel_motor[wheel].enabled);
      CHECK(observed_robot->motors.requests[wheel] == 0);
    }
  }
  if (overrun_case != NO_OVERRUN &&
      (cycle == boundary || cycle == boundary + 1U)) {
    CHECK(rmec_robot_arm == 0U && observed_robot->inhibit);
    CHECK(observed_robot->remote.state == RMEC_LINK_OFFLINE &&
          observed_robot->referee_status.state == RMEC_LINK_OFFLINE &&
          observed_robot->referee_power.state == RMEC_LINK_OFFLINE);
  }
  if (cycle == 2U) {
    for (unsigned int wheel = 0; wheel < 4; ++wheel) {
      CHECK(observed_robot->wheel_motor[wheel].online);
      CHECK(observed_robot->wheel_motor[wheel].feedback_ms == offset + 100U);
      CHECK(observed_robot->wheel_motor[wheel].speed_rpm == (int)(wheel + 10U));
    }
  }
  if (inhibits_at_boundary() && cycle == boundary) {
    CHECK(rmec_robot_arm == 0);
    if (inject_cancel_overrun || inject_service_overrun) {
      CHECK(cancel_overrun_seen && cancel_count == 1U && cancel_cycle == boundary);
      CHECK(!pending_nonzero);
    }
    if (inject_service_overrun) {
      CHECK(rmec_robot_can_tx_fault.active && rmec_robot_can_tx_fault.record.count == 1U);
      CHECK(rmec_robot_can_last_fault == RMEC_CAN_RX_OVERRUN);
    }
    for (unsigned int wheel = 0; wheel < 4; ++wheel) {
      CHECK(observed_robot->wheel_motor[wheel].online == (late_input != NO_INPUT_TIMEOUT || kinematics_overflow));
      CHECK(!observed_robot->wheel_motor[wheel].enabled);
      CHECK(observed_robot->motors.requests[wheel] == 0);
      if (kinematics_overflow) {
        CHECK(observed_robot->target_rpm[wheel] == 0);
      }
    }
  }
  if (hardware_error && (cycle == 11U || cycle == 12U)) {
    CHECK(!observed_robot->wheel_motor[0].online);
  }
  if (kinematics_overflow && cycle == boundary + 1U) {
    CHECK(rmec_robot_arm == 0U);
  }
  CHECK(inhibits_at_boundary() || overrun_case == FINISH_OVERRUN ||
        cycle != boundary || silent || rmec_robot_arm == 1U);
  if (++cycle == CYCLE_COUNT) {
    longjmp(finished, 1);
  }
  if (cycle == 3 || cycle == 11 || cycle == 17) {
    rmec_robot_arm = 1;
  }
  if (overrun_case == ACTIVE_OVERRUN && cycle == boundary) {
    CHECK(rmec_fault_report(&rmec_robot_deadline_fault, 3, RMEC_ERROR_TIMEOUT,
                            RMEC_DIAG_ERROR, offset + cycle_ms[boundary - 1U],
                            1000));
    rmec_robot_deadline_fault.recovered_ms = offset + 135U;
  }
  clock_reads = 0;
  rx_cursor = 0;
  return elapsed_periods;
}

TaskHandle_t xTaskCreateStatic(void (*entry)(void *), const char *name,
                               configSTACK_DEPTH_TYPE words, void *arg,
                               UBaseType_t priority, StackType_t *stack,
                               StaticTask_t *storage) {
  CHECK(strcmp(name, "Robot control") == 0 && words == 512 && priority == 1 &&
        !arg && stack && storage);
  ++task_create_calls;
  if (fail_task_create) {
    return NULL;
  }
  task_entry = entry;
  return storage;
}

void vTaskDelay(TickType_t ticks) {
  CHECK(terminal_start != RMEC_OK && ticks == pdMS_TO_TICKS(1000));
  CHECK(rmec_robot_can_status == terminal_start && rmec_robot_arm == 0U);
  CHECK(can_starts == 1U && input_starts == 0U && startup_delays == 0U);
  CHECK(cycle == 0U && sent_count == 0U && cancel_count == 0U);
  CHECK(startup_logs == (reject_startup_isolation ? 2U : 1U));
  CHECK((atomic_load(&claim.owner) != NULL) == reject_startup_isolation);
  CHECK(!rmec_robot_critical.writing);
  CHECK(rmec_robot_critical.first_fatal.source == 4U);
  CHECK(rmec_robot_critical.first_fatal.code == terminal_start);
  CHECK(rmec_robot_critical.first_fatal.count == 1U);
  CHECK(rmec_robot_critical.latest_fatal.source == (reject_startup_isolation ? 6U : 4U));
  CHECK(rmec_robot_critical.latest_fatal.code ==
        (reject_startup_isolation ? RMEC_ERROR_HARDWARE : terminal_start));
  if (reject_startup_isolation) { CHECK(isolation_calls == 2U); }
  longjmp(finished, 1);
}

UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t task) {
  CHECK(!task);
  if (stack_probe_overrun && cycle == boundary) {
    stack_probe_finished = true;
  }
  return 512;
}

bool rmec_robot_record_line(void *context, const char *data, uint32_t length) {
  (void)context;
  if (input_starts == 0U) {
    char expected[56];
    int size;
    if (terminal_start != RMEC_OK) {
      CHECK(startup_logs < (reject_startup_isolation ? 2U : 1U));
      const unsigned int source = startup_logs == 0U ? 4U : 6U;
      const rmec_status_t code = startup_logs == 0U ? terminal_start : RMEC_ERROR_HARDWARE;
      size = snprintf(expected, sizeof expected, "%08x %08x %08x 00000061 00000061 00000001\r\n",
                      (unsigned int)RMEC_DIAG_FATAL, source, (unsigned int)code);
    } else {
      CHECK(recover_can_start && startup_logs < 3U);
      const uint32_t first = offset + cycle_ms[0] - startup_delays * 100U;
      if (startup_logs < 2U) {
        size = snprintf(expected, sizeof expected,
                        "%08x 00000004 %08x %08x %08x %08x\r\n",
                        (unsigned int)RMEC_DIAG_ERROR, (unsigned int)RMEC_ERROR_TIMEOUT,
                        (unsigned int)first, (unsigned int)(first + startup_logs * 100U),
                        startup_logs + 1U);
      } else {
        size = snprintf(expected, sizeof expected, "recover %u 4\r\n",
                        (unsigned int)(first + 200U));
      }
    }
    if (size <= 0 || (uint32_t)size != length || memcmp(data, expected, length) != 0) {
      fprintf(stderr, "Startup log %u expected %s, got %.*s\n",
              startup_logs, expected, (int)length, data);
      CHECK(false);
    }
    ++startup_logs;
  }
  if (length >= 8U && memcmp(data, "timeout ", 8U) == 0) {
    ++timeout_events;
  }
  if (length == 55U && memcmp(data + 9U, "00000003 ", 9U) == 0) {
    CHECK(overrun_case == ACTIVE_OVERRUN && cycle == boundary + 1U);
    CHECK(deadline_recoveries == 0U);
    char expected[56];
    CHECK(snprintf(expected, sizeof expected,
                   "%08x 00000003 %08x %08x %08x 00000002\r\n",
                   (unsigned int)RMEC_DIAG_ERROR, (unsigned int)RMEC_ERROR_TIMEOUT,
                   (unsigned int)(offset + cycle_ms[boundary - 1U]),
                   (unsigned int)(offset + cycle_ms[boundary] + 3U)) == 55);
    CHECK(memcmp(data, expected, length) == 0);
    ++deadline_summaries;
  }
  if (length >= 11U && memcmp(data, "recover ", 8U) == 0 &&
      memcmp(data + length - 4U, " 3\r\n", 4U) == 0) {
    ++deadline_recoveries;
  }
  return true;
}

void rmec_robot_start_input(rmec_robot_input_t *input,
                            const rmec_robot_ports_t *ports,
                            rmec_robot_input_stats_t *stats) {
  (void)input;
  (void)ports;
  (void)stats;
  CHECK(can_starts == (recover_can_start ? 3U : 1U) && input_starts == 0U);
  CHECK(rmec_robot_can_status != RMEC_OK);
  CHECK(startup_logs == (recover_can_start ? 3U : 0U));
  ++input_starts;
}

void rmec_robot_stop_input(rmec_robot_input_t *input, const rmec_robot_ports_t *ports) {
  (void)input;
  (void)ports;
  CHECK(false);
}

void rmec_robot_read_input(rmec_robot_input_t *input,
                           const rmec_robot_ports_t *ports, uint32_t stamp,
                           bool gap, rmec_robot_input_stats_t *stats) {
  (void)ports;
  (void)stamp;
  (void)stats;
  if (overrun_case != NO_OVERRUN) {
    CHECK(input->require_fresh_pair == (cycle == boundary + 1U));
    input->require_fresh_pair = false;
  }
  if (!recover_can_runtime) {
    CHECK(!gap);
  }
}

static void publish_input(rmec_robot_control_t *robot, uint32_t stamp) {
  const uint32_t output_boundary = offset + cycle_ms[boundary] + 1U;
  const uint32_t remote_stamp = cycle == 0U && late_input == REMOTE_TIMEOUT
                                    ? output_boundary - RMEC_REMOTE_TIMEOUT_MS : stamp;
  const rmec_referee_t referee = {
      .enabled = true,
      .limit_w = 80,
      .power_w = 50,
      .buffer_j = 25,
      .state_ms = cycle == 0U && late_input == REFEREE_STATE_TIMEOUT
                      ? output_boundary - RMEC_ROBOT_REFEREE_TIMEOUT_MS : stamp,
      .power_ms = cycle == 0U && late_input == REFEREE_POWER_TIMEOUT
                      ? output_boundary - RMEC_ROBOT_REFEREE_TIMEOUT_MS : stamp,
  };
  CHECK(rmec_robot_remote(robot, dbus, remote_stamp));
  rmec_robot_publish_referee(robot, &referee,
                             RMEC_REFEREE_STATE | RMEC_REFEREE_POWER, stamp);
}

void rmec_robot_commit_input(rmec_robot_control_t *robot,
                             rmec_robot_input_t *input,
                             const rmec_robot_ports_t *ports, uint32_t stamp,
                             bool deadline, rmec_robot_input_stats_t *stats) {
  (void)input;
  (void)ports;
  (void)stats;
  CHECK(deadline == (overrun_case == EARLY_OVERRUN && cycle == boundary));
  if (overrun_case == ACTIVE_OVERRUN && cycle == boundary) {
    CHECK(rmec_robot_deadline_fault.active);
    CHECK(rmec_robot_deadline_fault.recovered_ms == offset + 135U);
  }
  observed_robot = robot;
  if (observation_only && cycle == 3U) {
    /* The legacy debugger view must never determine control permission. */
    for (unsigned int wheel = 0; wheel < 4U; ++wheel) {
        robot->motors.watchdogs[wheel].state = RMEC_LINK_OFFLINE;
    }
  }
  if (kinematics_overflow && cycle == boundary) {
    CHECK(rmec_robot_arm == 1U && pending_nonzero);
    rmec_robot_command_t command = robot->storage;
    command.forward_m_s = FLT_MAX;
    command.received_ms = stamp;
    rmec_topic_publish(&robot->topic, &command, stamp);
  }
  if (cycle == 0U || ((hardware_error || kinematics_overflow || late_input != NO_INPUT_TIMEOUT) &&
                      cycle == boundary + 1U) ||
      (overrun_case != NO_OVERRUN && cycle == boundary + 2U) ||
      (inject_service_overrun && cycle == boundary + 2U) ||
      (recover_can_runtime && cycle == 15U)) {
    publish_input(robot, stamp);
  }
}

void rmec_robot_recover_input(rmec_robot_input_t *input,
                              const rmec_robot_ports_t *ports,
                              rmec_robot_input_stats_t *stats) {
  (void)input;
  (void)ports;
  (void)stats;
}

static void compare_healthy_frames(void) {
  CHECK(rmec_robot_init(&reference, config));
  publish_input(&reference, offset + cycle_ms[0]);
  for (unsigned int wheel = 0; wheel < 4; ++wheel) {
    const rmec_can_frame_t frame = feedback(wheel, (uint8_t)(wheel + 10U));
    CHECK(rmec_robot_motor_receive(&reference, &frame, offset + 100U));
  }
  for (unsigned int i = 3; i < boundary + (unsigned int)!inhibits_at_boundary();
       ++i) {
    const uint32_t stamp = offset + cycle_ms[i];
    rmec_can_frame_t legacy[2];
    rmec_robot_poll(&reference, stamp, false);
    CHECK(rmec_robot_step(&reference, stamp, cycle_ms[i] - cycle_ms[i - 1U],
                          true, legacy));
    CHECK(sent_cycles[i] == i && sent[i].length == 8U);
    const unsigned int group = sent[i].id == 0x200U ? 0U : 1U;
    CHECK(sent[i].id == legacy[group].id);
    CHECK(memcmp(sent[i].data, legacy[group].data, 8U) == 0);
  }
}

int main(int argc, char **argv) {
  CHECK(argc == 2);
  silent = strcmp(argv[1], "silent") == 0;
  expires = strcmp(argv[1], "deadline") == 0 || strcmp(argv[1], "wrap") == 0;
  hardware_error = strcmp(argv[1], "rx-fault") == 0;
  kinematics_overflow = strcmp(argv[1], "kinematics-overflow") == 0;
  observation_only = strcmp(argv[1], "observation-only") == 0;
  recover_can_start = strcmp(argv[1], "start-retry") == 0;
  fault_during_tx = strcmp(argv[1], "runtime-tx-fault") == 0;
  unconfirmed_zero = strcmp(argv[1], "runtime-unconfirmed-zero") == 0;
  restart_timeout = strcmp(argv[1], "runtime-restart-timeout") == 0;
  recover_can_runtime = fault_during_tx || unconfirmed_zero || restart_timeout ||
                        strcmp(argv[1], "runtime-recovery") == 0 ||
                        strcmp(argv[1], "runtime-silent") == 0;
  if (recover_can_runtime) {
    silent = strcmp(argv[1], "runtime-silent") == 0;
    offset = UINT32_MAX - 110U;
  }
  reject_startup_isolation = strcmp(argv[1], "start-isolation-failure") == 0;
  if (strcmp(argv[1], "start-fatal") == 0 || reject_startup_isolation) {
    terminal_start = RMEC_ERROR_HARDWARE;
  } else if (strcmp(argv[1], "start-busy") == 0) {
    terminal_start = RMEC_ERROR_BUSY;
  }
  if (strcmp(argv[1], "output-overrun") == 0) {
    overrun_case = OUTPUT_OVERRUN;
  } else if (strcmp(argv[1], "active-overrun") == 0) {
    overrun_case = ACTIVE_OVERRUN;
  } else if (strcmp(argv[1], "early-overrun") == 0) {
    overrun_case = EARLY_OVERRUN;
  } else if (strcmp(argv[1], "wrap-overrun") == 0) {
    overrun_case = WRAP_OVERRUN;
    offset = UINT32_MAX - 150U;
  } else if (strcmp(argv[1], "finish-overrun") == 0 ||
             strcmp(argv[1], "stack-probe-overrun") == 0) {
    overrun_case = FINISH_OVERRUN;
    stack_probe_overrun = strcmp(argv[1], "stack-probe-overrun") == 0;
  }
  if (strcmp(argv[1], "wrap") == 0 || strcmp(argv[1], "wrap-fresh") == 0) {
    offset = UINT32_MAX - 120U;
  }
  inject_cancel_overrun = strcmp(argv[1], "late-remote-timeout-rx-overrun") == 0;
  inject_service_overrun = strcmp(argv[1], "can-service-rx-overrun") == 0;
  if (inject_cancel_overrun || strcmp(argv[1], "late-remote-timeout") == 0) {
    late_input = REMOTE_TIMEOUT;
  } else if (strcmp(argv[1], "late-referee-state-timeout") == 0) {
    late_input = REFEREE_STATE_TIMEOUT;
  } else if (strcmp(argv[1], "late-referee-power-timeout") == 0) {
    late_input = REFEREE_POWER_TIMEOUT;
    offset = UINT32_MAX - cycle_ms[boundary];
  }
  if (recover_can_start) {
    offset = UINT32_MAX - 150U;
  }
  late_ack = strcmp(argv[1], "late-ack") == 0;
  if (late_ack) { offset = UINT32_MAX - 115U; }
  config = silent || late_ack || strcmp(argv[1], "standard") == 0
               ? &rmec_robot_bench_config
               : &rmec_robot_fixture_config;
  const rmec_can_backend_t backend = {
      .start = start, .quiesce = quiesce, .events = events, .receive = receive,
      .enqueue = send, .tx_state = tx_state, .abort = cancel};
  const rmec_can_binding_t can = {.claim = &claim, .backend = &backend};
  const rmec_time_source_t time = {.now_ms = now, .delay_ms = delay};
  const rmec_robot_ports_t ports = {.time = &time, .can = &can};
  const bool recover_create = strcmp(argv[1], "create-retry") == 0;
  if (recover_create) {
    rmec_robot_config_t invalid = *config;
    invalid.radius = 0.0f;
    CHECK(!rmec_robot_create_task(&ports, &invalid, silent));
    CHECK(task_create_calls == 0U);
    fail_task_create = true;
    CHECK(!rmec_robot_create_task(&ports, config, silent));
    CHECK(task_create_calls == 1U && task_entry == NULL);
    fail_task_create = false;
  }
  CHECK(rmec_robot_create_task(&ports, config, silent));
  if (recover_create) {
    CHECK(!rmec_robot_create_task(&ports, &rmec_robot_bench_config, true));
    CHECK(task_create_calls == 2U);
  }
  CHECK(rmec_robot_can_status == RMEC_ERROR_NOT_INITIALIZED);
  rmec_robot_arm = 1U;
  if (setjmp(finished) == 0) {
    task_entry(NULL);
  }
  if (terminal_start != RMEC_OK) {
    return 0;
  }
  if (late_ack) { CHECK(cycle == 5U); return 0; }
  CHECK(cycle == CYCLE_COUNT);
  CHECK(input_starts == 1U);
  if (recover_can_runtime) {
    CHECK(can_starts == (restart_timeout ? 3U : 2U));
    CHECK(isolation_calls == 3U && cancel_count == 0U);
    if (silent) {
      CHECK(sent_count == 0U && rmec_robot_arm == 0U);
    } else {
      const unsigned int final_zero = unconfirmed_zero ? 9U : 8U;
      CHECK(sent_count == final_zero + 2U);
      CHECK(sent_cycles[5] == 5U);
      CHECK(!zero_frame(&sent[5]));
      CHECK(sent_cycles[6] == 14U && sent_cycles[7] == 16U);
      CHECK(sent[6].id != sent[7].id);
      if (unconfirmed_zero) {
        CHECK(sent_cycles[8] == 17U && zero_frame(&sent[8]));
        CHECK(sent[8].id == sent[6].id);
        CHECK(!rmec_robot_can_tx_fault.active);
        CHECK(rmec_robot_can_tx_fault.record.count == 1U);
        CHECK(rmec_robot_can_tx_fault.record.code == RMEC_ERROR_HARDWARE);
        CHECK(rmec_robot_can_tx_fault.recovered_ms == offset + runtime_ms[18]);
      }
      CHECK(sent_cycles[final_zero] == 18U && zero_frame(&sent[final_zero]));
      CHECK(sent_cycles[final_zero + 1U] == 19U && !zero_frame(&sent[final_zero + 1U]));
      CHECK(rmec_robot_arm == 1U);
    }
    return 0;
  }
  if (recover_can_start) {
    CHECK(can_starts == 3U && startup_delays == 2U);
    CHECK(rmec_robot_critical.latest_error.source == 4U);
    CHECK(rmec_robot_critical.latest_error.code == RMEC_ERROR_TIMEOUT);
    CHECK(rmec_robot_critical.latest_error.count == 2U);
    CHECK(rmec_robot_critical.first_fatal.count == 0U);
    CHECK(zero_frame(&sent[0]) && zero_frame(&sent[1]) && zero_frame(&sent[2]));
    CHECK(!zero_frame(&sent[3]));
  }
  if (silent) {
    CHECK(sent_count == 0 && cancel_count == 0 && rmec_robot_arm == 0);
    return 0;
  }
  if (inject_cancel_overrun) {
    CHECK(cancel_overrun_seen && rmec_robot_can_status == RMEC_OK);
    CHECK(!rmec_robot_can_tx_fault.active && rmec_robot_can_tx_fault.record.count == 0U);
  }
  CHECK(sent_count == CYCLE_COUNT - (unsigned int)inhibits_at_boundary());
  compare_healthy_frames();
  if (inhibits_at_boundary()) {
    CHECK(cancel_count == 1 && cancel_cycle == boundary);
    CHECK(sent_cycles[boundary] == boundary + 1U);
    CHECK(sent[boundary].id != sent[boundary + 1U].id);
    for (unsigned int i = boundary; i < sent_count; ++i) {
      if (sent_cycles[i] < 17U) {
        CHECK(zero_frame(&sent[i]));
      } else if (sent_cycles[i] == 17U) {
        CHECK(!zero_frame(&sent[i]));
      }
    }
    CHECK(rmec_robot_arm == 1U);
  } else if (overrun_case == FINISH_OVERRUN) {
    CHECK(!zero_frame(&sent[boundary]) && sent_cycles[boundary] == boundary);
    CHECK(zero_frame(&sent[boundary + 1U]) && zero_frame(&sent[boundary + 2U]));
    CHECK(sent[boundary + 1U].id != sent[boundary + 2U].id);
    for (unsigned int i = boundary + 1U; i < 17U; ++i) {
      CHECK(sent_cycles[i] == i && zero_frame(&sent[i]));
    }
    CHECK(sent_cycles[17] == 17U && !zero_frame(&sent[17]));
  } else {
    CHECK(!zero_frame(&sent[boundary]));
  }
  return 0;
}
