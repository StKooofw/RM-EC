#ifndef BOARD_C_DIAGNOSTICS_H
#define BOARD_C_DIAGNOSTICS_H

#include "rmec_status.h"
#include "rmec_time.h"
#include <stdbool.h>

void board_c_key_init(void);
bool board_c_key_is_high(void);
rmec_status_t board_c_console_write(char value);
void board_c_ist8310_reset(const rmec_time_source_t *time);

#endif
