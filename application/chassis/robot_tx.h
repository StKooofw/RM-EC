#ifndef RMEC_ROBOT_TX_H
#define RMEC_ROBOT_TX_H
#include "rmec_can.h"

/* Each configured group must enqueue at least once per 20 ms. The clock
 * starts at CAN startup and restarts after the zero-frame recovery sweep. */
enum { RMEC_ROBOT_TX_TIMEOUT_MS = 20 };
typedef struct {
    uint32_t last_queued[2];
    unsigned int groups, pending_zero, next;
    bool faulted;
} rmec_robot_tx_t;

static inline bool rmec_robot_tx_expired(const rmec_robot_tx_t *tx, uint32_t now)
{
    if (tx->faulted) { return false; }
    for (unsigned int i = 0; i < 2; ++i) {
        if ((tx->groups & (1U << i)) && now - tx->last_queued[i] >= RMEC_ROBOT_TX_TIMEOUT_MS) {
            return true;
        }
    }
    return false;
}

static inline void rmec_robot_tx_trip(rmec_robot_tx_t *tx, const rmec_can_port_t *can)
{
    tx->faulted = true;
    tx->pending_zero = tx->groups;
    can->cancel_tx();
}

static inline bool rmec_robot_tx_arm_allowed(const rmec_robot_tx_t *tx, uint32_t request)
{
    return !tx->faulted && request == 1U;
}

static inline void rmec_robot_tx_update_arm(rmec_robot_tx_t *tx, const rmec_can_port_t *can,
                                            volatile uint32_t *request, bool was_armed, bool armed)
{
    if (!armed) {
        *request = 0;
        if (was_armed && !tx->faulted) { rmec_robot_tx_trip(tx, can); }
    }
}

/* One attempt per cycle. Rotate on every attempt so a BUSY result cannot
 * pin the scheduler to that group. The caller supplies L4-encoded safe frames
 * so this scheduler does not assume a bus protocol or frame layout. */
static inline rmec_status_t rmec_robot_tx_send(rmec_robot_tx_t *tx, const rmec_can_port_t *can,
                                               const rmec_can_frame_t frames[2],
                                               const rmec_can_frame_t safe_frames[2], uint32_t now)
{
    const unsigned int eligible = tx->faulted ? tx->pending_zero : tx->groups;
    const unsigned int group = eligible & (1U << tx->next) ? tx->next : tx->next ^ 1U;
    tx->next = group ^ 1U;
    const rmec_status_t result = can->send(tx->faulted ? &safe_frames[group] : &frames[group]);
    if (result == RMEC_OK) {
        tx->last_queued[group] = now;
        if (tx->faulted) {
            tx->pending_zero &= ~(1U << group);
            if (!tx->pending_zero) {
                tx->faulted = false;
                tx->last_queued[0] = tx->last_queued[1] = now;
            }
        }
    } else if (result != RMEC_ERROR_BUSY) {
        /* Cancellation can discard a zero already queued for another group. */
        rmec_robot_tx_trip(tx, can);
    }
    return result;
}
#endif
