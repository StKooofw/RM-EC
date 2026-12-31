#include "FreeRTOS.h"
#include "task.h"

#include "rmec_application_tasks.h"
#include "rmec_system.h"

#if defined(STM32F407xx)
#include "board_c_i2c.h"
static rmec_i2c_t *const bus = &board_c_i2c3;
static const rmec_i2c_config_t config = {.scl_hz = 400000U};
#elif defined(STM32H723xx)
#include "dmmc02_i2c.h"
static rmec_i2c_t *const bus = &dmmc02_i2c1;
static const rmec_i2c_config_t config = {.scl_hz = 100000U};
#else
#error "Provide an application I2C binding for this board"
#endif

enum { STACK_WORDS = 256U };
rmec_task_registry_t rmec_starter_i2c_tasks;
static StaticTask_t task_storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t task_stack[STACK_WORDS];

volatile rmec_status_t rmec_starter_i2c_init_status = RMEC_ERROR_NOT_INITIALIZED;
volatile rmec_status_t rmec_starter_i2c_deinit_status = RMEC_ERROR_NOT_INITIALIZED;
volatile bool rmec_starter_i2c_done;

static void run(void *context)
{
    (void)context;
    rmec_application_task_begin(&rmec_starter_i2c_tasks, 0U);
    const rmec_status_t status = rmec_i2c_init(bus, &config);
    rmec_starter_i2c_init_status = status;
    if (status == RMEC_OK) {
        rmec_starter_i2c_deinit_status = rmec_i2c_deinit(bus);
    }
    rmec_application_task_end(&rmec_starter_i2c_tasks, 0U);
    rmec_starter_i2c_done = true;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000U));
    }
}

rmec_status_t rmec_i2c_starter_create_task(void *context)
{
    const rmec_application_task_t task = {
        .entry = run, .kind = RMEC_TASK_BACKGROUND,
        .contract = {.name = "I2C lifecycle", .stack_words = STACK_WORDS, .priority = 1U,
                     .budget_ms = 1000U},
        .stack = task_stack, .storage = &task_storage,
    };
    return rmec_application_tasks_create(&rmec_starter_i2c_tasks, &task, 1U, context);
}
