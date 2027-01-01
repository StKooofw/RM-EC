#if defined(RMEC_BOARD_C_RTOS)
#include "board_c_rtos.h"
#else
#include "dmmc02_rtos.h"
#ifdef RMEC_WHEELED_ROBOT
#include "stm32h7xx.h"
#endif
#endif

#include <stdio.h>
#include <stdlib.h>

int rmec_test_firmware_main(void);

static unsigned int diagnostic_creations;
#ifdef RMEC_WHEELED_ROBOT
static unsigned int robot_creations;
static bool fail_sensor, fail_robot;

#ifdef RMEC_DMMC02_RTOS
static bool instruction_cache_requested;

void SCB_EnableICache(void)
{
    if (instruction_cache_requested || diagnostic_creations != 0U) { abort(); }
    instruction_cache_requested = true;
}

void SCB_EnableDCache(void)
{
    /* The standard Robot + BMI088 profile does not request data caching. */
    abort();
}
#endif

bool rmec_wheeled_robot_create_task(void)
{
    if (diagnostic_creations != 1U) { abort(); }
    ++robot_creations;
    return !fail_robot;
}
#endif

bool rmec_topic_board_create(void)
{
    ++diagnostic_creations;
    return true;
}

bool rmec_infra_create_task(void)
{
    ++diagnostic_creations;
    return true;
}

bool rmec_bmi088_example_create_task(void)
{
#if defined(RMEC_DMMC02_RTOS) && defined(RMEC_WHEELED_ROBOT)
    if (!instruction_cache_requested) { abort(); }
    instruction_cache_requested = false;
#endif
    ++diagnostic_creations;
#ifdef RMEC_WHEELED_ROBOT
    return !fail_sensor;
#else
    return true;
#endif
}

#ifdef RMEC_SYSTEM_CORE_ISOLATED_UART_V1
bool dmmc02_uart_validation_create_task(void)
{
    ++diagnostic_creations;
    return true;
}
#endif

static _Noreturn void check_startup(const rmec_system_application_t *application,
                                   bool (*create_diagnostic_task)(void))
{
    if (diagnostic_creations != 0U) {
        fprintf(stderr, "Diagnostic creator ran before the RTOS startup handoff\n");
        exit(EXIT_FAILURE);
    }
#ifndef RMEC_WHEELED_ROBOT
    bool (*expected_diagnostic)(void) = NULL;
#if defined(RMEC_TOPIC_BOARD_BENCH)
    expected_diagnostic = rmec_topic_board_create;
#elif defined(RMEC_SYSTEM_CORE_ISOLATED_INFRA)
    expected_diagnostic = rmec_infra_create_task;
#elif defined(RMEC_SYSTEM_CORE_ISOLATED_BMI088)
    expected_diagnostic = rmec_bmi088_example_create_task;
#elif defined(RMEC_SYSTEM_CORE_ISOLATED_UART_V1)
    expected_diagnostic = dmmc02_uart_validation_create_task;
#endif
#endif
#ifdef RMEC_WHEELED_ROBOT
#ifdef RMEC_DMMC02_RTOS
    if (instruction_cache_requested) { abort(); }
#endif
    if (application == NULL || application->create_task == NULL || create_diagnostic_task != NULL) { abort(); }
    fail_sensor = true;
    if (application->create_task(NULL) != RMEC_ERROR_INTERNAL ||
        diagnostic_creations != 1U || robot_creations != 0U) { abort(); }
    fail_sensor = false;
    fail_robot = true;
    diagnostic_creations = 0U;
    if (application->create_task(NULL) != RMEC_ERROR_INTERNAL ||
        diagnostic_creations != 1U || robot_creations != 1U) { abort(); }
    fail_robot = false;
    diagnostic_creations = robot_creations = 0U;
    if (application->create_task(NULL) != RMEC_OK ||
        diagnostic_creations != 1U || robot_creations != 1U) { abort(); }
#else
    if (application != NULL || create_diagnostic_task != expected_diagnostic) {
        fprintf(stderr, "RTOS startup received an unexpected application or diagnostic callback\n");
        exit(EXIT_FAILURE);
    }
#endif
    exit(EXIT_SUCCESS);
}

#if defined(RMEC_BOARD_C_RTOS)
void board_c_rtos_delay(uint32_t ms)
{
    (void)ms;
    abort();
}

_Noreturn void board_c_rtos_start(rmec_system_t *system, rmec_status_t status,
                                 const rmec_system_application_t *application,
                                 bool (*create_diagnostic_task)(void))
{
    if (status != RMEC_OK || rmec_system_get_state(system) != RMEC_SYSTEM_READY ||
        system->application_task_creation_attempted) {
        fprintf(stderr, "Board C startup did not hand off a ready System Core\n");
        exit(EXIT_FAILURE);
    }
    check_startup(application, create_diagnostic_task);
}
#else
_Noreturn void dmmc02_rtos_start(const rmec_system_application_t *application,
                                bool (*create_diagnostic_task)(void))
{
    check_startup(application, create_diagnostic_task);
}
#endif

int main(void)
{
    (void)rmec_test_firmware_main();
    fprintf(stderr, "Firmware entry returned without handing off to RTOS startup\n");
    return EXIT_FAILURE;
}
