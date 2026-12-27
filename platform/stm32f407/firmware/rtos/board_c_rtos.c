#include "FreeRTOS.h"
#include "task.h"

#include <stddef.h>

#include "stm32f4xx_hal.h"

#include "board_c_rtos.h"

typedef struct {
    uint32_t ready, running, failure;
    uint32_t idle, heartbeat, rtos_tick, hal_tick;
    uint32_t suspend_hal_delta, suspend_rtos_delta, resume_hal_delta;
    uint32_t task_record_ok, isr_record_status, arm_isr_delay;
    uint32_t fpu_pass[2], stack_words[2], idle_stack_words;
} board_c_rtos_result_t;

enum { RUNTIME_PRIORITY = 2U };

volatile board_c_rtos_result_t board_c_rtos_result;
static rmec_system_t *runtime_system;
static bool diagnostic_task_created;
static volatile bool probe_isr;
static StaticTask_t task_storage[2], idle_storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t stacks[2][256], idle_stack[configMINIMAL_STACK_SIZE];

bool board_c_fpu_check(unsigned int task);
#ifdef RMEC_BOARD_C_SENSOR_DIAGNOSTIC
bool board_c_create_sensor_task(void);
#endif
#if defined(RMEC_BMI088_EXAMPLE) && !defined(RMEC_SYSTEM_CORE_ISOLATED_BMI088) && !defined(RMEC_WHEELED_ROBOT)
bool rmec_bmi088_example_create_task(void);
#endif

_Noreturn void board_c_rtos_fail(unsigned int reason)
{
    __disable_irq();
    board_c_rtos_result.failure = reason;
    for (;;) {
        __NOP();
    }
}

void board_c_rtos_delay(uint32_t ms)
{
    if (ms == 0U) {
        return;
    }
    if (__get_IPSR() != 0U || __get_PRIMASK() != 0U || __get_BASEPRI() != 0U ||
        __get_FAULTMASK() != 0U || ms == UINT32_MAX) {
        board_c_rtos_fail(2U);
    }
    if (xTaskGetSchedulerState() == taskSCHEDULER_NOT_STARTED) {
        HAL_Delay(ms);
    } else if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) {
        vTaskDelay(ms + 1U);
    } else {
        board_c_rtos_fail(2U);
    }
}

void vApplicationGetIdleTaskMemory(StaticTask_t **tcb, StackType_t **stack,
                                   configSTACK_DEPTH_TYPE *words)
{
    *tcb = &idle_storage;
    *stack = idle_stack;
    *words = configMINIMAL_STACK_SIZE;
}

void vApplicationIdleHook(void)
{
    ++board_c_rtos_result.idle;
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    (void)name;
    board_c_rtos_fail(3U);
}

void board_c_rtos_tick_probe(void)
{
    if (probe_isr) {
        const rmec_error_record_t record = { .code = RMEC_ERROR_INTERNAL };
        board_c_rtos_result.isr_record_status = rmec_error_record(&runtime_system->errors, &record);
        probe_isr = false;
    }
    /* Optional destructive-to-runtime diagnostic, armed explicitly over SWD. */
    if (board_c_rtos_result.arm_isr_delay == 0x49535244U) {
        rmec_delay_ms(&board_c_platform_time, 1U);
    }
}

static void runtime_contract(void)
{
    const rmec_error_record_t record = {
        .code = RMEC_ERROR_BUSY, .module = RMEC_MODULE_SYSTEM,
        .severity = RMEC_SEVERITY_INFO, .timestamp_valid = true,
        .timestamp_ms = HAL_GetTick(),
    };
    rmec_error_record_t observed;
    probe_isr = true;
    NVIC_SetPendingIRQ(TIM7_IRQn);
    board_c_rtos_result.task_record_ok =
        rmec_error_record(&runtime_system->errors, &record) == RMEC_OK &&
        rmec_error_read(&runtime_system->errors, &observed) == RMEC_OK &&
        observed.code == record.code && observed.timestamp_ms == record.timestamp_ms &&
        rmec_error_clear(&runtime_system->errors) == RMEC_OK;

    /* Injected tasks can use HAL deadlines as soon as Bootstrap yields. */
    vTaskPrioritySet(NULL, RUNTIME_PRIORITY);
    if (runtime_system->application_task_created || diagnostic_task_created) {
        return;
    }

    HAL_SuspendTick();
    uint32_t hal = HAL_GetTick();
    TickType_t sched = xTaskGetTickCount();
    rmec_delay_ms(&board_c_platform_time, 20U);
    board_c_rtos_result.suspend_hal_delta = HAL_GetTick() - hal;
    board_c_rtos_result.suspend_rtos_delta = xTaskGetTickCount() - sched;
    HAL_ResumeTick();
    rmec_delay_ms(&board_c_platform_time, 20U);
    board_c_rtos_result.resume_hal_delta = HAL_GetTick() - hal;
}

