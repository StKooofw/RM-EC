#if defined(RMEC_BOARD_C_RTOS)
#include "board_c_rtos.h"
#else
#include "dmmc02_rtos.h"
#endif

#include <stdio.h>
#include <stdlib.h>

int rmec_topic_firmware_main(void);

static unsigned int topic_creations;

bool rmec_topic_board_create(void)
{
    ++topic_creations;
    return true;
}

static _Noreturn void check_startup(const rmec_system_application_t *application,
                                   bool (*create_diagnostic_task)(void))
{
    if (topic_creations != 0U) {
        fprintf(stderr, "Topic creator ran before the RTOS startup handoff\n");
        exit(EXIT_FAILURE);
    }
    if (application != NULL || create_diagnostic_task != rmec_topic_board_create) {
        fprintf(stderr, "RTOS startup did not receive the Topic diagnostic callback\n");
        exit(EXIT_FAILURE);
    }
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
    (void)rmec_topic_firmware_main();
    fprintf(stderr, "Firmware entry returned without handing off to RTOS startup\n");
    return EXIT_FAILURE;
}
