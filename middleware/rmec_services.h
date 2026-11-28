#ifndef RMEC_SERVICES_H
#define RMEC_SERVICES_H
#include "rmec_dji_motor.h"
#include <stddef.h>

/* All accesses to a shared object must be serialized by its owner or the same
 * external lock. Task/foreground only. Millisecond intervals use uint32_t wrap. */
typedef struct {
    void *storage;
    size_t size;
    uint32_t sequence, published_ms;
    bool ready;
} rmec_topic_t;
typedef struct { uint32_t sequence; bool seen; } rmec_subscription_t;
typedef struct { uint16_t id; rmec_topic_t *topic; } rmec_topic_registration_t;
/* Register static topics before sharing the table. ID zero is reserved. */
bool rmec_topic_register(rmec_topic_registration_t *table, size_t capacity,
                         uint16_t id, rmec_topic_t *topic);
rmec_topic_t *rmec_topic_find(const rmec_topic_registration_t *table, size_t capacity, uint16_t id);
typedef enum { RMEC_TOPIC_EMPTY, RMEC_TOPIC_NEW, RMEC_TOPIC_SAME, RMEC_TOPIC_STALE } rmec_topic_result_t;
void rmec_topic_publish(rmec_topic_t *topic, const void *value, uint32_t now);
/* timeout=0 disables expiry. Only NEW copies the value and advances the cursor. */
rmec_topic_result_t rmec_topic_read(const rmec_topic_t *topic, rmec_subscription_t *cursor,
                                    void *value, uint32_t now, uint32_t timeout);

typedef enum { RMEC_LINK_WAITING, RMEC_LINK_ONLINE, RMEC_LINK_OFFLINE } rmec_link_t;
typedef struct { uint32_t last_ms; rmec_link_t state; } rmec_daemon_t;
typedef struct { uint32_t ms; uint16_t source; rmec_link_t state; } rmec_event_t;
enum { RMEC_LOG_CAPACITY = 16 };
typedef struct {
    rmec_event_t records[RMEC_LOG_CAPACITY];
    unsigned int next, count;
} rmec_event_log_t;
/* Index zero is the oldest retained event. A full log overwrites the oldest. */
void rmec_log_append(rmec_event_log_t *log, rmec_event_t event);
bool rmec_log_read(const rmec_event_log_t *log, unsigned int index, rmec_event_t *event);
void rmec_daemon_feed(rmec_daemon_t *daemon, uint32_t now, uint16_t source, rmec_event_log_t *log);
void rmec_daemon_poll(rmec_daemon_t *daemon, uint32_t now, uint32_t timeout,
                      bool transport_lost, uint16_t source, rmec_event_log_t *log);

/* One static service per bus. Configure masks/models before use. A GM6020 bus
 * uses legacy voltage commands and IDs 1..7. Otherwise use C610/C620 IDs 1..8. */
typedef struct {
    rmec_dji_model_t models[8];
    rmec_dji_feedback_t feedback[8];
    rmec_daemon_t watchdogs[8];
    int16_t requests[8];
    uint8_t configured;
    bool gm6020;
} rmec_motor_service_t;
/* Poll before RX and each control cycle. A recovered device requires a new request. */
void rmec_motor_poll(rmec_motor_service_t *service, uint32_t now, uint32_t timeout,
                     bool transport_lost, rmec_event_log_t *log);
bool rmec_motor_receive(rmec_motor_service_t *service, const rmec_can_frame_t *frame,
                        uint32_t now, rmec_event_log_t *log);
bool rmec_motor_request(rmec_motor_service_t *service, uint8_t id, int16_t command);
bool rmec_motor_group(const rmec_motor_service_t *service, uint8_t first_id,
                      bool enabled, rmec_can_frame_t *frame);
#endif
