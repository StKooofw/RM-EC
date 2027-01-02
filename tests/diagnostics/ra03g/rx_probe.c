#include "FreeRTOS.h"
#include "task.h"

#include "rmec_dbus.h"
#include "robot_ports.h"

#define BYTE_HASH_INITIAL UINT32_C(2166136261)
#define BYTE_HASH_PRIME UINT32_C(16777619)
enum { STACK_WORDS = 512, MAX_HOLD_MS = 100 };

typedef struct {
  uint32_t data_bytes, byte_hash, idle_events, gap_events;
  uint32_t last_data_ms, last_gap_ms, last_gap_generation;
  rmec_uart_async_status_t status;
} rx_counts_t;

typedef struct {
  uint32_t polls, max_poll_interval_ms, sampled_ms;
  uint32_t hold_start_ms, hold_end_ms;
  uint32_t dbus_frames, dbus_last_frame_ms, dbus_used_generation;
  uint32_t referee_state_frames, referee_power_frames, referee_last_frame_ms;
  uint32_t referee_parser_rejected;
  rmec_robot_input_stats_t input;
  rx_counts_t dbus, referee;
} capture_t;

/* The debugger accepts snapshots only when the sequence is unchanged and even.
 */
volatile uint32_t ra03g_capture_sequence;
volatile capture_t ra03g_capture;
volatile uint32_t ra03g_hold_request_ms;

static const rmec_robot_ports_t *ports;
static rmec_robot_input_t input;
static capture_t capture = {
    .dbus.byte_hash = BYTE_HASH_INITIAL,
    .referee.byte_hash = BYTE_HASH_INITIAL,
};
static StaticTask_t task_storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t task_stack[STACK_WORDS];

rmec_status_t __real_rmec_uart_async_rx_drain(rmec_uart_async_t *uart,
                                              rmec_uart_async_event_t *events,
                                              size_t capacity, size_t *count);

rmec_status_t __wrap_rmec_uart_async_rx_drain(rmec_uart_async_t *uart,
                                              rmec_uart_async_event_t *events,
                                              size_t capacity, size_t *count) {
  const rmec_status_t result =
      __real_rmec_uart_async_rx_drain(uart, events, capacity, count);
  rx_counts_t *rx = uart == ports->dbus ? &capture.dbus : &capture.referee;
  for (size_t index = 0; index < *count; ++index) {
    const rmec_uart_async_event_t *event = &events[index];
    switch (event->type) {
    case RMEC_UART_ASYNC_DATA:
      ++rx->data_bytes;
      rx->byte_hash = (rx->byte_hash ^ event->byte) * BYTE_HASH_PRIME;
      rx->last_data_ms = event->timestamp_ms;
      break;
    case RMEC_UART_ASYNC_IDLE:
      ++rx->idle_events;
      break;
    case RMEC_UART_ASYNC_GAP:
      ++rx->gap_events;
      rx->last_gap_ms = event->timestamp_ms;
      rx->last_gap_generation = event->rx_generation;
      break;
    }
  }
  return result;
}

unsigned int __real_rmec_referee_feed(rmec_referee_t *parser, uint8_t byte,
                                      uint32_t timestamp);

unsigned int __wrap_rmec_referee_feed(rmec_referee_t *parser, uint8_t byte,
                                      uint32_t timestamp) {
  const unsigned int accepted =
      __real_rmec_referee_feed(parser, byte, timestamp);
  if ((accepted & RMEC_REFEREE_STATE) != 0U) {
    ++capture.referee_state_frames;
    capture.referee_last_frame_ms = parser->state_ms;
  }
  if ((accepted & RMEC_REFEREE_POWER) != 0U) {
    ++capture.referee_power_frames;
    capture.referee_last_frame_ms = parser->power_ms;
  }
  return accepted;
}

static void publish(void) {
  ++ra03g_capture_sequence;
  ra03g_capture = capture;
  ++ra03g_capture_sequence;
}

static void run(void *argument) {
  (void)argument;
  rmec_robot_start_input(&input, ports, &capture.input);
  uint32_t previous = rmec_time_now_ms(ports->time);
  TickType_t release = xTaskGetTickCount();
  for (;;) {
    uint32_t hold = ra03g_hold_request_ms;
    if (hold != 0U) {
      ra03g_hold_request_ms = 0U;
      if (hold > MAX_HOLD_MS) {
        hold = MAX_HOLD_MS;
      }
      capture.hold_start_ms = rmec_time_now_ms(ports->time);
      vTaskDelay(pdMS_TO_TICKS(hold));
      capture.hold_end_ms = rmec_time_now_ms(ports->time);
    }

    const uint32_t now = rmec_time_now_ms(ports->time);
    const uint32_t elapsed = now - previous;
    previous = now;
    if (elapsed > capture.max_poll_interval_ms) {
      capture.max_poll_interval_ms = elapsed;
    }
    rmec_robot_read_input(&input, ports, now, elapsed >= 50U, &capture.input);
    const rmec_status_t dbus_status =
        rmec_uart_async_get_status(ports->dbus, &capture.dbus.status);
    (void)rmec_uart_async_get_status(ports->referee, &capture.referee.status);
    rmec_dbus_t decoded;
    if (input.dbus_ready && !input.dbus.reject && dbus_status == RMEC_OK &&
        capture.dbus.status.state == RMEC_UART_ASYNC_RUNNING &&
        capture.dbus.status.rx_generation == input.dbus.generation &&
        rmec_time_elapsed_ms(ports->time, input.dbus_frame_ms) <
            RMEC_REMOTE_TIMEOUT_MS &&
        rmec_dbus_decode(input.dbus_frame, sizeof input.dbus_frame, &decoded)) {
      ++capture.dbus_frames;
      capture.dbus_last_frame_ms = input.dbus_frame_ms;
      capture.dbus_used_generation = capture.dbus.status.rx_generation;
    }
    capture.referee_parser_rejected = input.referee_parser.rejected;
    rmec_robot_recover_input(&input, ports, &capture.input);
    ++capture.polls;
    capture.sampled_ms = rmec_time_now_ms(ports->time);
    publish();
    (void)xTaskPeriodicDelay(&release, pdMS_TO_TICKS(RMEC_ROBOT_PERIOD_MS));
  }
}

bool __wrap_rmec_robot_create_task(const rmec_robot_ports_t *bound,
                                   const rmec_robot_config_t *config,
                                   bool silent) {
  (void)config;
  if (!silent) {
    return false;
  }
  ports = bound;
  return xTaskCreateStatic(run, "RA03g UART RX", STACK_WORDS, NULL, 1U,
                           task_stack, &task_storage) != NULL;
}
