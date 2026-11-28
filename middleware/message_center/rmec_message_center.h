#ifndef RMEC_MESSAGE_CENTER_H
#define RMEC_MESSAGE_CENTER_H
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

/* Latest-value topic. Static typed storage and one serialized foreground/task owner. */
static inline void rmec_message_publish(void *slot, bool *ready, const void *value, size_t size)
{
    memcpy(slot, value, size);
    *ready = true;
}

static inline bool rmec_message_read(const void *slot, bool ready, void *value, size_t size)
{
    if (!ready) { return false; }
    memcpy(value, slot, size);
    return true;
}
#endif
