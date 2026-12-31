#include "FreeRTOS.h"
#include "task.h"

#include "rmec_can_instance.h"
#include "rmec_application_tasks.h"
#include "rmec_system.h"

#if defined(STM32F407xx)
#include "board_c_can.h"
static const rmec_can_binding_t *const can1 = &rmec_board_c_can1_binding;
#elif defined(STM32H723xx)
#include "dmmc02_can.h"
static const rmec_can_binding_t *const can1 = &rmec_dmmc02_can1_binding;
#else
#error "Provide an application CAN binding for this board"
#endif

enum { STACK_WORDS = 256U };
rmec_task_registry_t rmec_starter_can_tasks;
static StaticTask_t task_storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t task_stack[STACK_WORDS];
static rmec_can_instance_t instance;

volatile struct {
    rmec_status_t init_status, start_status, diagnostics_status, stop_status, deinit_status;
    rmec_can_state_t running_state;
    bool done;
} rmec_starter_can_observation = {
    .init_status = RMEC_ERROR_NOT_INITIALIZED,
    .start_status = RMEC_ERROR_NOT_INITIALIZED,
    .diagnostics_status = RMEC_ERROR_NOT_INITIALIZED,
    .stop_status = RMEC_ERROR_NOT_INITIALIZED,
    .deinit_status = RMEC_ERROR_NOT_INITIALIZED,
};

static void run(void *context)
{
    (void)context;
    rmec_application_task_begin(&rmec_starter_can_tasks, 0U);
    const rmec_can_config_t config = {.mode = RMEC_CAN_SILENT};
    const rmec_status_t initialized = rmec_can_instance_init(&instance, can1);
    rmec_starter_can_observation.init_status = initialized;
    if (initialized == RMEC_OK) {
        const rmec_status_t started = rmec_can_instance_start(&instance, &config);
        rmec_starter_can_observation.start_status = started;
        if (started == RMEC_OK) {
            rmec_can_diagnostics_t diagnostics = {0};
            rmec_starter_can_observation.diagnostics_status =
                rmec_can_instance_diagnostics(&instance, &diagnostics);
            rmec_starter_can_observation.running_state = diagnostics.state;
        }
        const rmec_status_t stopped = rmec_can_instance_stop(&instance);
        rmec_starter_can_observation.stop_status = stopped;
        if (stopped == RMEC_OK) {
            rmec_starter_can_observation.deinit_status = rmec_can_instance_deinit(&instance);
        }
    }
    rmec_application_task_end(&rmec_starter_can_tasks, 0U);
    rmec_starter_can_observation.done = true;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000U));
    }
}

static rmec_status_t create_task(void *context)
{
    const rmec_application_task_t task = {
        .entry = run, .kind = RMEC_TASK_BACKGROUND,
        .contract = {.name = "CAN lifecycle", .stack_words = STACK_WORDS, .priority = 1U,
                     .budget_ms = 1000U},
        .stack = task_stack, .storage = &task_storage,
    };
    return rmec_application_tasks_create(&rmec_starter_can_tasks, &task, 1U, context);
}

const rmec_system_application_t rmec_application = {.create_task = create_task};
