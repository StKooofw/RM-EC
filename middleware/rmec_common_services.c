#include "rmec_common_services.h"
#include <string.h>

rmec_topic_t *rmec_topic_find(const rmec_topic_registration_t *table, size_t capacity, uint16_t id)
{
    for (size_t i = 0; id != 0U && i < capacity; ++i) {
        if (table[i].id == id) { return table[i].topic; }
    }
    return NULL;
}

static bool payloads_overlap(const rmec_topic_t *a, const rmec_topic_t *b)
{
    const uintptr_t left = (uintptr_t)a->storage;
    const uintptr_t right = (uintptr_t)b->storage;
    return left <= right ? right - left < a->size : left - right < b->size;
}

bool rmec_topic_register(rmec_topic_registration_t *table, size_t capacity,
                         uint16_t id, rmec_topic_t *topic)
{
    if (id == 0U || !topic || !topic->storage || !topic->size) { return false; }
    size_t available = capacity;
    for (size_t i = 0; i < capacity; ++i) {
        if (table[i].id == 0U) {
            if (available == capacity) { available = i; }
        } else if (table[i].id == id || payloads_overlap(table[i].topic, topic)) {
            return false;
        }
    }
    if (available == capacity) { return false; }
    table[available] = (rmec_topic_registration_t){id, topic};
    return true;
}

void rmec_topic_publish(rmec_topic_t *topic, const void *value, uint32_t now)
{
    memcpy(topic->storage, value, topic->size);
    topic->published_ms = now;
    ++topic->sequence;
    topic->ready = true;
}

rmec_topic_result_t rmec_topic_read(const rmec_topic_t *topic, rmec_subscription_t *cursor,
                                    void *value, uint32_t now, uint32_t timeout)
{
    if (!topic->ready) { return RMEC_TOPIC_EMPTY; }
    if (timeout && now - topic->published_ms >= timeout) { return RMEC_TOPIC_STALE; }
    if (cursor->seen && cursor->sequence == topic->sequence) { return RMEC_TOPIC_SAME; }
    memcpy(value, topic->storage, topic->size);
    *cursor = (rmec_subscription_t){topic->sequence, true};
    return RMEC_TOPIC_NEW;
}

static void transition(rmec_daemon_t *daemon, rmec_link_t state, uint32_t now,
                       uint16_t source, rmec_event_log_t *log)
{
    if (daemon->state == state) { return; }
    daemon->state = state;
    if (log) {
        rmec_log_append(log, (rmec_event_t){now, source, state});
    }
}

void rmec_log_append(rmec_event_log_t *log, rmec_event_t event)
{
    log->records[log->next] = event;
    log->next = (log->next + 1U) % RMEC_LOG_CAPACITY;
    if (log->count < RMEC_LOG_CAPACITY) { ++log->count; }
}

bool rmec_log_read(const rmec_event_log_t *log, unsigned int index, rmec_event_t *event)
{
    if (index >= log->count) { return false; }
    const unsigned int oldest = log->next + RMEC_LOG_CAPACITY - log->count;
    *event = log->records[(oldest + index) % RMEC_LOG_CAPACITY];
    return true;
}

void rmec_daemon_feed(rmec_daemon_t *daemon, uint32_t now, uint16_t source, rmec_event_log_t *log)
{
    daemon->last_ms = now;
    transition(daemon, RMEC_LINK_ONLINE, now, source, log);
}

void rmec_daemon_poll(rmec_daemon_t *daemon, uint32_t now, uint32_t timeout,
                      bool transport_lost, uint16_t source, rmec_event_log_t *log)
{
    if (daemon->state == RMEC_LINK_ONLINE && (transport_lost || now - daemon->last_ms >= timeout)) {
        transition(daemon, RMEC_LINK_OFFLINE, now, source, log);
    }
}
