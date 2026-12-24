#include "rmec_can_backend.h"
#include "robot_tx.h"

#include <stdio.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

static rmec_can_hw_tx_t terminal;
static unsigned int posts;
static unsigned int events;
static bool blocked;
static rmec_can_frame_t posted;
static const rmec_can_frame_t safe_frames[2] = {
    {.id = 0x200, .length = 4, .data = {0xa5, 0x5a}},
    {.id = 0x1ff, .length = 3, .data = {0x3c}},
};

static rmec_status_t start(void *context, const rmec_can_config_t *config) {
  (void)context;
  (void)config;
  return RMEC_OK;
}

static bool quiesce(void *context) { (void)context; return true; }
static unsigned int poll_events(void *context) {
  (void)context;
  unsigned int result = events;
  events = 0;
  return result;
}
static rmec_status_t receive(void *context, rmec_can_frame_t *frame) {
  (void)context;
  (void)frame;
  return RMEC_ERROR_BUSY;
}
static rmec_status_t post(void *context, const rmec_can_frame_t *frame) {
  (void)context;
  if (blocked) {
    return RMEC_ERROR_BUSY;
  }
  posted = *frame;
  terminal = RMEC_CAN_HW_PENDING;
  ++posts;
  return RMEC_OK;
}
static rmec_can_hw_tx_t tx_state(void *context) { (void)context; return terminal; }
static void abort_tx(void *context) { (void)context; terminal = RMEC_CAN_HW_CANCELLED; }

static bool same_frame(const rmec_can_frame_t *frame) {
  return posted.id == frame->id && posted.length == frame->length &&
         memcmp(posted.data, frame->data, sizeof posted.data) == 0;
}

