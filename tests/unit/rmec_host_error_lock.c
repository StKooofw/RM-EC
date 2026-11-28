#include "rmec_error_lock.h"

#include <stdlib.h>
#include <threads.h>

static once_flag lock_once = ONCE_FLAG_INIT;
static mtx_t lock;

static void init_lock(void)
{
    if (mtx_init(&lock, mtx_plain) != thrd_success) {
        abort();
    }
}

bool rmec_error_lock_enter(uint32_t *previous_state)
{
    call_once(&lock_once, init_lock);
    if (mtx_lock(&lock) != thrd_success) {
        abort();
    }
    *previous_state = 0U;
    return true;
}

void rmec_error_lock_leave(uint32_t previous_state)
{
    (void)previous_state;
    if (mtx_unlock(&lock) != thrd_success) {
        abort();
    }
}
