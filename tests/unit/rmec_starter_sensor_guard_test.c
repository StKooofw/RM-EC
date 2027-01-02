#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>

#include "rmec_pwm.h"
#include "rmec_adc.h"
#include "rmec_system.h"
#include "rmec_pwm_backend.h"
#include "task.h"

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "step %u line %d: %s\n", step, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

#include "../../robots/starter/sensor_guard.c"

static BaseType_t scheduler = taskSCHEDULER_NOT_STARTED;
BaseType_t xTaskGetSchedulerState(void) { return scheduler; }

static TickType_t tick, read_started;
static bool delayed, pwm_busy, pwm_failed, parked, stop_during_read;
static unsigned int adc_starts;
static unsigned int step, created, lock_entries;
static unsigned int fail_at = 2U;
static bool start_failed, release_failed, enabled, locked, failed, inhibited, released;
static jmp_buf producer_yield, complete;
static void (*tasks[2])(void *);
static TaskHandle_t expected_consumer;
static rmec_pwm_t indicator;
rmec_pwm_t *const rmec_board_pwm_indicator = &indicator;

static rmec_status_t adc_start(void)
{
    ++adc_starts;
    CHECK(!parked);
    return start_failed ? RMEC_ERROR_HARDWARE : RMEC_OK;
}
static rmec_status_t adc_read(unsigned int channel, uint16_t *raw)
{
    CHECK(!start_failed && channel == 0U);
    read_started = tick;
    if (stop_during_read) {
        CHECK(!supervisor_stopped);
        supervisor_stopped = true;
    }
    static bool dropped;
    if (step == 15U || step == 17U || (step == 20U && !dropped)) {
        dropped = step == 20U;
        return RMEC_ERROR_TIMEOUT;
    }
    *raw = 1234U;
    if (delayed && (step == 1U || step == 5U || step == 6U)) {
        /* The conversion is complete, but the producer is preempted before return. */
        tick += 125U;
    }
    return RMEC_OK;
}
const rmec_adc_port_t rmec_board_adc = {adc_start, adc_read, 12U, 1U};

rmec_status_t rmec_pwm_init(rmec_pwm_t *pwm, const rmec_pwm_config_t *config, rmec_pwm_rate_t *rate)
{
    CHECK(pwm == &indicator && config->frequency_hz == 2000U && rate != NULL);
    if (pwm_busy) { return RMEC_ERROR_BUSY; }
    if (pwm_failed) { return RMEC_ERROR_HARDWARE; }
    return RMEC_OK;
}

rmec_status_t rmec_pwm_set_enabled(rmec_pwm_t *pwm, bool value)
{
    CHECK(pwm == &indicator && !locked);
    if (start_failed) {
        CHECK(!value);
        inhibited = true;
    }
    if (value && step == 23U) {
        CHECK(enabled);
        failed = true;
        return RMEC_ERROR_HARDWARE;
    }
    if (failed) {
        CHECK(!value);
        inhibited = true;
    }
    enabled = value;
    return RMEC_OK;
}

rmec_status_t rmec_pwm_deinit(rmec_pwm_t *pwm)
{
    CHECK(pwm == &indicator && !pwm_busy && (inhibited || pwm_failed) && !enabled);
    released = !release_failed;
    return released ? RMEC_OK : RMEC_ERROR_HARDWARE;
}

TaskHandle_t xTaskCreateStatic(void (*entry)(void *), const char *name,
                              configSTACK_DEPTH_TYPE words, void *context,
                              UBaseType_t priority, StackType_t *stack, StaticTask_t *storage)
{
    CHECK(created < 2U && priority == 2U - created && name && words && !context && stack && storage);
    if (created == fail_at) { return NULL; }
    tasks[created++] = entry;
    if (created == 1U) { expected_consumer = storage; }
    return storage;
}

TickType_t xTaskGetTickCount(void) { return tick; }
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t task)
{
    CHECK(task == NULL && !locked);
    return 96U;
}
void vTaskDelay(TickType_t ticks)
{
    CHECK(ticks == 1000U && !locked);
    if (start_failed && !released && step == 1U) {
        ++step;
        longjmp(producer_yield, 1);
    }
    CHECK(released || release_failed || pwm_busy || stop_during_read);
    longjmp(complete, 1);
}
void taskENTER_CRITICAL(void) { CHECK(!locked); ++lock_entries; locked = true; }
void taskEXIT_CRITICAL(void) { CHECK(locked); locked = false; }

