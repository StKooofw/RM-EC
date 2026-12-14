#include "FreeRTOS.h"
#include "task.h"

#include <stddef.h>

#include "dmmc02_gpio.h"
#include "dmmc02_platform.h"
#include "rmec_system.h"
#include "dmmc02_rtos.h"

#ifdef RMEC_DMMC02_VL53L0X_DIAGNOSTIC
bool dmmc02_vl53l0x_create_task(void);
#endif
#ifdef RMEC_DMMC02_BMI088_DIAGNOSTIC
bool dmmc02_bmi088_create_task(void);
#endif
#if defined(RMEC_BMI088_EXAMPLE) && !defined(RMEC_SYSTEM_CORE_ISOLATED_BMI088) && !defined(RMEC_WHEELED_ROBOT)
bool rmec_bmi088_example_create_task(void);
#endif

#if defined(RMEC_DMMC02_UART_DIAGNOSTIC) && !defined(RMEC_SYSTEM_CORE_ISOLATED_UART_V1)
#include "dmmc02_uart_validation.h"
#endif
#ifdef RMEC_DMMC02_SPI_DIAGNOSTIC
#include "dmmc02_spi_validation.h"
#endif
#ifdef RMEC_DMMC02_PWM_DIAGNOSTIC
#include "dmmc02_pwm_validation.h"
#endif

enum {
    BOOTSTRAP_PRIORITY = 3U,
    BOOTSTRAP_STACK_WORDS = 256U,
    BOOTSTRAP_PERIOD_MS = 100U,
};

typedef enum {
    RTOS_RESET,
    RTOS_INITIALIZING,
    RTOS_READY,
    RTOS_STARTING_SCHEDULER,
    RTOS_BOOTSTRAP_ENTERED,
    RTOS_RUNNING,
    RTOS_WAITING,
    RTOS_FAILED,
} rtos_stage_t;

typedef enum {
    RTOS_FAILURE_NONE,
    RTOS_FAILURE_SYSTEM_INIT,
    RTOS_FAILURE_TASK_CREATE,
    RTOS_FAILURE_SCHEDULER_RETURN,
    RTOS_FAILURE_TASK_CONTEXT,
    RTOS_FAILURE_SYSTEM_START,
    RTOS_FAILURE_ASSERT,
    RTOS_FAILURE_STACK_OVERFLOW,
} rtos_failure_t;

typedef struct {
    rtos_stage_t stage;
    rtos_failure_t failure;
    rmec_status_t status;
    uint32_t iterations;
    TickType_t rtos_tick;
    uint32_t hal_tick_ms;
    uint32_t completed_waits;
    uint32_t overruns;
    UBaseType_t bootstrap_stack_free_words;
    uint32_t idle_iterations;
    const char *assert_file;
    unsigned int assert_line;
    TaskHandle_t overflow_task;
} rtos_diagnostics_t;

/* Observation only. Main writes startup stages, Bootstrap owns task samples, and Idle owns
 * idle_iterations. Terminal paths mask interrupts before publishing failure details. */
static volatile rtos_diagnostics_t rmec_rtos_diagnostics;
static rmec_system_t rmec_system;
static TaskHandle_t bootstrap_task;
_Alignas(portBYTE_ALIGNMENT) static StaticTask_t bootstrap_tcb;
_Alignas(portBYTE_ALIGNMENT) static StackType_t bootstrap_stack[BOOTSTRAP_STACK_WORDS];
_Alignas(portBYTE_ALIGNMENT) static StaticTask_t idle_tcb;
_Alignas(portBYTE_ALIGNMENT) static StackType_t idle_stack[configMINIMAL_STACK_SIZE];

static const rmec_system_config_t config = {
    .platform_init = dmmc02_platform_init,
    .board = &dmmc02_board,
    .time = &dmmc02_platform_time,
};

#ifdef RMEC_DMMC02_FPU_DIAGNOSTIC
BaseType_t dmmc02_fpu_create_tasks(void);
#endif

static _Noreturn void rtos_stop(rtos_failure_t failure, rmec_status_t status)
{
    rmec_rtos_diagnostics.status = status;
    rmec_rtos_diagnostics.failure = failure;
    rmec_rtos_diagnostics.stage = RTOS_FAILED;
    dmmc02_platform_stop();
}

