#include "rmec_system.h"
#include "rmec_topic_rtos.h"

enum { STACK_WORDS = 256U, FRESH_MS = 100U, PAUSE_MS = 500U, SOURCE_ID = 1U };

static StaticTask_t subscriber_tcb, publisher_tcb;
_Alignas(portBYTE_ALIGNMENT) static StackType_t subscriber_stack[STACK_WORDS];
_Alignas(portBYTE_ALIGNMENT) static StackType_t publisher_stack[STACK_WORDS];
static TaskHandle_t subscriber;
static uint32_t storage;
static rmec_topic_t topic = {.storage = &storage, .size = sizeof storage};

/* Subscriber owns the daemon and event log. Read the snapshot while halted. */
volatile struct {
    rmec_link_t state;
    uint32_t last_sample;
    uint32_t samples;
    uint32_t timeouts;
    uint32_t recoveries;
} rmec_second_app_observation;
static rmec_event_log_t events;

static void receive(void *context)
{
    (void)context;
    rmec_subscription_t cursor = {0};
    rmec_daemon_t daemon = {0};
    for (;;) {
        (void)rmec_topic_wait(pdMS_TO_TICKS(FRESH_MS));
        uint32_t now = xTaskGetTickCount();
        uint32_t sample;
        rmec_link_t previous = daemon.state;
        rmec_topic_result_t result = rmec_topic_read_locked(&topic, &cursor, &sample, now, FRESH_MS);
        if (result == RMEC_TOPIC_NEW) {
            rmec_daemon_feed(&daemon, sample, SOURCE_ID, &events);
            rmec_second_app_observation.last_sample = sample;
            ++rmec_second_app_observation.samples;
        }
        rmec_daemon_poll(&daemon, now, FRESH_MS, false, SOURCE_ID, &events);
        if (previous == RMEC_LINK_ONLINE && daemon.state == RMEC_LINK_OFFLINE) {
            ++rmec_second_app_observation.timeouts;
        }
        if (previous == RMEC_LINK_OFFLINE && daemon.state == RMEC_LINK_ONLINE) {
            ++rmec_second_app_observation.recoveries;
        }
        rmec_second_app_observation.state = daemon.state;
    }
}

static void publish(void *context)
{
    (void)context;
    for (;;) {
        uint32_t sample = xTaskGetTickCount();
        rmec_topic_publish_wake(&topic, &sample, sample, &subscriber, 1U);
        vTaskDelay(pdMS_TO_TICKS(PAUSE_MS));
    }
}

static rmec_status_t create_tasks(void *context)
{
    subscriber = xTaskCreateStatic(receive, "Sample RX", STACK_WORDS, context, 2U,
                                    subscriber_stack, &subscriber_tcb);
    if (subscriber == NULL) {
        return RMEC_ERROR_INTERNAL;
    }
    TaskHandle_t publisher = xTaskCreateStatic(publish, "Sample TX", STACK_WORDS, context, 1U,
                                               publisher_stack, &publisher_tcb);
    return publisher != NULL ? RMEC_OK : RMEC_ERROR_INTERNAL;
}

const rmec_system_application_t rmec_application = {.create_task = create_tasks};
