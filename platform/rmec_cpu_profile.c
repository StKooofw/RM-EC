#include <stdbool.h>
#include "FreeRTOS.h"
#include "task.h"
#ifdef STM32F407xx
#include "stm32f4xx_hal.h"
#else
#include "stm32h7xx_hal.h"
#endif
#include "rmec_cpu_window.h"

/* The scheduler owns the full task registry, including its own Idle task. */
enum { RMEC_PROFILE_CAPACITY = 16 };
static TaskStatus_t tasks[RMEC_PROFILE_CAPACITY];
static uint32_t usage_buffer[RMEC_PROFILE_CAPACITY];
static uint32_t last_cycle, last_capture_ms;
static uint64_t cycle_total, previous_total;
static bool have_previous;
volatile struct {
    uint32_t generation, count, capture_ms;
    uint64_t window_cycles;
    struct {
        uint32_t id, priority, stack_free_words, permille;
        uint64_t total_cycles;
        char name[configMAX_TASK_NAME_LEN];
    } rows[RMEC_PROFILE_CAPACITY];
} rmec_cpu_profile;

void rmec_infra_runtime_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
#ifndef STM32F407xx
    DWT->LAR = 0xc5acce55U;
#endif
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    last_cycle = 0;
    cycle_total = 0;
}

uint64_t rmec_infra_runtime_now(void)
{
    const uint32_t cycle = DWT->CYCCNT;
    cycle_total += cycle - last_cycle;
    last_cycle = cycle;
    return cycle_total;
}

void rmec_cpu_profile_poll(uint32_t now)
{
    if (now - last_capture_ms < 1000U) { return; }
    last_capture_ms = now;
    uint64_t total;
    const UBaseType_t count = uxTaskGetSystemState(tasks, RMEC_PROFILE_CAPACITY, &total);
    const uint64_t window = count && have_previous ? total - previous_total : 0;
    unsigned int index = 0;
    ++rmec_cpu_profile.generation;
    for (unsigned int i = 0; i < count; ++i) {
        uint32_t usage = UINT32_MAX;
        for (unsigned int j = 0; window && j < rmec_cpu_profile.count; ++j) {
            if (tasks[i].xTaskNumber == rmec_cpu_profile.rows[j].id) {
                usage = rmec_cpu_permille(tasks[i].ulRunTimeCounter,
                    rmec_cpu_profile.rows[j].total_cycles, window);
                break;
            }
        }
        /* Keep previous rows intact until every delta has been computed. */
        usage_buffer[i] = usage;
    }
    for (; index < count; ++index) {
        rmec_cpu_profile.rows[index].id = tasks[index].xTaskNumber;
        rmec_cpu_profile.rows[index].priority = tasks[index].uxCurrentPriority;
        rmec_cpu_profile.rows[index].stack_free_words = tasks[index].usStackHighWaterMark;
        rmec_cpu_profile.rows[index].permille = usage_buffer[index];
        rmec_cpu_profile.rows[index].total_cycles = tasks[index].ulRunTimeCounter;
        const char *name = tasks[index].pcTaskName;
        for (unsigned int i = 0; i < configMAX_TASK_NAME_LEN; ++i) {
            const char letter = *name;
            rmec_cpu_profile.rows[index].name[i] = letter;
            if (letter) { ++name; }
        }
    }
    rmec_cpu_profile.count = count;
    rmec_cpu_profile.capture_ms = now;
    rmec_cpu_profile.window_cycles = window;
    have_previous = count != 0;
    if (count) { previous_total = total; }
    ++rmec_cpu_profile.generation;
}
