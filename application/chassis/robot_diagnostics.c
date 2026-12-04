#include "robot_diagnostics.h"

/* Serialized writers. The halted debugger may observe a write in progress. */
volatile struct {
    uint32_t count;
    struct { uint32_t length; char bytes[55]; } lines[16];
    uint32_t retained;
    bool writing;
} rmec_robot_diag;

bool rmec_robot_record_line(void *context, const char *data, uint32_t length)
{
    (void)context;
    if (length > sizeof rmec_robot_diag.lines[0].bytes) { return false; }
    const uint32_t capacity = sizeof rmec_robot_diag.lines / sizeof rmec_robot_diag.lines[0];
    rmec_robot_diag.writing = true;
    const uint32_t index = rmec_robot_diag.count % capacity;
    rmec_robot_diag.lines[index].length = length;
    for (uint32_t i = 0; i < length; ++i) { rmec_robot_diag.lines[index].bytes[i] = data[i]; }
    ++rmec_robot_diag.count;
    if (rmec_robot_diag.retained < capacity) { ++rmec_robot_diag.retained; }
    rmec_robot_diag.writing = false;
    return true;
}

