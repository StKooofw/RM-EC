#ifndef RMEC_ERROR_LOCK_H
#define RMEC_ERROR_LOCK_H

#include <stdbool.h>
#include <stdint.h>

/* Private System Core port contract. Return false in a forbidden context. */
bool rmec_error_lock_enter(uint32_t *previous_state);
void rmec_error_lock_leave(uint32_t previous_state);

#endif
