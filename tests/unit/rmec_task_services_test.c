#include "rmec_cpu_window.h"
#include "rmec_diagnostics.h"
#include "rmec_task_registry.h"
#include "rmec_topic_rtos.h"
#include <assert.h>
#include <string.h>

static uint32_t notifications[2];
static unsigned int current, locked;
static void (*before_lock)(void);
void taskENTER_CRITICAL(void) {
  if (before_lock != NULL) {
    void (*publish)(void) = before_lock;
    before_lock = NULL;
    publish();
  }
  assert(!locked++);
}
void taskEXIT_CRITICAL(void) {
  assert(locked == 1);
  --locked;
}
int xTaskNotify(TaskHandle_t task, uint32_t value, eNotifyAction action) {
  assert(!locked && task < 2 && action == eSetBits);
  notifications[task] |= value;
  return pdTRUE;
}
int xTaskNotifyWait(uint32_t entry, uint32_t exit, uint32_t *value,
                    TickType_t ticks) {
  assert(!locked && entry == 0 && value == NULL && ticks <= 5);
  const bool ready = notifications[current] != 0;
  notifications[current] &= ~exit;
  return ready;
}

static bool capture(void *expected, const char *line, uint32_t length) {
  return strlen(expected) == length && memcmp(expected, line, length) == 0;
}

static uint32_t clock_ms, payload;
static rmec_topic_t sampled_topic = {.storage = &payload,
                                     .size = sizeof payload};

static void publish_before_lock(void) {
  assert(!locked);
  ++clock_ms;
  rmec_topic_publish_wake(&sampled_topic, &clock_ms, clock_ms, NULL, 0U);
}

static uint32_t read_clock_locked(void) {
  assert(locked == 1U);
  return clock_ms;
}

static void test_topic_snapshot(void) {
  rmec_subscription_t cursor = {0};
  uint32_t out = 42U, observed_ms;

  clock_ms = UINT32_MAX;
  const uint32_t earlier = clock_ms;
  before_lock = publish_before_lock;
  assert(rmec_topic_read_locked(&sampled_topic, &cursor, &out, earlier, 4U) ==
         RMEC_TOPIC_STALE);
  assert(out == 42U && !cursor.seen);

  before_lock = publish_before_lock;
  assert(rmec_topic_read_current_locked(&sampled_topic, &cursor, &out,
                                        read_clock_locked, &observed_ms,
                                        4U) == RMEC_TOPIC_NEW);
  assert(observed_ms == 1U && out == 1U && cursor.sequence == 2U && !locked);
  clock_ms = 5U;
  assert(rmec_topic_read_current_locked(&sampled_topic, &cursor, &out,
                                        read_clock_locked, &observed_ms,
                                        4U) == RMEC_TOPIC_STALE);
  assert(observed_ms == 5U && out == 1U && cursor.sequence == 2U && !locked);

  rmec_subscription_t fixed = {0}, independent = {0};
  out = 42U;
  assert(rmec_topic_consume_current_locked(&sampled_topic, &fixed, &out,
                                           read_clock_locked, &observed_ms,
                                           4U) == RMEC_TOPIC_STALE);
  assert(out == 42U && fixed.seen && fixed.sequence == 2U && !locked);
  assert(rmec_topic_read_locked(&sampled_topic, &independent, &out, 5U, 8U) ==
             RMEC_TOPIC_NEW &&
         out == 1U);
  clock_ms = 2U; /* Same publication after a full clock cycle. */
  out = 42U;
  assert(rmec_topic_consume_current_locked(&sampled_topic, &fixed, &out,
                                           read_clock_locked, &observed_ms,
                                           4U) == RMEC_TOPIC_SAME);
  assert(out == 42U && !locked);
  before_lock = publish_before_lock;
  assert(rmec_topic_consume_current_locked(&sampled_topic, &fixed, &out,
                                           read_clock_locked, &observed_ms,
                                           4U) == RMEC_TOPIC_NEW);
  assert(out == 3U && fixed.sequence == 3U && !locked);
}

