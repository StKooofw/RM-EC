#include "robot_diagnostics.h"

/* Single writer, read while halted. No UART or peripheral ownership. */
volatile struct {
    uint32_t count;
    struct { uint32_t length; char bytes[55]; } lines[16];
} rmec_robot_diag;

bool rmec_robot_record_line(void *context, const char *data, uint32_t length)
{
    (void)context;
    if (length > 55U) { return false; }
    const uint32_t index = rmec_robot_diag.count % 16U;
    rmec_robot_diag.lines[index].length = length;
    for (uint32_t i = 0; i < length; ++i) { rmec_robot_diag.lines[index].bytes[i] = data[i]; }
    ++rmec_robot_diag.count;
    return true;
}

