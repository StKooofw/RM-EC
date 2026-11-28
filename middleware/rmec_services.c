#include "rmec_services.h"
#include <string.h>

rmec_topic_t *rmec_topic_find(const rmec_topic_registration_t *table, size_t capacity, uint16_t id)
{
    for (size_t i = 0; id != 0U && i < capacity; ++i) {
        if (table[i].id == id) { return table[i].topic; }
    }
    return NULL;
}

bool rmec_topic_register(rmec_topic_registration_t *table, size_t capacity,
                         uint16_t id, rmec_topic_t *topic)
{
    if (id == 0U || !topic || !topic->storage || !topic->size) { return false; }
    size_t available = capacity;
    for (size_t i = 0; i < capacity; ++i) {
        if (table[i].id == id || table[i].topic == topic) { return false; }
        if (table[i].id == 0U && available == capacity) { available = i; }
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

static bool configured(const rmec_motor_service_t *service, unsigned int id)
{
    return id >= 1U && id <= (service->gm6020 ? 7U : 8U) &&
           (service->configured & (1U << (id - 1U))) != 0U;
}

void rmec_motor_poll(rmec_motor_service_t *service, uint32_t now, uint32_t timeout,
                     bool transport_lost, rmec_event_log_t *log)
{
    for (unsigned int i = 0; i < 8U; ++i) {
        rmec_daemon_poll(&service->watchdogs[i], now, timeout, transport_lost, (uint16_t)(i + 1U), log);
        if (service->watchdogs[i].state != RMEC_LINK_ONLINE) { service->requests[i] = 0; }
    }
}

bool rmec_motor_receive(rmec_motor_service_t *service, const rmec_can_frame_t *frame,
                        uint32_t now, rmec_event_log_t *log)
{
    const unsigned int base = service->gm6020 ? 0x204U : 0x200U;
    if (frame->id <= base || !configured(service, frame->id - base)) { return false; }
    const uint8_t id = (uint8_t)(frame->id - base);
    rmec_dji_feedback_t *feedback = &service->feedback[id - 1U];
    if (!(service->gm6020 ? rmec_gm6020_feedback(frame, id, feedback) : rmec_dji_feedback(frame, id, feedback))) {
        return false;
    }
    if (!service->gm6020 && service->models[id - 1U] == RMEC_DJI_C610) { feedback->temperature = 0; }
    rmec_daemon_feed(&service->watchdogs[id - 1U], now, id, log);
    return true;
}

bool rmec_motor_request(rmec_motor_service_t *service, uint8_t id, int16_t command)
{
    if (!configured(service, id) || service->watchdogs[id - 1U].state != RMEC_LINK_ONLINE) { return false; }
    service->requests[id - 1U] = command;
    return true;
}

bool rmec_motor_group(const rmec_motor_service_t *service, uint8_t first_id,
                      bool enabled, rmec_can_frame_t *frame)
{
    if (first_id != 1U && first_id != 5U) { return false; }
    int16_t commands[4] = {0};
    for (unsigned int i = 0; i < 4U; ++i) {
        const unsigned int id = first_id + i;
        if (enabled && configured(service, id) && service->watchdogs[id - 1U].state == RMEC_LINK_ONLINE) {
            commands[i] = service->requests[id - 1U];
        }
    }
    return service->gm6020 ? rmec_gm6020_voltage(first_id, commands, frame) :
                             rmec_dji_group_command(first_id, &service->models[first_id - 1U], commands, frame);
}
