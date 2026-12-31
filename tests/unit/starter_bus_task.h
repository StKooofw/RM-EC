#include <setjmp.h>

static jmp_buf task_finished;
static unsigned creations;
static void (*worker)(void *);
static bool locked;
static BaseType_t scheduler = taskSCHEDULER_NOT_STARTED;
BaseType_t xTaskGetSchedulerState(void) { return scheduler; }
void taskENTER_CRITICAL(void) { CHECK(!locked); locked = true; }
void taskEXIT_CRITICAL(void) { CHECK(locked); locked = false; }
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t task)
{
    CHECK(!locked && !task);
    return 96U;
}

TaskHandle_t xTaskCreateStatic(void (*entry)(void *), const char *name,
                              configSTACK_DEPTH_TYPE words, void *arg, UBaseType_t priority,
                              StackType_t *stack, StaticTask_t *storage)
{
    CHECK(entry && name && words == STACK_WORDS && priority == 1U && !arg);
    CHECK(stack == task_stack && storage == &task_storage);
    if (++creations == 1U) { return NULL; }
    worker = entry;
    return storage;
}

static void exercise_task(const rmec_task_registry_t *tasks, rmec_task_kind_t kind, unsigned runs)
{
    CHECK(rmec_application.create_task(NULL) == RMEC_ERROR_INTERNAL);
    CHECK(!worker && !tasks->slots[0].occupied);
    CHECK(rmec_application.create_task(NULL) == RMEC_OK && worker);
    CHECK(rmec_application.create_task(NULL) == RMEC_ERROR_BUSY);
    CHECK(creations == 2U);
    scheduler = taskSCHEDULER_RUNNING;
    if (setjmp(task_finished) == 0) { worker(NULL); CHECK(false); }
    rmec_task_slot_t slot;
    CHECK(rmec_application_task_snapshot(tasks, 0U, &slot));
    CHECK(!slot.running && slot.kind == kind && slot.stats.runs == runs);
    CHECK(slot.stats.stack_free_words == 96U);
    CHECK(rmec_application.create_task(NULL) == RMEC_ERROR_NOT_SUPPORTED && creations == 2U);
}