static _Noreturn void startup_failure(rtos_failure_t failure, rmec_status_t status)
{
    __disable_irq();
    if (rmec_system_get_state(&rmec_system) != RMEC_SYSTEM_ERROR) {
        const rmec_error_record_t record = {
            .code = status,
            .module = RMEC_MODULE_SYSTEM,
            .severity = RMEC_SEVERITY_FATAL,
            .timestamp_valid = false,
        };
        (void)rmec_error_record(&rmec_system.errors, &record);
        rmec_system.state = RMEC_SYSTEM_ERROR;
    }
    rtos_stop(failure, status);
}

_Noreturn void dmmc02_rtos_assert(const char *file, unsigned int line)
{
    __disable_irq();
    rmec_rtos_diagnostics.assert_file = file;
    rmec_rtos_diagnostics.assert_line = line;
    rtos_stop(RTOS_FAILURE_ASSERT, RMEC_ERROR_INTERNAL);
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *task_name)
{
    (void)task_name;
    __disable_irq();
    rmec_rtos_diagnostics.overflow_task = task;
    rtos_stop(RTOS_FAILURE_STACK_OVERFLOW, RMEC_ERROR_INTERNAL);
}

void vApplicationGetIdleTaskMemory(StaticTask_t **tcb, StackType_t **stack,
                                   configSTACK_DEPTH_TYPE *stack_words)
{
    *tcb = &idle_tcb;
    *stack = idle_stack;
    *stack_words = configMINIMAL_STACK_SIZE;
}

void vApplicationIdleHook(void)
{
    ++rmec_rtos_diagnostics.idle_iterations;
}

static void bootstrap_run(void *argument)
{
    (void)argument;
    if (__get_IPSR() != 0U || (__get_CONTROL() & CONTROL_SPSEL_Msk) == 0U ||
        xTaskGetSchedulerState() != taskSCHEDULER_RUNNING ||
        xTaskGetCurrentTaskHandle() != bootstrap_task) {
        startup_failure(RTOS_FAILURE_TASK_CONTEXT, RMEC_ERROR_INTERNAL);
    }
    rmec_rtos_diagnostics.stage = RTOS_BOOTSTRAP_ENTERED;
    rmec_status_t status = rmec_system_start(&rmec_system);
    if (status != RMEC_OK) {
        startup_failure(RTOS_FAILURE_SYSTEM_START, status);
    }
    if (rmec_system_get_state(&rmec_system) != RMEC_SYSTEM_RUNNING) {
        startup_failure(RTOS_FAILURE_SYSTEM_START, RMEC_ERROR_INTERNAL);
    }

    rmec_rtos_diagnostics.stage = RTOS_RUNNING;
    vTaskPrioritySet(NULL, BOOTSTRAP_PRIORITY);
    const TickType_t period = pdMS_TO_TICKS(BOOTSTRAP_PERIOD_MS);
    TickType_t release = xTaskGetTickCount();
    for (;;) {
#ifdef RMEC_CPU_PROFILE
        extern void rmec_cpu_profile_poll(uint32_t now);
        rmec_cpu_profile_poll(rmec_time_now_ms(config.time));
#endif
        rmec_rtos_diagnostics.stage = RTOS_RUNNING;
#ifdef RMEC_DMMC02_SPI_DIAGNOSTIC
        dmmc02_spi_validation_poll();
#endif
#ifdef RMEC_DMMC02_PWM_DIAGNOSTIC
        dmmc02_pwm_validation_poll();
#endif
        rmec_rtos_diagnostics.rtos_tick = xTaskGetTickCount();
        rmec_rtos_diagnostics.hal_tick_ms = rmec_time_now_ms(config.time);
        rmec_rtos_diagnostics.bootstrap_stack_free_words = uxTaskGetStackHighWaterMark(NULL);
        ++rmec_rtos_diagnostics.iterations;

        rmec_rtos_diagnostics.stage = RTOS_WAITING;
        if (xTaskDelayUntil(&release, period) == pdFALSE) {
            ++rmec_rtos_diagnostics.overruns;
            vTaskDelay(period);
            release = xTaskGetTickCount();
        }
        ++rmec_rtos_diagnostics.completed_waits;
    }
}

