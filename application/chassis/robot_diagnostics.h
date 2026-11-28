#ifndef RMEC_ROBOT_DIAGNOSTICS_H
#define RMEC_ROBOT_DIAGNOSTICS_H
#include <stdbool.h>
#include <stdint.h>
/* Caller serializes writers. Export while halted. */
bool rmec_robot_record_line(void *context, const char *data, uint32_t length);
#endif
