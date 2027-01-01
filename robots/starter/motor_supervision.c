#include "rmec_application_tasks.h"
#include "rmec_motor_supervision.h"
#include "rmec_system.h"

enum { STACK_WORDS = 256U, TIMEOUT_MS = 50U, OWNER = 1U, DEVICE = 1U };
rmec_task_registry_t rmec_starter_supervision_tasks;
static StaticTask_t task_storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t task_stack[STACK_WORDS];
static rmec_motor_supervision_t service;

volatile struct {
    rmec_status_t status, stale_status;
    rmec_motor_supervision_snapshot_t offline, recovered;
    bool done;
} rmec_supervision_example;

static rmec_status_t exercise_feedback(uint32_t start)
{
    bool changed;
    if (rmec_motor_supervision_note_feedback(&service, OWNER, DEVICE, start, start, &changed) !=
            RMEC_OK || !changed) {
        return RMEC_ERROR_INTERNAL;
    }

    vTaskDelay(pdMS_TO_TICKS(TIMEOUT_MS + 1U));
    const uint32_t now = xTaskGetTickCount();
    uint32_t mask;
    rmec_motor_supervision_snapshot_t snapshot;
    if (rmec_motor_supervision_poll(&service, OWNER, now, false, &mask) != RMEC_OK || mask != 1U ||
        rmec_motor_supervision_snapshot(&service, OWNER, DEVICE, &snapshot) != RMEC_OK ||
        snapshot.reason != RMEC_MOTOR_SUPERVISION_FEEDBACK_TIMEOUT) {
        return RMEC_ERROR_INTERNAL;
    }
    rmec_supervision_example.offline = snapshot;

    /* A delayed sample taken exactly at the timeout cannot restore freshness. */
    rmec_supervision_example.stale_status = rmec_motor_supervision_note_feedback(
        &service, OWNER, DEVICE, start + TIMEOUT_MS, now, &changed);
    if (rmec_supervision_example.stale_status != RMEC_ERROR_TIMEOUT ||
        rmec_motor_supervision_note_feedback(&service, OWNER, DEVICE, now, now, &changed) != RMEC_OK ||
        !changed || rmec_motor_supervision_snapshot(&service, OWNER, DEVICE, &snapshot) != RMEC_OK ||
        snapshot.state != RMEC_MOTOR_SUPERVISION_ONLINE) {
        return RMEC_ERROR_INTERNAL;
    }
    rmec_supervision_example.recovered = snapshot;
    return RMEC_OK;
}

static void run(void *context)
{
    (void)context;
    const rmec_motor_supervision_config_t device = {
        .owner_key = OWNER, .device_key = DEVICE, .feedback_timeout_ms = TIMEOUT_MS,
    };
    rmec_application_task_begin(&rmec_starter_supervision_tasks, 0U);
    const uint32_t start = xTaskGetTickCount();
    rmec_status_t status = rmec_motor_supervision_init(&service, &device, 1U, start);
    if (status == RMEC_OK) {
        status = exercise_feedback(start);
        const rmec_status_t released = rmec_motor_supervision_deinit(&service);
        if (status == RMEC_OK) { status = released; }
    }
    rmec_supervision_example.status = status;
    rmec_application_task_end(&rmec_starter_supervision_tasks, 0U);
    rmec_supervision_example.done = true;
    for (;;) { vTaskDelay(pdMS_TO_TICKS(1000U)); }
}

static rmec_status_t create_task(void *context)
{
    const rmec_application_task_t task = {
        .entry = run, .kind = RMEC_TASK_BACKGROUND,
        .contract = {.name = "Feedback guard", .stack_words = STACK_WORDS, .priority = 1U,
                     .budget_ms = 100U},
        .stack = task_stack, .storage = &task_storage,
    };
    return rmec_application_tasks_create(&rmec_starter_supervision_tasks, &task, 1U, context);
}

const rmec_system_application_t rmec_application = {.create_task = create_task};
