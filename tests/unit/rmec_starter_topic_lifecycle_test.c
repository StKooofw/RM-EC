#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rmec_application_runtime.h"
#include "rmec_common_services.h"
#include "rmec_system.h"
#include "rmec_task_registry.h"
#include "task.h"

extern const rmec_system_application_t rmec_application;
extern volatile struct {
    rmec_link_t state;
    uint32_t last_sample, samples, timeouts, recoveries;
    rmec_application_state_t application_state;
    rmec_application_safety_reason_t safety_reason;
    uint32_t safety_actions, application_errors;
    bool outputs_inhibited, output_permission_revoked;
    uint32_t applied_sample;
} rmec_second_app_observation;
extern rmec_task_registry_t rmec_second_app_tasks;

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "step %u line %d: %s\n", step, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

enum { SUBSCRIBER, PUBLISHER };
static const TickType_t first_sample = UINT32_MAX - 49U;
static TickType_t tick = UINT32_MAX - 150U;
static void (*entries[2])(void *);
static TaskHandle_t subscriber;
static unsigned int created, step;
static unsigned int fail_at = 2U;
static bool notification, locked, wrapped;
static jmp_buf finished, published;

BaseType_t xTaskGetSchedulerState(void) { return taskSCHEDULER_NOT_STARTED; }

TaskHandle_t xTaskCreateStatic(void (*entry)(void *), const char *name,
                              configSTACK_DEPTH_TYPE words, void *context,
                              UBaseType_t priority, StackType_t *stack, StaticTask_t *storage)
{
    CHECK(created < 2U && name && !context && words == 256U && stack && storage);
    CHECK(priority == 2U - created);
    if (created == fail_at) {
        return NULL;
    }
    entries[created++] = entry;
    if (created == 1U) {
        subscriber = storage;
    }
    return storage;
}

TickType_t xTaskGetTickCount(void)
{
    return tick;
}

UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t task)
{
    CHECK(!task);
    if (step == 11U) { tick += 101U; } /* Subscriber preempted before waiting. */
    return 128U;
}

void taskENTER_CRITICAL(void)
{
    CHECK(!locked);
    locked = true;
}

void taskEXIT_CRITICAL(void)
{
    CHECK(locked);
    locked = false;
}

BaseType_t xTaskNotify(TaskHandle_t task, uint32_t value, eNotifyAction action)
{
    CHECK(!locked && task == subscriber && value == 1U && action == eSetBits);
    notification = true;
    return pdTRUE;
}

TickType_t xTaskPeriodicDelay(TickType_t *release, TickType_t period)
{
    CHECK(!locked && *release == tick && period == 500U);
    longjmp(published, 1);
}

static void publish_once(TickType_t now)
{
    tick = now;
    if (setjmp(published) == 0) {
        entries[PUBLISHER](NULL);
        CHECK(false);
    }
}

static void check_observation(void)
{
    static const rmec_application_state_t states[] = {
        RMEC_APPLICATION_INITIALIZING, RMEC_APPLICATION_INITIALIZING,
        RMEC_APPLICATION_RUNNING, RMEC_APPLICATION_RUNNING,
        RMEC_APPLICATION_SAFE_STOP, RMEC_APPLICATION_SAFE_STOP,
        RMEC_APPLICATION_SAFE_STOP, RMEC_APPLICATION_RUNNING, RMEC_APPLICATION_SAFE_STOP,
        RMEC_APPLICATION_SAFE_STOP, RMEC_APPLICATION_RUNNING, RMEC_APPLICATION_RUNNING,
        RMEC_APPLICATION_SAFE_STOP,
    };
    static const uint32_t samples[] = {0U, 0U, 1U, 1U, 1U, 1U, 1U, 2U, 2U, 2U, 3U, 4U, 4U};
    static const uint32_t actions[] = {1U, 1U, 2U, 2U, 3U, 3U, 3U, 5U, 6U, 6U, 8U, 8U, 9U};
    static const uint32_t timeouts[] = {0U, 0U, 0U, 0U, 1U, 1U, 1U, 1U, 2U, 2U, 2U, 2U, 3U};
    const rmec_application_state_t state = states[step];
    const bool running = state == RMEC_APPLICATION_RUNNING;
    const rmec_link_t link = running ? RMEC_LINK_ONLINE :
        (state == RMEC_APPLICATION_SAFE_STOP ? RMEC_LINK_OFFLINE : RMEC_LINK_WAITING);
    const rmec_application_safety_reason_t reason = running ? RMEC_APPLICATION_SAFETY_NONE :
        (state == RMEC_APPLICATION_SAFE_STOP ? RMEC_APPLICATION_SAFETY_INPUT_STALE :
                                             RMEC_APPLICATION_SAFETY_STARTUP);
    const uint32_t last = step >= 11U ? first_sample + 750U :
        (step >= 10U ? first_sample + 700U :
         (step >= 7U ? first_sample + 500U : (step >= 2U ? first_sample : 0U)));
    CHECK(!locked && rmec_second_app_tasks.slots[SUBSCRIBER].stats.runs == step + wrapped);
    CHECK(rmec_second_app_observation.state == link);
    CHECK(rmec_second_app_observation.application_state == state);
    CHECK(rmec_second_app_observation.safety_reason == reason);
    CHECK(rmec_second_app_observation.samples == samples[step]);
    CHECK(rmec_second_app_observation.timeouts == timeouts[step]);
    CHECK(rmec_second_app_observation.recoveries == (step >= 10U ? 2U : (step >= 7U ? 1U : 0U)));
    CHECK(rmec_second_app_observation.safety_actions == actions[step]);
    CHECK(rmec_second_app_observation.application_errors == 0U);
    CHECK(rmec_second_app_observation.outputs_inhibited == !running);
    CHECK(rmec_second_app_observation.output_permission_revoked == !running);
    CHECK(rmec_second_app_observation.last_sample == last);
    CHECK(rmec_second_app_observation.applied_sample == (running ? last : 0U));
}