int main(void) {
  const rmec_can_backend_t backend = {
      .start = start, .quiesce = quiesce, .events = poll_events, .receive = receive,
      .enqueue = post, .tx_state = tx_state, .abort = abort_tx};
  rmec_can_claim_t claim = {0};
  const rmec_can_binding_t binding = {.claim = &claim, .backend = &backend};
  const rmec_can_config_t config = {.mode = RMEC_CAN_ACTIVE};
  rmec_can_instance_t can = {0};
  CHECK(rmec_can_instance_init(&can, &binding) == RMEC_OK);
  CHECK(rmec_can_instance_start(&can, &config) == RMEC_OK);

  const rmec_can_frame_t command[2] = {
      {.id = 0x200, .length = 8, .data = {1}}, {.id = 0x1ff, .length = 8, .data = {2}}};
  const uint32_t start_ms = UINT32_MAX - 10U;
  rmec_robot_tx_t tx = {.groups = 3, .last_confirmed = {start_ms, start_ms}};
  blocked = true;
  CHECK(rmec_robot_tx_send(&tx, &can, command, safe_frames, start_ms) == RMEC_OK);
  CHECK(posts == 0U && tx.pending);
  blocked = false;
  events = RMEC_CAN_HW_RX_OVERRUN;
  CHECK(rmec_can_instance_service(&can, start_ms + 1U) == RMEC_ERROR_HARDWARE);
  CHECK(posts == 0U);
  CHECK(!rmec_robot_tx_expired(&tx, start_ms + 19U));
  CHECK(rmec_robot_tx_expired(&tx, start_ms + 20U));
  rmec_robot_tx_trip(&tx);
  CHECK(rmec_robot_tx_send(&tx, &can, command, safe_frames, start_ms + 20U) == RMEC_OK);
  CHECK(posts == 0U);
  CHECK(rmec_robot_tx_collect(&tx, &can, start_ms + 20U) == RMEC_ERROR_TIMEOUT);
  CHECK(tx.faulted && tx.pending_zero == 3U);

  CHECK(rmec_robot_tx_send(&tx, &can, command, safe_frames, start_ms + 21U) == RMEC_OK);
  CHECK(posts == 1U && same_frame(&safe_frames[1]));
  CHECK(rmec_robot_tx_collect(&tx, &can, start_ms + 21U) == RMEC_ERROR_BUSY);
  CHECK(tx.pending_zero == 3U);
  terminal = RMEC_CAN_HW_SENT;
  CHECK(rmec_can_instance_service(&can, start_ms + 22U) == RMEC_OK);
  CHECK(rmec_robot_tx_collect(&tx, &can, start_ms + 22U) == RMEC_OK);
  CHECK(tx.faulted && tx.pending_zero == 1U);
  CHECK(rmec_robot_tx_send(&tx, &can, command, safe_frames, start_ms + 23U) == RMEC_OK);
  CHECK(posts == 2U && same_frame(&safe_frames[0]));
  terminal = RMEC_CAN_HW_UNCONFIRMED;
  CHECK(rmec_can_instance_service(&can, start_ms + 24U) == RMEC_OK);
  CHECK(rmec_robot_tx_collect(&tx, &can, start_ms + 24U) == RMEC_ERROR_HARDWARE);
  CHECK(tx.faulted && tx.pending_zero == 3U);

  for (unsigned int i = 0; i < 2; ++i) {
    const uint32_t now = start_ms + 25U + i;
    CHECK(rmec_robot_tx_send(&tx, &can, command, safe_frames, now) == RMEC_OK);
    CHECK(same_frame(&safe_frames[1U - i]) && tx.faulted);
    terminal = RMEC_CAN_HW_SENT;
    CHECK(rmec_can_instance_service(&can, now) == RMEC_OK);
    CHECK(rmec_robot_tx_collect(&tx, &can, now) == RMEC_OK);
  }
  CHECK(!tx.faulted && !rmec_robot_tx_expired(&tx, start_ms + 44U));
  CHECK(rmec_robot_tx_expired(&tx, start_ms + 45U));
  CHECK(rmec_robot_tx_expired(&tx, start_ms + 46U));
  CHECK(rmec_robot_tx_send(&tx, &can, command, safe_frames, start_ms + 27U) == RMEC_OK);
  CHECK(same_frame(&command[1]));
  rmec_robot_tx_trip(&tx);
  CHECK(rmec_robot_tx_send(&tx, &can, command, safe_frames, start_ms + 28U) == RMEC_OK);
  CHECK(rmec_robot_tx_collect(&tx, &can, start_ms + 28U) == RMEC_OK);
  CHECK(tx.faulted && tx.pending_zero == 3U);

  /* A late ACK must not move the confirmation deadline past a missed interval. */
  for (unsigned int groups = 1U; groups <= 3U; ++groups) {
    for (uint32_t age = 19U; age <= 21U; ++age) {
      tx = (rmec_robot_tx_t){.groups = groups, .last_confirmed = {start_ms, start_ms}};
      const unsigned int group = groups == 2U ? 1U : 0U;
      tx.last_confirmed[group ^ 1U] = start_ms + 10U;
      CHECK(rmec_robot_tx_send(&tx, &can, command, safe_frames, start_ms + 15U) == RMEC_OK);
      terminal = RMEC_CAN_HW_SENT;
      CHECK(rmec_can_instance_service(&can, start_ms + age) == RMEC_OK);
      const rmec_status_t status = rmec_robot_tx_collect(&tx, &can, start_ms + age);
      CHECK(!tx.pending);
      if (age < 20U) {
        CHECK(status == RMEC_OK && !tx.faulted && tx.last_confirmed[group] == start_ms + age);
      } else {
        CHECK(status == RMEC_ERROR_TIMEOUT && tx.faulted && tx.pending_zero == groups);
        CHECK(tx.last_confirmed[group] == start_ms);
        CHECK(rmec_robot_tx_send(&tx, &can, command, safe_frames, start_ms + age) == RMEC_OK);
        CHECK(tx.pending_safe && same_frame(&safe_frames[tx.pending_group]));
        terminal = RMEC_CAN_HW_SENT;
        CHECK(rmec_can_instance_service(&can, start_ms + age) == RMEC_OK);
        CHECK(rmec_robot_tx_collect(&tx, &can, start_ms + age) == RMEC_OK);
        CHECK(tx.faulted == (groups == 3U));
      }
    }
  }

  /* Recovery needs two fresh confirmations, not just two completions. */
  tx = (rmec_robot_tx_t){.groups = 3};
  rmec_robot_tx_trip(&tx);
  const uint32_t offsets[] = {0U, 20U, 21U};
  const unsigned int pending[] = {2U, 1U, 0U};
  for (unsigned int i = 0; i < 3U; ++i) {
    const uint32_t now = start_ms + offsets[i];
    CHECK(rmec_robot_tx_send(&tx, &can, command, safe_frames, now) == RMEC_OK);
    CHECK(same_frame(&safe_frames[i % 2U]));
    terminal = RMEC_CAN_HW_SENT;
    CHECK(rmec_can_instance_service(&can, now) == RMEC_OK);
    CHECK(rmec_robot_tx_collect(&tx, &can, now) == RMEC_OK);
    CHECK(tx.pending_zero == pending[i] && tx.faulted == (pending[i] != 0U));
  }
  CHECK(tx.last_confirmed[0] == start_ms + 21U && tx.last_confirmed[1] == start_ms + 20U);

  rmec_robot_tx_trip(&tx);
  CHECK(rmec_robot_tx_send(&tx, &can, command, safe_frames, start_ms + 22U) == RMEC_OK);
  terminal = RMEC_CAN_HW_SENT;
  CHECK(rmec_can_instance_service(&can, start_ms + 42U) == RMEC_OK);
  CHECK(rmec_robot_tx_collect(&tx, &can, start_ms + 42U) == RMEC_ERROR_TIMEOUT);
  CHECK(tx.faulted && tx.pending_zero == 3U);
  return 0;
}