BaseType_t xTaskNotify(TaskHandle_t task, uint32_t value, eNotifyAction action)
{
    CHECK(!stop_during_read);
    rmec_task_slot_t active;
    CHECK(rmec_application_task_snapshot(&rmec_sensor_guard_tasks, PRODUCER, &active));
    CHECK(active.running && active.stats.runs == rmec_sensor_guard_tasks.slots[PRODUCER].stats.runs);
    CHECK(!locked && task == expected_consumer && value == 1U && action == eSetBits);
    return pdTRUE;
}

TickType_t xTaskPeriodicDelay(TickType_t *release, TickType_t interval)
{
    CHECK(!locked && *release == (delayed ? read_started : tick) && interval == 25U);
    if (!stop_during_read) { longjmp(producer_yield, 1); }
    return 0U;
}

BaseType_t xTaskNotifyWait(uint32_t entry, uint32_t exit_bits, uint32_t *value, TickType_t wait)
{
    if (start_failed) {
        CHECK(step == 0U && !enabled);
        ++step;
        rmec_sensor_guard_enable = 1U;
        rmec_sensor_guard_pause = 1U;
        if (setjmp(producer_yield) == 0) {
            tasks[1](NULL);
            CHECK(false);
        }
        tick += 150U;
        return pdFALSE;
    }
    if (delayed) {
        CHECK(!locked && step <= 8U);
        CHECK(enabled == (step == 4U || step == 8U));
        if (step == 2U) {
            CHECK(rmec_sensor_guard_observation.samples == 0U);
        }
        if (step == 5U || step == 6U) {
            CHECK(rmec_sensor_guard_observation.state == RMEC_APPLICATION_SAFE_STOP);
            CHECK(rmec_sensor_guard_observation.recoveries == 0U);
        }
        if (step == 7U) {
            CHECK(rmec_sensor_guard_observation.state == RMEC_APPLICATION_READY);
            CHECK(rmec_sensor_guard_observation.recoveries == 1U);
        }
        if (step == 8U) { longjmp(complete, 1); }
        rmec_sensor_guard_enable = 1U;
        tick += 25U;
        ++step;
        if (step == 2U) {
            /* No new conversion for one full clock cycle after the rejected read. */
            tick = read_started + 1U;
            return pdFALSE;
        }
        if (setjmp(producer_yield) == 0) {
            tasks[1](NULL);
            CHECK(false);
        }
        return pdTRUE;
    }
    static const bool expected[] = {false, false, false, false, false, true, false, false, true, true,
                                    false, false, false, false, true, false, false, false, false, true,
                                    false, false, true};
    static const uint32_t offsets[] = {0U, 125U, 126U, 150U, 175U, 300U, 325U, 350U, 470U, 475U,
                                       500U, 525U, 550U, 575U, 600U, 625U, 650U, 675U, 700U,
                                       725U, 750U, 775U, 800U};
    CHECK(!locked && entry == 0U && exit_bits == UINT32_MAX && !value && wait == (step == 9U ? 5U : 25U));
    CHECK(step < 23U && enabled == expected[step]);
    if (step >= 1U) {
        CHECK(rmec_sensor_guard_enable == 0U);
    }
    /* Fail a conversion while running (14), while ready with an enable request
     * (16), and just before a coalesced good publication (19). At 22 fail PWM. */
    /* Step 1 replaces an expired value across rollover while READY. Step 2
     * checks that the rejected request cannot enable on the next wake.
     * Step 3 delivers recovery data and a request together. Step 5 replaces
     * an expired value while RUNNING. */
    tick = UINT32_MAX - 49U + offsets[step];
    /* Step 0 requests enable before the first publication. After recovery, a request during a short pause must be discarded
     * even though the last sample has not yet reached the stale deadline. */
    rmec_sensor_guard_pause = step == 11U;
    rmec_sensor_guard_enable = step != 2U && step != 12U && step != 14U && step != 22U;
    ++step;
    if (step == 3U || step == 9U || step == 10U) { return pdFALSE; }
    if (step == 20U && setjmp(producer_yield) == 0) {
        tasks[1](NULL);
        CHECK(false);
    }
    if (setjmp(producer_yield) == 0) {
        tasks[1](NULL);
        CHECK(false);
    }
    return pdTRUE;
}