_Noreturn void dmmc02_rtos_start(const rmec_system_application_t *application,
                                bool (*create_diagnostic_task)(void))
{
    rmec_rtos_diagnostics.stage = RTOS_INITIALIZING;
    rmec_status_t status = rmec_system_init(&rmec_system, &config);
    if (status != RMEC_OK) {
        startup_failure(RTOS_FAILURE_SYSTEM_INIT, status);
    }
    if (rmec_system_get_state(&rmec_system) != RMEC_SYSTEM_READY) {
        startup_failure(RTOS_FAILURE_SYSTEM_INIT, RMEC_ERROR_INTERNAL);
    }
    rmec_rtos_diagnostics.stage = RTOS_READY;

#ifdef RMEC_DMMC02_FPU_DIAGNOSTIC
    if (dmmc02_fpu_create_tasks() != pdPASS) {
        startup_failure(RTOS_FAILURE_TASK_CREATE, RMEC_ERROR_INTERNAL);
    }
#endif
#ifdef RMEC_SYSTEM_CORE_ISOLATED_UART_V1
    if (create_diagnostic_task == NULL || !create_diagnostic_task()) {
        startup_failure(RTOS_FAILURE_TASK_CREATE, RMEC_ERROR_INTERNAL);
    }
#elif defined(RMEC_DMMC02_UART_DIAGNOSTIC)
    if (!dmmc02_uart_validation_create_task()) {
        startup_failure(RTOS_FAILURE_TASK_CREATE, RMEC_ERROR_INTERNAL);
    }
#endif

#ifdef RMEC_DMMC02_VL53L0X_DIAGNOSTIC
    if (!dmmc02_vl53l0x_create_task()) {
        startup_failure(RTOS_FAILURE_TASK_CREATE, RMEC_ERROR_INTERNAL);
    }
#endif
#ifdef RMEC_DMMC02_BMI088_DIAGNOSTIC
    if (!dmmc02_bmi088_create_task()) {
        startup_failure(RTOS_FAILURE_TASK_CREATE, RMEC_ERROR_INTERNAL);
    }
#endif
#ifdef RMEC_SYSTEM_CORE_ISOLATED_BMI088
    if (create_diagnostic_task == NULL || !create_diagnostic_task()) {
        startup_failure(RTOS_FAILURE_TASK_CREATE, RMEC_ERROR_INTERNAL);
    }
#elif defined(RMEC_BMI088_EXAMPLE) && !defined(RMEC_WHEELED_ROBOT)
    if (!rmec_bmi088_example_create_task()) {
        startup_failure(RTOS_FAILURE_TASK_CREATE, RMEC_ERROR_INTERNAL);
    }
#endif
    if (application != NULL) {
        status = rmec_system_create_application_task(&rmec_system, application);
        if (status != RMEC_OK) {
            startup_failure(RTOS_FAILURE_TASK_CREATE, status);
        }
    }
    rmec_rtos_diagnostics.stage = RTOS_STARTING_SCHEDULER;
#ifdef RMEC_SYSTEM_CORE_ISOLATED_INFRA
    configASSERT(create_diagnostic_task != NULL && create_diagnostic_task());
#elif !defined(RMEC_SYSTEM_CORE_ISOLATED_BMI088) && !defined(RMEC_SYSTEM_CORE_ISOLATED_UART_V1)
#ifdef RMEC_INFRA_BENCH
    extern bool rmec_infra_create_task(void);
    configASSERT(rmec_infra_create_task());
#endif
    if (create_diagnostic_task != NULL && !create_diagnostic_task()) {
        startup_failure(RTOS_FAILURE_TASK_CREATE, RMEC_ERROR_INTERNAL);
    }
#endif
    /* Before scheduler start, the last task created wins an equal-priority tie. */
    bootstrap_task = xTaskCreateStatic(bootstrap_run, "Bootstrap", BOOTSTRAP_STACK_WORDS, NULL,
                                       configMAX_PRIORITIES - 1U, bootstrap_stack, &bootstrap_tcb);
    if (bootstrap_task == NULL) {
        startup_failure(RTOS_FAILURE_TASK_CREATE, RMEC_ERROR_INTERNAL);
    }
    vTaskStartScheduler();
    startup_failure(RTOS_FAILURE_SCHEDULER_RETURN, RMEC_ERROR_INTERNAL);
}
