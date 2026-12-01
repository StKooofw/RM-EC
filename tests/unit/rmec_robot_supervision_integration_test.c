#include "FreeRTOS.h"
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
static uint32_t offset;
static bool silent, expires, hardware_error, pending_nonzero;
static const rmec_robot_config_t *config;
static const rmec_robot_control_t *observed_robot;
static rmec_robot_control_t reference;
static rmec_can_frame_t sent[CYCLE_COUNT];
static unsigned int sent_cycles[CYCLE_COUNT], cancel_cycle;
extern volatile uint32_t rmec_robot_arm;

static bool zero_frame(const rmec_can_frame_t *frame) {
  static const uint8_t zero[8] = {0};
  return frame->length == sizeof zero &&
         memcmp(frame->data, zero, sizeof zero) == 0;
}

static rmec_status_t start(bool monitor_only) {
  CHECK(monitor_only == silent);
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
  sent[sent_count] = *frame;
  sent_cycles[sent_count++] = cycle;
  if ((expires || hardware_error) && cycle == boundary) {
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
  if (++clock_reads == (cycle == 0U ? 5U : 4U) && expires &&
      cycle == boundary) {
    return offset + cycle_ms[cycle] + 1U;
  }
  return offset + cycle_ms[cycle];
}

static void delay(uint32_t ms) {
  CHECK(ms == 2U && clock_reads == (cycle == 0U ? 6U : 5U));
  if (cycle == 2U) {
    for (unsigned int wheel = 0; wheel < 4; ++wheel) {
      CHECK(observed_robot->wheel_motor[wheel].online);
      CHECK(observed_robot->wheel_motor[wheel].feedback_ms == offset + 100U);
      CHECK(observed_robot->wheel_motor[wheel].speed_rpm == (int)(wheel + 10U));
    }
  }
  if ((expires || hardware_error) && cycle == boundary) {
    CHECK(rmec_robot_arm == 0);
    for (unsigned int wheel = 0; wheel < 4; ++wheel) {
      CHECK(!observed_robot->wheel_motor[wheel].online);
      CHECK(!observed_robot->wheel_motor[wheel].enabled);
      CHECK(observed_robot->motors.requests[config->wheels[wheel].id - 1U] ==
            0);
    }
  }
  if (hardware_error && (cycle == 11U || cycle == 12U)) {
    CHECK(!observed_robot->wheel_motor[0].online);
  }
  CHECK((expires || hardware_error) || cycle != boundary || silent ||
        rmec_robot_arm == 1U);
  if (++cycle == CYCLE_COUNT) {
    longjmp(finished, 1);
  }
  if (cycle == 3 || cycle == 11 || cycle == 17) {
    rmec_robot_arm = 1;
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
  task_entry = entry;
  return storage;
}

void vTaskDelay(TickType_t ticks) {
  (void)ticks;
  CHECK(false);
}

UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t task) {
  CHECK(!task);
  return 512;
}

bool rmec_robot_record_line(void *context, const char *data, uint32_t length) {
  (void)context;
  (void)data;
  (void)length;
  return true;
}

void rmec_robot_start_input(rmec_robot_input_t *input,
                            const rmec_robot_ports_t *ports,
                            rmec_robot_input_stats_t *stats) {
  (void)input;
  (void)ports;
  (void)stats;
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
  CHECK(!deadline);
  observed_robot = robot;
  if (cycle == 0U || (hardware_error && cycle == 11U)) {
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
  for (unsigned int i = 3;
       i < boundary + (unsigned int)(!expires && !hardware_error); ++i) {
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
  if (strcmp(argv[1], "wrap") == 0 || strcmp(argv[1], "wrap-fresh") == 0) {
    offset = UINT32_MAX - 120U;
  }
  config = silent || strcmp(argv[1], "standard") == 0
               ? &rmec_robot_bench_config
               : &rmec_robot_fixture_config;
  const rmec_can_port_t can = {
      .start = start, .receive = receive, .send = send, .cancel_tx = cancel};
  const rmec_time_source_t time = {.now_ms = now, .delay_ms = delay};
  const rmec_robot_ports_t ports = {.time = &time, .can = &can};
  CHECK(rmec_robot_create_task(&ports, config, silent));
  if (setjmp(finished) == 0) {
    task_entry(NULL);
  }
  CHECK(cycle == CYCLE_COUNT);
  if (silent) {
    CHECK(sent_count == 0 && cancel_count == 0 && rmec_robot_arm == 0);
    return 0;
  }
  CHECK(sent_count == CYCLE_COUNT);
  compare_healthy_frames();
  if (expires || hardware_error) {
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
