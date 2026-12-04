#include "FreeRTOS.h"
#include "rmec_diagnostics.h"
#include "robot_ports.h"
#include "task.h"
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
static const unsigned int boundary = 10;
static void (*task_entry)(void *);
static jmp_buf finished;
static unsigned int cycle, clock_reads, rx_cursor, sent_count, cancel_count;
static unsigned int can_starts, startup_delays, input_starts;
static uint32_t offset;
static bool silent, expires, hardware_error, pending_nonzero;
static bool observation_only;
static bool fail_task_create;
static unsigned int task_create_calls;
static bool recover_can_start;
static rmec_status_t terminal_start;
static const rmec_robot_config_t *config;
static const rmec_robot_control_t *observed_robot;
static rmec_robot_control_t reference;
static rmec_can_frame_t sent[CYCLE_COUNT];
static unsigned int sent_cycles[CYCLE_COUNT], cancel_cycle;
extern volatile uint32_t rmec_robot_arm;
extern volatile rmec_status_t rmec_robot_can_status;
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
static unsigned int timeout_events, deadline_recoveries;

static bool output_overrun(void) {
  return overrun_case != NO_OVERRUN && overrun_case != FINISH_OVERRUN;
}

static bool inhibits_at_boundary(void) {
  return expires || hardware_error || output_overrun();
}

static bool zero_frame(const rmec_can_frame_t *frame) {
  static const uint8_t zero[8] = {0};
  return frame->length == sizeof zero &&
         memcmp(frame->data, zero, sizeof zero) == 0;
}

