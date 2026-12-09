#include "rmec_common_services.h"
#include "rmec_isr_diagnostics.h"
#include "rmec_task_registry.h"

#define CHECK(test) do { if (!(test)) { return __LINE__; } } while (0)

int main(void)
{
    uint32_t storage = 0U;
    uint32_t published = 42U;
    uint32_t received = 0U;
    rmec_topic_t topic = {.storage = &storage, .size = sizeof storage};
    rmec_subscription_t cursor = {0};
    rmec_daemon_t daemon = {0};
    rmec_event_log_t log = {0};
    rmec_event_t event;
    rmec_isr_diag_t queue = {0};
    rmec_isr_event_t diagnostic;
    rmec_task_registry_t registry = {0};
    const rmec_task_contract_t contract = {
        .name = "services", .period_ms = 4U, .budget_ms = 2U, .stack_words = 128U,
    };

    rmec_topic_publish(&topic, &published, 10U);
    CHECK(rmec_topic_read(&topic, &cursor, &received, 11U, 4U) == RMEC_TOPIC_NEW);
    CHECK(received == published);
    rmec_daemon_feed(&daemon, 11U, 1U, &log);
    rmec_daemon_poll(&daemon, 15U, 4U, false, 1U, &log);
    CHECK(rmec_log_read(&log, 1U, &event) && event.state == RMEC_LINK_OFFLINE);
    CHECK(rmec_isr_diag_push(&queue, (rmec_isr_event_t){event.ms, event.source, 1U, RMEC_DIAG_WARNING}));
    CHECK(rmec_isr_diag_pop(&queue, &diagnostic) && diagnostic.ms == 15U);
    CHECK(rmec_task_register(&registry, 0U, RMEC_TASK_PERIODIC, contract));
    return 0;
}
