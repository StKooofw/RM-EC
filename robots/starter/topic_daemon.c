#include "rmec_application_runtime.h"
#include "rmec_system.h"
#include "rmec_task_registry.h"
#include "rmec_topic_rtos.h"

enum { STACK_WORDS = 256U, FRESH_MS = 100U, PAUSE_MS = 500U, SOURCE_ID = 1U, TASK_BUDGET_MS = 5U };
enum { SUBSCRIBER, PUBLISHER };

static const rmec_task_contract_t subscriber_contract = {
    .name = "Sample RX", .stack_words = STACK_WORDS, .priority = 2U, .budget_ms = TASK_BUDGET_MS,
};
static const rmec_task_contract_t publisher_contract = {
    .name = "Sample TX", .stack_words = STACK_WORDS, .priority = 1U, .budget_ms = TASK_BUDGET_MS,
    .period_ms = PAUSE_MS,
};
rmec_task_registry_t rmec_second_app_tasks;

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
    rmec_application_state_t application_state;
    rmec_application_safety_reason_t safety_reason;
    uint32_t safety_actions;
    uint32_t application_errors;
    bool outputs_inhibited;
    bool output_permission_revoked;
    uint32_t applied_sample;
} rmec_second_app_observation;
static rmec_event_log_t events;
static rmec_application_runtime_t application_runtime;

static rmec_status_t set_output_inhibit(void *context, bool inhibited,
                                        rmec_application_safety_reason_t reason)
{
    (void)context;
    rmec_second_app_observation.safety_reason = reason;
    if (inhibited) {
        rmec_second_app_observation.applied_sample = 0U;
    }
    ++rmec_second_app_observation.safety_actions;
    return RMEC_OK;
}

static bool recovery_ready(void *context)
{
    (void)context;
    return rmec_second_app_observation.state == RMEC_LINK_ONLINE &&
           rmec_second_app_observation.samples != 0U;
}

static void update_application_state(void)
{
    rmec_second_app_observation.application_state =
        rmec_application_runtime_state(&application_runtime);
    rmec_second_app_observation.output_permission_revoked =
        !rmec_application_runtime_outputs_permitted(&application_runtime);
    rmec_second_app_observation.outputs_inhibited =
        rmec_application_runtime_inhibit_confirmed(&application_runtime);
    rmec_second_app_observation.safety_reason = application_runtime.active_safety_reason;
}

static void record_application_error(rmec_status_t status, uint32_t now)
{
    if (status != RMEC_OK) {
        ++rmec_second_app_observation.application_errors;
        (void)rmec_application_runtime_fault(&application_runtime,
                                             RMEC_APPLICATION_SAFETY_APPLICATION_FAULT, now);
    }
    update_application_state();
}

static void begin_work(unsigned int slot)
{
    taskENTER_CRITICAL();
    (void)rmec_task_start(&rmec_second_app_tasks, slot, xTaskGetTickCount());
    taskEXIT_CRITICAL();
}

static void finish_work(unsigned int slot)
{
    const TickType_t finished = xTaskGetTickCount();
    const UBaseType_t stack_words = uxTaskGetStackHighWaterMark(NULL);
    taskENTER_CRITICAL();
    (void)rmec_task_finish(&rmec_second_app_tasks, slot, finished, stack_words);
    taskEXIT_CRITICAL();
}