int main(int argc, char **argv)
{
    if (argc == 2 && argv[1][0] == 'g') {
        rmec_task_registry_t registry = {0};
        rmec_application_task_t group[2] = {
            {.entry = supervise, .kind = RMEC_TASK_EVENT,
             .contract = {.name = "RX", .stack_words = STACK_WORDS, .priority = 2U, .budget_ms = 1U},
             .stack = consumer_stack, .storage = &consumer_tcb, .handle = &consumer},
            {.entry = publish, .kind = RMEC_TASK_PERIODIC,
             .contract = {.name = "TX", .stack_words = STACK_WORDS, .priority = 1U,
                          .period_ms = PERIOD_MS, .budget_ms = 1U},
             .stack = producer_stack, .storage = &consumer_tcb},
        };
        CHECK(rmec_application_tasks_create(&registry, group, 2U, NULL) == RMEC_ERROR_INVALID_PARAM);
        CHECK(!created && !registry.slots[0].occupied && !registry.slots[1].occupied);
        group[1].storage = &producer_tcb;
        group[1].stack = consumer_stack;
        CHECK(rmec_application_tasks_create(&registry, group, 2U, NULL) == RMEC_ERROR_INVALID_PARAM);
        static StackType_t pool[2U * STACK_WORDS];
        group[0].stack = pool;
        group[1].stack = pool + STACK_WORDS - 1U;
        CHECK(rmec_application_tasks_create(&registry, group, 2U, NULL) == RMEC_ERROR_INVALID_PARAM);
        group[0].stack = pool + STACK_WORDS - 1U;
        group[1].stack = pool;
        CHECK(rmec_application_tasks_create(&registry, group, 2U, NULL) == RMEC_ERROR_INVALID_PARAM);
        CHECK(!created && !consumer && !registry.slots[0].occupied && !registry.slots[1].occupied);
        group[0].stack = pool + STACK_WORDS;
        group[1].handle = &consumer;
        CHECK(rmec_application_tasks_create(&registry, group, 2U, NULL) == RMEC_ERROR_INVALID_PARAM);
        group[1].handle = NULL;
        group[1].contract.priority = configMAX_PRIORITIES;
        CHECK(rmec_application_tasks_create(&registry, group, 2U, NULL) == RMEC_ERROR_INVALID_PARAM);
        group[1].contract.priority = 1U;
        group[1].contract.stack_words = 1U;
        CHECK(rmec_application_tasks_create(&registry, group, 2U, NULL) == RMEC_ERROR_INVALID_PARAM);
        CHECK(!created && !consumer && !registry.slots[0].occupied && !registry.slots[1].occupied);
        group[1].contract.stack_words = configMINIMAL_STACK_SIZE;
        scheduler = taskSCHEDULER_RUNNING;
        CHECK(rmec_application_tasks_create(&registry, group, 2U, NULL) == RMEC_ERROR_NOT_SUPPORTED);
        CHECK(!created && !consumer && !registry.slots[0].occupied && !registry.slots[1].occupied);
        scheduler = taskSCHEDULER_SUSPENDED;
        CHECK(rmec_application_tasks_create(&registry, group, 2U, NULL) == RMEC_ERROR_NOT_SUPPORTED);
        CHECK(!created && !consumer && !registry.slots[0].occupied && !registry.slots[1].occupied);
        scheduler = taskSCHEDULER_NOT_STARTED;
        CHECK(!created && !consumer);
        CHECK(rmec_application_tasks_create(&registry, group, 2U, NULL) == RMEC_OK);
        CHECK(created == 2U && consumer == &consumer_tcb);
        CHECK(rmec_application_tasks_create(&registry, group, 2U, NULL) == RMEC_ERROR_BUSY);
        CHECK(created == 2U && registry.slots[0].occupied && registry.slots[1].occupied);
        return EXIT_SUCCESS;
    }
    if (argc == 2 && argv[1][0] == 'p') {
        fail_at = 1U;
        CHECK(rmec_application.create_task(NULL) == RMEC_ERROR_INTERNAL && created == 1U);
        fail_at = 2U;
        CHECK(rmec_application.create_task(NULL) == RMEC_ERROR_BUSY && created == 1U);
        return EXIT_SUCCESS;
    }
    if (argc == 2 && argv[1][0] == 'i') {
        stop_during_read = true;
        CHECK(rmec_application.create_task(NULL) == RMEC_OK && created == 2U);
        if (setjmp(complete) == 0) {
            tasks[1](NULL);
            return EXIT_FAILURE;
        }
        CHECK(adc_starts == 1U && !topic.sequence);
        CHECK(rmec_sensor_guard_tasks.slots[PRODUCER].stats.runs == 1U);
        CHECK(!rmec_sensor_guard_tasks.slots[PRODUCER].running);
        return EXIT_SUCCESS;
    }
    delayed = argc > 1 && argv[1][0] == 'd';
    if (delayed) { tick = UINT32_MAX - 50U; }
    pwm_busy = argc > 1 && argv[1][0] == 'b';
    pwm_failed = argc > 1 && argv[1][0] == 'h';
    start_failed = argc > 1 && !delayed && !pwm_busy && !pwm_failed;
    release_failed = argc > 2;
    CHECK(rmec_application.create_task(NULL) == RMEC_OK && created == 2U);
    if (setjmp(complete) == 0) {
        tasks[0](NULL);
        return EXIT_FAILURE;
    }
    if (!delayed) {
        const unsigned int before = adc_starts;
        parked = true;
        if (setjmp(complete) == 0) {
            tasks[1](NULL);
            return EXIT_FAILURE;
        }
        CHECK(adc_starts == before);
    }
    if (pwm_busy || pwm_failed) {
        CHECK(adc_starts == 0U && !enabled && released == pwm_failed);
        CHECK(rmec_sensor_guard_observation.adc_start_status == RMEC_ERROR_NOT_INITIALIZED);
        CHECK(rmec_sensor_guard_observation.pwm_status ==
              (pwm_busy ? RMEC_ERROR_BUSY : RMEC_ERROR_HARDWARE));
        CHECK(rmec_sensor_guard_observation.pwm_release_status ==
              (pwm_busy ? RMEC_ERROR_NOT_INITIALIZED : RMEC_OK));
        return EXIT_SUCCESS;
    }
    const rmec_task_slot_t *supervisor = &rmec_sensor_guard_tasks.slots[0];
    const rmec_task_slot_t *producer = &rmec_sensor_guard_tasks.slots[1];
    CHECK(!supervisor->running && !producer->running);
    CHECK(rmec_sensor_guard_observation.producer_runs == producer->stats.runs);
    CHECK(rmec_sensor_guard_observation.producer_overruns == producer->stats.overruns);
    rmec_task_slot_t copy = {0};
    const unsigned int before = lock_entries;
    CHECK(rmec_application_task_snapshot(&rmec_sensor_guard_tasks, SUPERVISOR, &copy));
    CHECK(lock_entries == before + 1U && !locked);
    CHECK(!rmec_application_task_snapshot(&rmec_sensor_guard_tasks, 2U, &copy));
    CHECK(!rmec_application_task_snapshot(&rmec_sensor_guard_tasks, RMEC_TASK_CAPACITY, &copy));
    CHECK(!rmec_application_task_snapshot(NULL, 0U, &copy));
    CHECK(!rmec_application_task_snapshot(&rmec_sensor_guard_tasks, 0U, NULL));
    CHECK(!locked && copy.stats.runs == supervisor->stats.runs);
    CHECK(supervisor->stats.runs == (start_failed ? 1U : step));
    CHECK(supervisor->stats.max_execution_ms == 0U && supervisor->stats.stack_free_words == 96U);
    CHECK(producer->stats.runs == (start_failed ? 0U : delayed ? 7U : 21U));
    if (!start_failed) { CHECK(producer->stats.stack_free_words == 96U); }
    if (delayed) {
        CHECK(step == 8U);
        CHECK(producer->stats.max_execution_ms == 125U && producer->stats.overruns == 3U);
        CHECK(producer->stats.elapsed_execution_ms == 375U);
        return EXIT_SUCCESS;
    }
    if (start_failed) {
        CHECK(released == !release_failed && !enabled && !rmec_sensor_guard_enable);
        CHECK(rmec_sensor_guard_observation.pwm_status == RMEC_OK);
        CHECK(rmec_sensor_guard_observation.state == RMEC_APPLICATION_FAULT);
        CHECK(!rmec_sensor_guard_observation.permitted && !rmec_sensor_guard_observation.samples);
        CHECK(rmec_sensor_guard_observation.adc_start_status == RMEC_ERROR_HARDWARE);
        CHECK(rmec_sensor_guard_observation.adc_read_status == RMEC_ERROR_NOT_INITIALIZED);
    }
    CHECK(rmec_sensor_guard_observation.pwm_release_status ==
          (release_failed ? RMEC_ERROR_HARDWARE : RMEC_OK));
    return EXIT_SUCCESS;
}