int main(void) {
  test_topic_snapshot();
  assert(rmec_cpu_permille(4, UINT64_MAX - 5, 20) == 500);
  assert(rmec_cpu_permille(0, 0, 0) == UINT32_MAX);
  assert(rmec_cpu_permille(21, 0, 20) == UINT32_MAX);
  rmec_task_registry_t registry = {0};
  rmec_task_contract_t contract = {
      .name = "sample", .stack_words = 128, .budget_ms = 2, .period_ms = 4};
  assert(rmec_task_register(&registry, 0, RMEC_TASK_PERIODIC, contract));
  assert(!rmec_task_register(&registry, 0, RMEC_TASK_PERIODIC, contract));
  assert(!rmec_task_register(&registry, 8, RMEC_TASK_PERIODIC, contract));
  contract.period_ms = 0;
  assert(rmec_task_register(&registry, 1, RMEC_TASK_EVENT, contract));
  assert(rmec_task_register(&registry, 2, RMEC_TASK_BACKGROUND, contract));
  assert(!rmec_task_finish(&registry, 0, 0, 0));
  assert(rmec_task_start(&registry, 0, UINT32_MAX - 1));
  assert(!rmec_task_start(&registry, 0, 0));
  assert(rmec_task_finish(&registry, 0, 1, 32));
  rmec_task_slot_t snapshot;
  assert(rmec_task_snapshot(&registry, 0, &snapshot));
  assert(!snapshot.running && snapshot.stats.max_execution_ms == 3 &&
         snapshot.stats.overruns == 1);
  registry.slots[0].stats.runs = UINT32_MAX;
  registry.slots[0].stats.overruns = UINT32_MAX;
  assert(rmec_task_start(&registry, 0, 3));
  assert(rmec_task_finish(&registry, 0, 6, 32));
  assert(rmec_task_snapshot(&registry, 0, &snapshot));
  assert(snapshot.stats.runs == UINT32_MAX &&
         snapshot.stats.overruns == UINT32_MAX);
  assert(rmec_task_start(&registry, 0, 40));
  assert(rmec_task_snapshot(&registry, 0, &snapshot) &&
         snapshot.stats.max_jitter_ms == 33);
  unsigned int storage, source = 17, out;
  rmec_topic_t topic = {.storage = &storage, .size = sizeof storage};
  rmec_topic_registration_t registration[1] = {0};
  assert(rmec_topic_register(registration, 1, 1, &topic));
  assert(rmec_topic_find(registration, 1, 1) == &topic);
  assert(!rmec_topic_register(registration, 1, 1, &topic));
  rmec_subscription_t cursor[2] = {0};
  const TaskHandle_t handles[] = {0, 1};
  assert(!rmec_topic_wait(5));
  rmec_topic_publish_wake(&topic, &source, 1, handles, 2);
  source = 19;
  rmec_topic_publish_wake(&topic, &source, 2, handles, 2);
  for (current = 0; current < 2; ++current) {
    assert(rmec_topic_wait(0) && !rmec_topic_wait(0));
    assert(rmec_topic_read_locked(&topic, &cursor[current], &out, 2, 4) ==
               RMEC_TOPIC_NEW &&
           out == 19);
    assert(rmec_topic_read_locked(&topic, &cursor[current], &out, 6, 4) ==
               RMEC_TOPIC_STALE &&
           out == 19 && cursor[current].sequence == 2);
  }
  source = 29;
  rmec_topic_publish_wake(&topic, &source, 7, handles, 2);
  for (current = 0; current < 2; ++current) {
    assert(rmec_topic_wait(0) && !rmec_topic_wait(0));
    assert(rmec_topic_read_locked(&topic, &cursor[current], &out, 7, 4) ==
               RMEC_TOPIC_NEW &&
           out == 29 && cursor[current].sequence == 3);
    assert(rmec_topic_read_locked(&topic, &cursor[current], &out, 7, 4) ==
           RMEC_TOPIC_SAME);
  }
  assert(rmec_diag_event_write(RMEC_EVENT_DROP, UINT32_MAX, UINT32_MAX, capture,
                               "drop 4294967295 4294967295\r\n"));
  rmec_fault_slot_t fault = {0};
  assert(rmec_fault_report(&fault, 2, 7, RMEC_DIAG_WARNING, 4, 100));
  assert(rmec_fault_recover(&fault, 5) && !fault.active);
  assert(!rmec_fault_recover(&fault, 6));
  assert(rmec_diag_event_write(RMEC_EVENT_RECOVER, fault.recovered_ms,
                               fault.record.source, capture,
                               "recover 5 2\r\n"));
  assert(rmec_diag_event_write(RMEC_EVENT_TIMEOUT, 6, 1, capture,
                               "timeout 6 1\r\n"));
  return 0;
}
