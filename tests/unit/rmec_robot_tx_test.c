#include "robot_tx.h"
#include <stdio.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)
static rmec_status_t response[2];
static rmec_can_frame_t attempted;
static unsigned int cancellations;
static const rmec_can_frame_t safe_frames[2] = {
    {.id = 0x200, .length = 4, .data = {0xa5, 0x5a}},
    {.id = 0x1ff, .length = 3, .data = {0x3c}},
};

static rmec_status_t send(const rmec_can_frame_t *frame)
{
    attempted = *frame;
    return response[frame->id == 0x1ffU];
}

static void cancel(void) { ++cancellations; }

static bool same_frame(const rmec_can_frame_t *left, const rmec_can_frame_t *right)
{
    return left->id == right->id && left->length == right->length &&
           memcmp(left->data, right->data, sizeof left->data) == 0;
}

static bool attempted_safe_frame(void)
{
    return same_frame(&attempted, &safe_frames[0]) || same_frame(&attempted, &safe_frames[1]);
}

int main(void)
{
    const rmec_can_port_t can = {.send = send, .cancel_tx = cancel};
    const rmec_can_frame_t commands[2] = {{.id = 0x200, .length = 8, .data = {1}},
                                         {.id = 0x1ff, .length = 8, .data = {2}}};
    rmec_robot_tx_t tx = {.groups = 3};
    response[0] = RMEC_ERROR_BUSY;
    CHECK(rmec_robot_tx_send(&tx, &can, commands, safe_frames, 3) == RMEC_ERROR_BUSY &&
          attempted.id == 0x200);
    CHECK(rmec_robot_tx_send(&tx, &can, commands, safe_frames, 6) == RMEC_OK &&
          attempted.id == 0x1ff);
    response[0] = RMEC_OK;
    CHECK(rmec_robot_tx_send(&tx, &can, commands, safe_frames, 9) == RMEC_OK &&
          attempted.data[0] == 1);
    CHECK(!rmec_robot_tx_expired(&tx, 19));

    const uint32_t start = UINT32_MAX - 10U;
    tx = (rmec_robot_tx_t){.groups = 3, .last_queued = {start, start}};
    response[0] = response[1] = RMEC_ERROR_BUSY;
    for (unsigned int age = 0; age < 20; age += 3) {
        CHECK(!rmec_robot_tx_expired(&tx, start + age));
        CHECK(rmec_robot_tx_send(&tx, &can, commands, safe_frames, start + age) == RMEC_ERROR_BUSY);
    }
    CHECK(rmec_robot_tx_expired(&tx, start + 20));
    rmec_robot_tx_trip(&tx, &can);
    CHECK(cancellations == 1 && tx.faulted && tx.pending_zero == 3);
    CHECK(rmec_robot_tx_send(&tx, &can, commands, safe_frames, start + 20) == RMEC_ERROR_BUSY &&
          attempted_safe_frame());
    response[0] = RMEC_OK;
    CHECK(rmec_robot_tx_send(&tx, &can, commands, safe_frames, start + 21) == RMEC_OK &&
          attempted.id == 0x200 && attempted_safe_frame());
    CHECK(tx.faulted && tx.pending_zero == 2);
    CHECK(rmec_robot_tx_send(&tx, &can, commands, safe_frames, start + 22) == RMEC_ERROR_BUSY &&
          attempted.id == 0x1ff && attempted_safe_frame());
    response[1] = RMEC_OK;
    CHECK(rmec_robot_tx_send(&tx, &can, commands, safe_frames, start + 23) == RMEC_OK &&
          !tx.faulted && attempted_safe_frame());
    CHECK(!rmec_robot_tx_expired(&tx, start + 42));
    CHECK(rmec_robot_tx_expired(&tx, start + 43));

    tx = (rmec_robot_tx_t){.groups = 3};
    rmec_robot_tx_trip(&tx, &can);
    CHECK(rmec_robot_tx_send(&tx, &can, commands, safe_frames, 1) == RMEC_OK &&
          tx.pending_zero == 2 && attempted_safe_frame());
    response[1] = RMEC_ERROR_TIMEOUT;
    CHECK(rmec_robot_tx_send(&tx, &can, commands, safe_frames, 2) == RMEC_ERROR_TIMEOUT &&
          attempted_safe_frame());
    CHECK(cancellations == 3 && tx.faulted && tx.pending_zero == 3);
    response[1] = RMEC_OK;
    CHECK(rmec_robot_tx_send(&tx, &can, commands, safe_frames, 3) == RMEC_OK &&
          attempted_safe_frame());
    CHECK(tx.faulted && tx.pending_zero == 2);
    CHECK(rmec_robot_tx_send(&tx, &can, commands, safe_frames, 4) == RMEC_OK &&
          attempted_safe_frame() && !tx.faulted);

    tx = (rmec_robot_tx_t){.groups = 3};
    response[0] = RMEC_ERROR_BUSY;
    for (unsigned int age = 1; age < 20; ++age) {
        CHECK(!rmec_robot_tx_expired(&tx, age));
        (void)rmec_robot_tx_send(&tx, &can, commands, safe_frames, age);
    }
    CHECK(tx.last_queued[0] == 0 && tx.last_queued[1] == 18 && rmec_robot_tx_expired(&tx, 20));
    tx = (rmec_robot_tx_t){.groups = 2};
    CHECK(rmec_robot_tx_send(&tx, &can, commands, safe_frames, 18) == RMEC_OK &&
          attempted.id == 0x1ff);
    CHECK(!rmec_robot_tx_expired(&tx, 20));

    tx = (rmec_robot_tx_t){.groups = 3};
    const unsigned int cancelled_before = cancellations;
    volatile uint32_t request = 1;
    CHECK(rmec_robot_tx_arm_allowed(&tx, request));
    rmec_robot_tx_update_arm(&tx, &can, &request, true, false);
    CHECK(request == 0 && tx.pending_zero == 3 && cancellations == cancelled_before + 1);
    request = 1; /* An early request while feedback has recovered. */
    CHECK(!rmec_robot_tx_arm_allowed(&tx, request));
    rmec_robot_tx_update_arm(&tx, &can, &request, false, false);
    CHECK(rmec_robot_tx_send(&tx, &can, commands, safe_frames, 21) == RMEC_ERROR_BUSY &&
          attempted_safe_frame());
    CHECK(rmec_robot_tx_send(&tx, &can, commands, safe_frames, 22) == RMEC_OK &&
          tx.pending_zero == 1 && attempted_safe_frame());
    CHECK(!rmec_robot_tx_arm_allowed(&tx, request));
    response[0] = RMEC_OK;
    CHECK(rmec_robot_tx_send(&tx, &can, commands, safe_frames, 23) == RMEC_OK && !tx.faulted &&
          attempted_safe_frame());
    CHECK(!rmec_robot_tx_arm_allowed(&tx, request));
    request = 1;
    CHECK(rmec_robot_tx_arm_allowed(&tx, request));
    return 0;
}