static rmec_status_t start(bool monitor_only) {
  CHECK(monitor_only == silent);
  CHECK(rmec_robot_arm == 0U && input_starts == 0U);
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

static rmec_status_t receive(rmec_can_frame_t *frame) {
  CHECK(input_starts == 1U && rmec_robot_can_status == RMEC_OK);
  if (recover_can_start && cycle == 0U) {
    CHECK(rmec_robot_arm == 0U);
  }
  if (hardware_error && cycle == boundary) {
    if (rx_cursor++ != 0U) {
      return RMEC_ERROR_HARDWARE;
    }
    *frame = feedback(0, 127);
    return RMEC_OK;
  }
  const bool initial_batch = cycle == 2;
  if (!initial_batch && cycle != 12 && cycle != 13 && cycle != 14 &&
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

static rmec_status_t send(const rmec_can_frame_t *frame) {
  CHECK(!silent && sent_count < CYCLE_COUNT);
  if (observation_only && cycle == 3U) {
    CHECK(!zero_frame(frame));
  }
  sent[sent_count] = *frame;
  sent_cycles[sent_count++] = cycle;
  if (inhibits_at_boundary() && cycle == boundary) {
    CHECK(cancel_count == 1 && !pending_nonzero && zero_frame(frame));
    return RMEC_ERROR_BUSY;
  }
  pending_nonzero |= !zero_frame(frame);
  return RMEC_OK;
}

static void cancel(void) {
  CHECK(!silent && pending_nonzero);
  pending_nonzero = false;
  cancel_cycle = cycle;
  ++cancel_count;
}

static uint32_t now(void) {
  /* Start reads the clock once. Each cycle then reads start, RX decision,
   * input commit, final output decision and finish in that order. */
  ++clock_reads;
  uint32_t stamp = offset + cycle_ms[cycle];
  if (cycle == boundary) {
    if ((output_overrun() && clock_reads >= 4U) ||
        (overrun_case == EARLY_OVERRUN && clock_reads >= 2U) ||
        (overrun_case == FINISH_OVERRUN && clock_reads == 5U)) {
      stamp += clock_reads == 5U ? 4U : 3U;
    } else if (expires && clock_reads == 4U) {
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
    CHECK(timeout_events == (seeded ? 0U : 1U) && deadline_recoveries == 0);
    CHECK(!rmec_robot_can_rx_fault.active && !rmec_robot_can_tx_fault.active);
  }
  if (cycle > boundary) {
    CHECK(!fault->active && fault->record.count == (seeded ? 2U : 1U));
    CHECK(fault->recovered_ms == offset + cycle_ms[boundary + 1U] + 2U);
    CHECK(deadline_recoveries == 1);
  }
}

static void delay(uint32_t ms) {
  if (recover_can_start && input_starts == 0U) {
    CHECK(ms == 100U && rmec_robot_can_status == RMEC_ERROR_TIMEOUT);
    CHECK(rmec_robot_arm == 0U);
    CHECK(can_starts == startup_delays + 1U && can_starts <= 2U);
    CHECK(cycle == 0U && rx_cursor == 0U && sent_count == 0U && cancel_count == 0U);
    offset += ms;
    ++startup_delays;
    rmec_robot_arm = 1U;
    return;
  }
  CHECK(ms == 2U && clock_reads == (cycle == 0U ? 6U : 5U));
  check_deadline();
  if (cycle == 2U) {
    for (unsigned int wheel = 0; wheel < 4; ++wheel) {
      CHECK(observed_robot->wheel_motor[wheel].online);
      CHECK(observed_robot->wheel_motor[wheel].feedback_ms == offset + 100U);
      CHECK(observed_robot->wheel_motor[wheel].speed_rpm == (int)(wheel + 10U));
    }
  }
  if (inhibits_at_boundary() && cycle == boundary) {
    CHECK(rmec_robot_arm == 0);
    for (unsigned int wheel = 0; wheel < 4; ++wheel) {
      CHECK(!observed_robot->wheel_motor[wheel].online);
      CHECK(!observed_robot->wheel_motor[wheel].enabled);
      CHECK(observed_robot->motors.requests[wheel] == 0);
    }
  }
  if (hardware_error && (cycle == 11U || cycle == 12U)) {
    CHECK(!observed_robot->wheel_motor[0].online);
  }
  CHECK(inhibits_at_boundary() || cycle != boundary || silent ||
        rmec_robot_arm == 1U);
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
  longjmp(finished, 1);
}

UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t task) {
  CHECK(!task);
  return 512;
}

bool rmec_robot_record_line(void *context, const char *data, uint32_t length) {
  (void)context;
  if (length >= 8U && memcmp(data, "timeout ", 8U) == 0) {
    ++timeout_events;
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
  ++input_starts;
}

void rmec_robot_stop_input(const rmec_robot_ports_t *ports) {
  (void)ports;
  CHECK(false);
}

void rmec_robot_read_input(rmec_robot_input_t *input,
                           const rmec_robot_ports_t *ports, uint32_t stamp,
                           bool gap, rmec_robot_input_stats_t *stats) {
  (void)input;
  (void)ports;
  (void)stamp;
  (void)stats;
  CHECK(!gap);
}

static void publish_input(rmec_robot_control_t *robot, uint32_t stamp) {
  const rmec_referee_t referee = {
      .enabled = true,
      .limit_w = 80,
      .power_w = 50,
      .buffer_j = 25,
      .state_ms = stamp,
      .power_ms = stamp,
  };
  CHECK(rmec_robot_remote(robot, dbus, stamp));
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
  if (cycle == 0U || ((hardware_error || overrun_case == EARLY_OVERRUN) &&
                      cycle == boundary + 1U)) {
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
  observation_only = strcmp(argv[1], "observation-only") == 0;
  recover_can_start = strcmp(argv[1], "start-retry") == 0;
  if (strcmp(argv[1], "start-fatal") == 0) {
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
  } else if (strcmp(argv[1], "finish-overrun") == 0) {
    overrun_case = FINISH_OVERRUN;
  }
  if (strcmp(argv[1], "wrap") == 0 || strcmp(argv[1], "wrap-fresh") == 0) {
    offset = UINT32_MAX - 120U;
  }
  if (recover_can_start) {
    offset = UINT32_MAX - 150U;
  }
  config = silent || strcmp(argv[1], "standard") == 0
               ? &rmec_robot_bench_config
               : &rmec_robot_fixture_config;
  const rmec_can_port_t can = {
      .start = start, .receive = receive, .send = send, .cancel_tx = cancel};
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
  CHECK(cycle == CYCLE_COUNT);
  CHECK(input_starts == 1U);
  if (recover_can_start) {
    CHECK(can_starts == 3U && startup_delays == 2U);
    CHECK(zero_frame(&sent[0]) && zero_frame(&sent[1]) && zero_frame(&sent[2]));
    CHECK(!zero_frame(&sent[3]));
  }
  if (silent) {
    CHECK(sent_count == 0 && cancel_count == 0 && rmec_robot_arm == 0);
    return 0;
  }
  CHECK(sent_count == CYCLE_COUNT);
  compare_healthy_frames();
  if (inhibits_at_boundary()) {
    CHECK(cancel_count == 1 && cancel_cycle == boundary);
    CHECK(sent[boundary].id != sent[boundary + 1U].id &&
          sent[boundary].id == sent[boundary + 2U].id);
    for (unsigned int i = boundary; i < 17U; ++i) {
      CHECK(zero_frame(&sent[i]));
    }
    CHECK(!zero_frame(&sent[17]) && rmec_robot_arm == 1U);
  } else {
    CHECK(!zero_frame(&sent[boundary]));
  }
  return 0;
}
