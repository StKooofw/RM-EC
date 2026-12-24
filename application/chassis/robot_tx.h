#ifndef RMEC_ROBOT_TX_H
#define RMEC_ROBOT_TX_H

#include "rmec_can_instance.h"

enum { RMEC_ROBOT_TX_TIMEOUT_MS = 20 };

typedef struct {
  uint32_t last_confirmed[2], pending_since;
  rmec_can_ticket_t ticket;
  unsigned int groups, pending_zero, next, pending_group;
  bool faulted, pending, pending_safe;
} rmec_robot_tx_t;

static inline void rmec_robot_tx_trip(rmec_robot_tx_t *tx) {
  tx->faulted = true;
  tx->pending_zero = tx->groups;
}

static inline void rmec_robot_tx_update_arm(rmec_robot_tx_t *tx,
                                            volatile uint32_t *request,
                                            bool was_armed, bool armed) {
  if (!armed) {
    *request = 0;
    if (was_armed && !tx->faulted) {
      rmec_robot_tx_trip(tx);
    }
  }
}

static inline bool rmec_robot_tx_expired(const rmec_robot_tx_t *tx,
                                         uint32_t now) {
  if (tx->faulted) {
    return false;
  }
  for (unsigned int i = 0; i < 2; ++i) {
    if ((tx->groups & (1U << i)) != 0U &&
        now - tx->last_confirmed[i] >= RMEC_ROBOT_TX_TIMEOUT_MS) {
      return true;
    }
  }
  return false;
}

static inline rmec_status_t rmec_robot_tx_collect(rmec_robot_tx_t *tx,
                                                 rmec_can_instance_t *can,
                                                 uint32_t now) {
  rmec_can_tx_result_t result;
  const rmec_status_t status = rmec_can_instance_take_tx(can, &result);
  if (status != RMEC_OK) {
    return status;
  }
  const bool matched = tx->pending &&
                       result.ticket.generation == tx->ticket.generation &&
                       result.ticket.request == tx->ticket.request;
  tx->pending = false;
  if (matched && result.outcome == RMEC_CAN_TX_SENT &&
      result.controller_terminal && result.link_ack &&
      result.stop_reason == RMEC_CAN_TX_NO_STOP_REQUEST) {
    /* A deferred terminal result cannot erase an expired confirmation window. */
    if (now - tx->pending_since >= RMEC_ROBOT_TX_TIMEOUT_MS || rmec_robot_tx_expired(tx, now)) {
      rmec_robot_tx_trip(tx);
      return RMEC_ERROR_TIMEOUT;
    }
    tx->last_confirmed[tx->pending_group] = now;
    if (tx->pending_safe) {
      tx->pending_zero &= ~(1U << tx->pending_group);
      const unsigned int peer = tx->pending_group ^ 1U;
      if (now - tx->last_confirmed[peer] >= RMEC_ROBOT_TX_TIMEOUT_MS) {
        tx->pending_zero |= tx->groups & (1U << peer);
      }
      tx->faulted = tx->pending_zero != 0U;
    }
    return RMEC_OK;
  }
  if (matched && tx->faulted &&
      result.stop_reason == RMEC_CAN_TX_USER_CANCEL) {
    return RMEC_OK;
  }
  rmec_robot_tx_trip(tx);
  return result.stop_reason == RMEC_CAN_TX_TIMEOUT ? RMEC_ERROR_TIMEOUT
                                                   : RMEC_ERROR_HARDWARE;
}

/* Call only after the cycle's output decision. An accepted ticket may still
 * be waiting in software. Cancel a revoked request before service can post it. */
static inline rmec_status_t rmec_robot_tx_send(
    rmec_robot_tx_t *tx, rmec_can_instance_t *can,
    const rmec_can_frame_t frames[2], const rmec_can_frame_t safe_frames[2],
    uint32_t now) {
  if (tx->pending && tx->faulted && !tx->pending_safe) {
    const rmec_status_t cancelled = rmec_can_instance_cancel(can, tx->ticket, now);
    if (cancelled != RMEC_OK && cancelled != RMEC_ERROR_BUSY &&
        cancelled != RMEC_ERROR_NOT_INITIALIZED) {
      return cancelled;
    }
  }
  if (!tx->pending) {
    const unsigned int eligible = tx->faulted ? tx->pending_zero : tx->groups;
    const unsigned int group = (eligible & (1U << tx->next)) != 0U
                                   ? tx->next : tx->next ^ 1U;
    tx->next = group ^ 1U;
    const rmec_status_t status = rmec_can_instance_submit(
        can, tx->faulted ? &safe_frames[group] : &frames[group], now,
        RMEC_ROBOT_TX_TIMEOUT_MS, &tx->ticket);
    if (status != RMEC_OK) {
      return status;
    }
    tx->pending = true;
    tx->pending_since = now;
    tx->pending_group = group;
    tx->pending_safe = tx->faulted;
  }
  return rmec_can_instance_service(can, now);
}

#endif
