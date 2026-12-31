#include "FreeRTOS.h"
#include "task.h"

#include "rmec_application_runtime.h"
#include "rmec_application_tasks.h"
#include "rmec_system.h"

#if defined(STM32F407xx)
#include "board_c_io.h"
static rmec_pwm_t *const output = &board_c_blue_led_pwm;
#elif defined(STM32H723xx)
#include "dmmc02_pwm.h"
static rmec_pwm_t *const output = &dmmc02_buzzer_pwm;
#else
#error "Provide an application PWM binding for this board"
#endif

enum { STACK_WORDS = 256U, HOLD_MS = 500U };
rmec_task_registry_t rmec_starter_pwm_tasks;
static StaticTask_t task_storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t task_stack[STACK_WORDS];
static bool ready_to_enable;

volatile struct {
    uint32_t phase, operation_status, release_status, outputs_permitted;
} rmec_starter_pwm_observation;

static rmec_status_t set_inhibit(void *context, bool inhibited,
                                rmec_application_safety_reason_t reason)
{
    (void)reason;
    return rmec_pwm_set_enabled(context, !inhibited);
}

static bool recovery_ready(void *context)
{
    (void)context;
    return ready_to_enable;
}

static uint32_t now_ms(void)
{
    return (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
}

static void observe(const rmec_application_runtime_t *runtime, uint32_t phase)
{
    rmec_starter_pwm_observation.outputs_permitted =
        rmec_application_runtime_outputs_permitted(runtime);
    rmec_starter_pwm_observation.phase = phase;
    vTaskDelay(pdMS_TO_TICKS(HOLD_MS));
}

static rmec_status_t exercise_output(rmec_application_runtime_t *runtime,
                                      const rmec_application_runtime_binding_t *binding)
{
    rmec_status_t status = rmec_application_runtime_init(runtime, binding, now_ms());
    if (status != RMEC_OK) { return status; }
    status = rmec_application_runtime_ready(runtime, now_ms());
    if (status != RMEC_OK) { return status; }
    observe(runtime, 1U);

    ready_to_enable = true;
    status = rmec_application_runtime_start(runtime, now_ms());
    if (status != RMEC_OK) { return status; }
    observe(runtime, 2U);

    ready_to_enable = false;
    status = rmec_application_runtime_stop(runtime, RMEC_APPLICATION_SAFETY_OPERATOR_STOP,
                                           now_ms());
    if (status != RMEC_OK) { return status; }
    observe(runtime, 3U);

    ready_to_enable = true;
    status = rmec_application_runtime_recover(runtime, now_ms());
    if (status != RMEC_OK) { return status; }
    observe(runtime, 4U);

    status = rmec_application_runtime_start(runtime, now_ms());
    if (status != RMEC_OK) { return status; }
    observe(runtime, 5U);
    return rmec_application_runtime_stop(runtime, RMEC_APPLICATION_SAFETY_OPERATOR_STOP, now_ms());
}

static void run(void *context)
{
    (void)context;
    rmec_application_task_begin(&rmec_starter_pwm_tasks, 0U);
    rmec_application_runtime_t runtime = {0};
    const rmec_application_runtime_binding_t binding = {
        .set_output_inhibit = set_inhibit,
        .recovery_ready = recovery_ready,
        .context = output,
    };
    const rmec_pwm_config_t config = {.frequency_hz = 2000U, .duty_permyriad = 2000U};
    rmec_pwm_rate_t achieved;

    vTaskDelay(pdMS_TO_TICKS(1000U));
    rmec_status_t status = rmec_pwm_init(output, &config, &achieved);
    rmec_status_t released = RMEC_ERROR_NOT_INITIALIZED;
    if (status == RMEC_OK) {
        status = exercise_output(&runtime, &binding);
        released = rmec_pwm_deinit(output);
    } else if (status == RMEC_ERROR_HARDWARE) {
        released = rmec_pwm_deinit(output);
    }
    rmec_starter_pwm_observation.operation_status = status;
    rmec_starter_pwm_observation.release_status = released;
    rmec_starter_pwm_observation.outputs_permitted = 0U;
    rmec_application_task_end(&rmec_starter_pwm_tasks, 0U);
    rmec_starter_pwm_observation.phase = 6U;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000U));
    }
}

static rmec_status_t create_task(void *context)
{
    const rmec_application_task_t task = {
        .entry = run, .kind = RMEC_TASK_BACKGROUND,
        .contract = {.name = "PWM lifecycle", .stack_words = STACK_WORDS, .priority = 1U,
                     .budget_ms = 1000U + 5U * HOLD_MS},
        .stack = task_stack, .storage = &task_storage,
    };
    return rmec_application_tasks_create(&rmec_starter_pwm_tasks, &task, 1U, context);
}

const rmec_system_application_t rmec_application = {.create_task = create_task};
