#ifndef RMEC_TOPIC_RTOS_H
#define RMEC_TOPIC_RTOS_H
#include "FreeRTOS.h"
#include "rmec_common_services.h"
#include "task.h"

/* Single-core task context. A topic must use these wrappers for every access.
 * Subscriber handles are fixed for the topic lifetime. Reserve notification
 * slot zero for this consumer. A notification signals new data and may
 * coalesce. */
static inline void rmec_topic_publish_wake(rmec_topic_t *topic,
                                           const void *value, uint32_t now,
                                           const TaskHandle_t *subscribers,
                                           size_t count) {
  taskENTER_CRITICAL();
  rmec_topic_publish(topic, value, now);
  taskEXIT_CRITICAL();
  for (size_t i = 0; i < count; ++i) {
    (void)xTaskNotify(subscribers[i], 1U, eSetBits);
  }
}

static inline rmec_topic_result_t
rmec_topic_read_locked(const rmec_topic_t *topic, rmec_subscription_t *cursor,
                       void *value, uint32_t now, uint32_t timeout) {
  taskENTER_CRITICAL();
  const rmec_topic_result_t result =
      rmec_topic_read(topic, cursor, value, now, timeout);
  taskEXIT_CRITICAL();
  return result;
}

/* When testing freshness against the current time, sample the same clock the
 * publisher uses while holding the topic lock. The clock must be safe to read
 * in a task critical section. observed_ms receives that same sample. */
static inline rmec_topic_result_t rmec_topic_read_current_locked(
    const rmec_topic_t *topic, rmec_subscription_t *cursor, void *value,
    uint32_t (*now_ms)(void), uint32_t *observed_ms, uint32_t timeout) {
  taskENTER_CRITICAL();
  *observed_ms = now_ms();
  const rmec_topic_result_t result =
      rmec_topic_read(topic, cursor, value, *observed_ms, timeout);
  taskEXIT_CRITICAL();
  return result;
}

/* Fixed lifetime, one cursor per subscriber. Retire expired publications under
 * the same lock as the read so a silent producer cannot replay them at wrap.
 * A seen cursor here means consumed or discarded, not necessarily delivered. */
static inline rmec_topic_result_t rmec_topic_consume_current_locked(
    const rmec_topic_t *topic, rmec_subscription_t *cursor, void *value,
    uint32_t (*now_ms)(void), uint32_t *observed_ms, uint32_t timeout) {
  taskENTER_CRITICAL();
  *observed_ms = now_ms();
  const rmec_topic_result_t result =
      rmec_topic_read(topic, cursor, value, *observed_ms, timeout);
  if (result == RMEC_TOPIC_STALE) {
    *cursor = (rmec_subscription_t){topic->sequence, true};
  }
  taskEXIT_CRITICAL();
  return result;
}

static inline bool rmec_topic_wait(TickType_t ticks) {
  return xTaskNotifyWait(0U, UINT32_MAX, NULL, ticks) == pdTRUE;
}
#endif