static void receive(void *context)
{
    (void)context;
    rmec_subscription_t cursor = {0};
    rmec_daemon_t daemon = {0};
    for (;;) {
        /* A wake without a publication must not renew the sample's lifetime. */
        TickType_t wait = pdMS_TO_TICKS(FRESH_MS);
        if (daemon.state == RMEC_LINK_ONLINE) {
            const TickType_t age = xTaskGetTickCount() - daemon.last_ms;
            wait = age < wait ? wait - age : 0U;
        }
        (void)rmec_topic_wait(wait);
        begin_work(SUBSCRIBER);
        uint32_t now, sample;
        rmec_link_t previous = daemon.state;
        rmec_topic_result_t result =
            rmec_topic_read_current_locked(&topic, &cursor, &sample,
                                           xTaskGetTickCount, &now, FRESH_MS);
        /* Keep the timeout visible if a new sample replaced the expired value. */
        const bool missed_deadline = result == RMEC_TOPIC_NEW && previous == RMEC_LINK_ONLINE &&
                                     sample - daemon.last_ms >= FRESH_MS;
        if (result == RMEC_TOPIC_NEW && !missed_deadline) {
            rmec_daemon_feed(&daemon, sample, SOURCE_ID, &events);
            rmec_second_app_observation.last_sample = sample;
            ++rmec_second_app_observation.samples;
        }
        rmec_daemon_poll(&daemon, now, FRESH_MS, false, SOURCE_ID, &events);
        rmec_second_app_observation.state = daemon.state;
        rmec_status_t status = RMEC_OK;
        if (previous == RMEC_LINK_ONLINE && daemon.state == RMEC_LINK_OFFLINE) {
            ++rmec_second_app_observation.timeouts;
            status = rmec_application_runtime_stop(&application_runtime,
                                                   RMEC_APPLICATION_SAFETY_INPUT_STALE, now);
        } else if (daemon.state == RMEC_LINK_ONLINE && previous != RMEC_LINK_ONLINE) {
            if (previous == RMEC_LINK_OFFLINE) {
                ++rmec_second_app_observation.recoveries;
                status = rmec_application_runtime_recover(&application_runtime, now);
            } else if (application_runtime.state == RMEC_APPLICATION_INITIALIZING) {
                status = rmec_application_runtime_ready(&application_runtime, now);
            }
            if (status == RMEC_OK) {
                status = rmec_application_runtime_start(&application_runtime, now);
            }
        }
        record_application_error(status, now);
        if (result == RMEC_TOPIC_NEW &&
            rmec_application_runtime_outputs_permitted(&application_runtime)) {
            rmec_second_app_observation.applied_sample = sample;
        }
        finish_work(SUBSCRIBER);
    }
}

static void publish(void *context)
{
    (void)context;
    TickType_t release = xTaskGetTickCount();
    for (;;) {
        begin_work(PUBLISHER);
        uint32_t sample = xTaskGetTickCount();
        rmec_topic_publish_wake(&topic, &sample, sample, &subscriber, 1U);
        finish_work(PUBLISHER);
        (void)xTaskPeriodicDelay(&release, pdMS_TO_TICKS(PAUSE_MS));
    }
}

static rmec_status_t create_tasks(void *context)
{
    static const rmec_application_runtime_binding_t binding = {
        .set_output_inhibit = set_output_inhibit,
        .recovery_ready = recovery_ready,
    };
    const rmec_status_t status =
        rmec_application_runtime_init(&application_runtime, &binding, xTaskGetTickCount());
    update_application_state();
    if (status != RMEC_OK) {
        return status;
    }
    if (!rmec_task_register(&rmec_second_app_tasks, SUBSCRIBER, RMEC_TASK_EVENT, subscriber_contract)) {
        return RMEC_ERROR_INTERNAL;
    }
    rmec_task_slot_t *slots = rmec_second_app_tasks.slots;
    if (!rmec_task_register(&rmec_second_app_tasks, PUBLISHER, RMEC_TASK_PERIODIC, publisher_contract)) {
        slots[SUBSCRIBER] = (rmec_task_slot_t){0};
        return RMEC_ERROR_INTERNAL;
    }
    subscriber = xTaskCreateStatic(receive, subscriber_contract.name, subscriber_contract.stack_words,
                                   context, subscriber_contract.priority, subscriber_stack, &subscriber_tcb);
    if (subscriber == NULL) {
        slots[SUBSCRIBER] = (rmec_task_slot_t){0};
        slots[PUBLISHER] = (rmec_task_slot_t){0};
        return RMEC_ERROR_INTERNAL;
    }
    TaskHandle_t publisher = xTaskCreateStatic(publish, publisher_contract.name, publisher_contract.stack_words,
                                               context, publisher_contract.priority, publisher_stack, &publisher_tcb);
    if (publisher == NULL) {
        /* The subscriber TCB remains owned until reset. Core will not start the scheduler. */
        slots[PUBLISHER] = (rmec_task_slot_t){0};
        return RMEC_ERROR_INTERNAL;
    }
    return RMEC_OK;
}

const rmec_system_application_t rmec_application = {.create_task = create_tasks};
