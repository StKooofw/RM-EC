#include "rmec_topic_rtos.h"
#include "rmec_diagnostics.h"
#include "robot_diagnostics.h"
#ifdef STM32H723xx
#include "stm32h7xx_hal.h"
#else
#include "stm32f4xx_hal.h"
#endif

enum { CONSUMERS = 2, TASKS = 3, WORDS = 256, EXPIRY_MS = 40, TOPIC_ID = 1 };
static StaticTask_t tcbs[TASKS];
_Alignas(portBYTE_ALIGNMENT) static StackType_t stacks[TASKS][WORDS];
static TaskHandle_t consumers[CONSUMERS];
static uint32_t payload;
static rmec_topic_t topic = {.storage = &payload, .size = sizeof payload};
static rmec_topic_registration_t registration[1];
volatile struct {
    uint32_t first, recovered, timeout_ms, recovered_ms, timeout_status, errors, done;
} rmec_topic_board_results[CONSUMERS];

static void consume(void *argument)
{
    const unsigned int index = (unsigned int)(uintptr_t)argument;
    rmec_subscription_t cursor = {0};
    uint32_t value = 0;
    bool notified = rmec_topic_wait(pdMS_TO_TICKS(500));
    rmec_topic_result_t result = rmec_topic_read_locked(&topic, &cursor, &value, HAL_GetTick(), EXPIRY_MS);
    if (!notified || result != RMEC_TOPIC_NEW || value != 11U || cursor.sequence != 2U) {
        ++rmec_topic_board_results[index].errors;
    }
    rmec_topic_board_results[index].first = value;

    notified = rmec_topic_wait(pdMS_TO_TICKS(80));
    const uint32_t timeout = HAL_GetTick();
    result = rmec_topic_read_locked(&topic, &cursor, &value, timeout, EXPIRY_MS);
    rmec_topic_board_results[index].timeout_ms = timeout;
    rmec_topic_board_results[index].timeout_status = result;
    if (notified || result != RMEC_TOPIC_STALE || value != 11U || cursor.sequence != 2U) {
        ++rmec_topic_board_results[index].errors;
    }
    taskENTER_CRITICAL();
    (void)rmec_diag_event_write(RMEC_EVENT_TIMEOUT, timeout, index + 1U, rmec_robot_record_line, NULL);
    taskEXIT_CRITICAL();

    notified = rmec_topic_wait(pdMS_TO_TICKS(500));
    const uint32_t recovered = HAL_GetTick();
    result = rmec_topic_read_locked(&topic, &cursor, &value, recovered, EXPIRY_MS);
    if (!notified || result != RMEC_TOPIC_NEW || value != 29U || cursor.sequence != 3U) {
        ++rmec_topic_board_results[index].errors;
    }
    rmec_topic_board_results[index].recovered = value;
    rmec_topic_board_results[index].recovered_ms = recovered;
    taskENTER_CRITICAL();
    (void)rmec_diag_event_write(RMEC_EVENT_RECOVER, recovered, index + 1U, rmec_robot_record_line, NULL);
    taskEXIT_CRITICAL();
    rmec_topic_board_results[index].done = 1U;
    for (;;) { vTaskDelay(pdMS_TO_TICKS(1000)); }
}

static void publish(void *argument)
{
    (void)argument;
    vTaskDelay(pdMS_TO_TICKS(30));
    /* The publisher outranks both consumers, so each wakes to the latest value. */
    uint32_t value = 10;
    rmec_topic_publish_wake(&topic, &value, HAL_GetTick(), consumers, CONSUMERS);
    value = 11;
    rmec_topic_publish_wake(&topic, &value, HAL_GetTick(), consumers, CONSUMERS);
    vTaskDelay(pdMS_TO_TICKS(160));
    value = 29;
    rmec_topic_publish_wake(&topic, &value, HAL_GetTick(), consumers, CONSUMERS);
    for (;;) { vTaskDelay(pdMS_TO_TICKS(1000)); }
}

bool rmec_topic_board_create(void)
{
    if (!rmec_topic_register(registration, 1U, TOPIC_ID, &topic) ||
        rmec_topic_find(registration, 1U, TOPIC_ID) != &topic) {
        return false;
    }
    consumers[0] = xTaskCreateStatic(consume, "Topic A", WORDS, NULL, 2, stacks[0], &tcbs[0]);
    consumers[1] = xTaskCreateStatic(consume, "Topic B", WORDS, (void *)(uintptr_t)1, 1, stacks[1], &tcbs[1]);
    return consumers[0] && consumers[1] &&
           xTaskCreateStatic(publish, "Topic publisher", WORDS, NULL, 3, stacks[2], &tcbs[2]);
}
