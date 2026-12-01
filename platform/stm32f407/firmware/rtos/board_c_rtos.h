#ifndef BOARD_C_RTOS_H
#define BOARD_C_RTOS_H

#include "rmec_system.h"

extern const rmec_time_source_t board_c_platform_time;
void board_c_rtos_delay(uint32_t ms);
_Noreturn void board_c_rtos_start(rmec_system_t *system, rmec_status_t status,
                                  const rmec_system_application_t *application,
                                  bool (*create_diagnostic_task)(void));
void board_c_rtos_tick_probe(void);

#endif
