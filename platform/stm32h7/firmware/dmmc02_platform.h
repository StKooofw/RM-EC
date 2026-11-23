#ifndef RMEC_DMMC02_PLATFORM_H
#define RMEC_DMMC02_PLATFORM_H

#include <stdbool.h>

#include "rmec_status.h"
#include "rmec_time.h"

extern const rmec_time_source_t dmmc02_platform_time;

rmec_status_t dmmc02_platform_init(void);
rmec_status_t dmmc02_platform_key_init(void);
bool dmmc02_platform_key_is_high(void);
_Noreturn void dmmc02_platform_stop(void);

#endif
