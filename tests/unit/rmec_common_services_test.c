#include "rmec_common_services.h"
#include "rmec_isr_diagnostics.h"
#include "rmec_task_registry.h"

#define CHECK(test) do { if (!(test)) { return __LINE__; } } while (0)

static int independent_payloads(void)
{
    uint8_t pool[8] = {0};
    rmec_topic_registration_t table[2] = {0};
    rmec_topic_t first = {.storage = pool + 2, .size = 3U};
    rmec_topic_t other = {.storage = pool + 4, .size = 4U};
    rmec_subscription_t cursor = {0};
    const uint8_t a[] = {1U, 2U, 3U}, b[] = {9U, 8U, 7U, 6U};
    uint8_t value[4] = {0};

    CHECK(rmec_topic_register(table, 2U, 1U, &first));
    const bool overlap = rmec_topic_register(table, 2U, 2U, &other);
    rmec_topic_publish(&first, a, 10U);
    if (overlap) { rmec_topic_publish(&other, b, 11U); }
    CHECK(rmec_topic_read(&first, &cursor, value, 12U, 4U) == RMEC_TOPIC_NEW);
    CHECK(value[2] == 3U && first.published_ms == 10U);
    CHECK(!overlap && !rmec_topic_find(table, 2U, 2U));

    other.storage = pool;
    CHECK(!rmec_topic_register(table, 2U, 2U, &other));
    other.storage = pool + 1;
    other.size = 5U;
    CHECK(!rmec_topic_register(table, 2U, 2U, &other));
    other.storage = first.storage;
    CHECK(!rmec_topic_register(table, 2U, 2U, &other));
    other.storage = pool + 5;
    other.size = 3U;
    CHECK(rmec_topic_register(table, 2U, 2U, &other));
    CHECK(rmec_topic_find(table, 2U, 2U) == &other);
    rmec_topic_publish(&other, b, 13U);
    rmec_subscription_t second = {0};
    CHECK(rmec_topic_read(&other, &second, value, 14U, 4U) == RMEC_TOPIC_NEW);
    CHECK(value[0] == 9U && value[2] == 7U);
    rmec_subscription_t late = {0};
    CHECK(rmec_topic_read(&first, &late, value, 13U, 4U) == RMEC_TOPIC_NEW);
    CHECK(value[0] == 1U && value[2] == 3U);
    CHECK(rmec_topic_read(&first, &cursor, value, 14U, 4U) == RMEC_TOPIC_STALE);
    return 0;
}

int main(void)
{
    const int failure = independent_payloads();
    if (failure) { return failure; }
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
