#ifndef RMEC_DMMC02_RTOS_H
#define RMEC_DMMC02_RTOS_H

#include "rmec_system.h"

_Noreturn void dmmc02_rtos_start(const rmec_system_application_t *application,
                                bool (*create_diagnostic_task)(void));

#endif