BaseType_t xTaskNotifyWait(uint32_t entry, uint32_t exit_bits, uint32_t *value, TickType_t wait)
{
    static const TickType_t offsets[] = {0U, 0U, 99U, 100U, 200U, 400U, 500U, 600U, 601U, 700U, 750U, 851U};
    CHECK(!locked && !entry && exit_bits == UINT32_MAX && !value);
    const TickType_t expected = step == 3U ? 1U : (step == 11U ? 0U : 100U);
    CHECK(wait == expected);
    check_observation();
    switch (step) {
    case 0: tick = first_sample - 1U; break;
    case 1: publish_once(first_sample); break;
    case 2:
    case 4: notification = true; break; /* Wakes do not refresh a Topic value. */
    case 5: publish_once(first_sample + 300U); break; /* Already stale when read. */
    case 6:
        /* The stale publication from step 5 must not revive after a full clock cycle. */
        if (!wrapped) {
            wrapped = true;
            tick = first_sample + 301U;
            return pdFALSE;
        }
        publish_once(first_sample + 500U);
        break;
    case 7: publish_once(first_sample + 600U); break; /* Replaces the value at expiry. */
    case 8: notification = true; break; /* The replacement cannot restore permission. */
    case 9: publish_once(first_sample + 700U); break;
    case 10: publish_once(first_sample + 750U); break; /* Timely updates keep permission. */
    case 12: longjmp(finished, 1);
    default: break;
    }
    if (step != 0U) {
        tick = first_sample + offsets[step];
    }
    ++step;
    const BaseType_t result = notification ? pdTRUE : pdFALSE;
    notification = false;
    return result;
}

int main(int argc, char **argv)
{
    if (argc == 2) {
        rmec_task_slot_t *slots = rmec_second_app_tasks.slots;
        const bool conflict = strcmp(argv[1], "conflict") == 0;
        if (conflict) {
            slots[PUBLISHER].occupied = true;
            slots[PUBLISHER].stats.runs = 7U;
        } else {
            CHECK(strcmp(argv[1], "subscriber") == 0 || strcmp(argv[1], "publisher") == 0);
            fail_at = strcmp(argv[1], "subscriber") == 0 ? SUBSCRIBER : PUBLISHER;
        }
        rmec_system_t system = {.state = RMEC_SYSTEM_READY};
        CHECK(rmec_system_create_application_task(&system, &rmec_application) ==
              (conflict ? RMEC_ERROR_BUSY : RMEC_ERROR_INTERNAL));
        CHECK(system.state == RMEC_SYSTEM_ERROR && !system.application_task_created);
        CHECK(rmec_system_start(&system) == RMEC_ERROR_NOT_INITIALIZED);
        CHECK(rmec_second_app_observation.application_state == RMEC_APPLICATION_FAULT);
        CHECK(rmec_second_app_observation.safety_reason == RMEC_APPLICATION_SAFETY_APPLICATION_FAULT);
        CHECK(rmec_second_app_observation.application_errors == 1U);
        CHECK(rmec_second_app_observation.safety_actions == 2U);
        CHECK(rmec_second_app_observation.outputs_inhibited);
        CHECK(rmec_second_app_observation.output_permission_revoked);
        CHECK(created == (conflict ? 0U : fail_at));
        CHECK(slots[SUBSCRIBER].occupied == (created == 1U));
        CHECK(slots[PUBLISHER].occupied == conflict);
        CHECK(slots[PUBLISHER].stats.runs == (conflict ? 7U : 0U));
        return EXIT_SUCCESS;
    }
    CHECK(rmec_application.create_task(NULL) == RMEC_OK && created == 2U);
    if (setjmp(finished) == 0) {
        entries[SUBSCRIBER](NULL);
        return EXIT_FAILURE;
    }
    CHECK(rmec_second_app_tasks.slots[PUBLISHER].stats.runs == 6U);
    return EXIT_SUCCESS;
}