static void run(void *argument)
{
    unsigned int task = (unsigned int)(uintptr_t)argument;
    if (task == 0U) {
        if (rmec_system_start(runtime_system) != RMEC_OK ||
            rmec_system_get_state(runtime_system) != RMEC_SYSTEM_RUNNING) {
            board_c_rtos_fail(4U);
        }
        board_c_rtos_result.running = 1U;
        runtime_contract();
    }
    for (;;) {
        if (!board_c_fpu_check(task)) {
            board_c_rtos_fail(5U);
        }
        ++board_c_rtos_result.fpu_pass[task];
        board_c_rtos_result.stack_words[task] = uxTaskGetStackHighWaterMark(NULL);
        if (task == 0U) {
            ++board_c_rtos_result.heartbeat;
            board_c_rtos_result.rtos_tick = xTaskGetTickCount();
            board_c_rtos_result.hal_tick = HAL_GetTick();
            board_c_rtos_result.idle_stack_words = uxTaskGetStackHighWaterMark(xTaskGetIdleTaskHandle());
        }
#ifdef RMEC_CPU_PROFILE
        extern void rmec_cpu_profile_poll(uint32_t now);
        if (task == 0U) { rmec_cpu_profile_poll(HAL_GetTick()); }
#endif
        rmec_delay_ms(&board_c_platform_time, 100U);
    }
}

_Noreturn void board_c_rtos_start(rmec_system_t *system, rmec_status_t status,
                                  const rmec_system_application_t *application,
                                  bool (*create_diagnostic_task)(void))
{
    if (status != RMEC_OK || rmec_system_get_state(system) != RMEC_SYSTEM_READY) {
        board_c_rtos_fail(6U);
    }
    runtime_system = system;
    board_c_rtos_result.ready = 1U;
    if (xTaskCreateStatic(run, "FPU", 256U, (void *)(uintptr_t)1U,
                          RUNTIME_PRIORITY, stacks[1], &task_storage[1]) == NULL) {
        board_c_rtos_fail(7U);
    }
#ifdef RMEC_BOARD_C_SENSOR_DIAGNOSTIC
    if (!board_c_create_sensor_task()) {
        board_c_rtos_fail(7U);
    }
#endif
#ifdef RMEC_SYSTEM_CORE_ISOLATED_BMI088
    if (create_diagnostic_task == NULL || !create_diagnostic_task()) {
        board_c_rtos_fail(7U);
    }
#elif defined(RMEC_BMI088_EXAMPLE) && !defined(RMEC_WHEELED_ROBOT)
    if (!rmec_bmi088_example_create_task()) {
        board_c_rtos_fail(7U);
    }
#endif
    if (application != NULL &&
        rmec_system_create_application_task(system, application) != RMEC_OK) {
        board_c_rtos_fail(7U);
    }
#ifdef RMEC_SYSTEM_CORE_ISOLATED_INFRA
    if (create_diagnostic_task == NULL || !create_diagnostic_task()) {
        board_c_rtos_fail(1U);
    }
#elif !defined(RMEC_SYSTEM_CORE_ISOLATED_BMI088)
#ifdef RMEC_INFRA_BENCH
    extern bool rmec_infra_create_task(void);
    configASSERT(rmec_infra_create_task());
#endif
    if (create_diagnostic_task != NULL && !create_diagnostic_task()) {
        board_c_rtos_fail(1U);
    }
#endif
#if defined(RMEC_CAN_INTERNAL_TEST) || defined(RMEC_CAN_CAPTURE) || defined(RMEC_M3508_ONCE)
    extern bool rmec_can_internal_create(void);
    configASSERT(rmec_can_internal_create());
#endif
    diagnostic_task_created = create_diagnostic_task != NULL;
    /* Before scheduler start, the last task created wins an equal-priority tie. */
    if (xTaskCreateStatic(run, "Bootstrap", 256U, NULL, configMAX_PRIORITIES - 1U,
                          stacks[0], &task_storage[0]) == NULL) {
        board_c_rtos_fail(7U);
    }
    vTaskStartScheduler();
    board_c_rtos_fail(8U);
}
