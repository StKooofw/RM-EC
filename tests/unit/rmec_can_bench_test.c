#include "bench_control.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static rmec_status_t receive(rmec_can_frame_t *frame)
{
    static size_t step;
    const rmec_status_t events[] = {
        RMEC_OK, RMEC_ERROR_BUSY, RMEC_OK, RMEC_ERROR_HARDWARE,
        RMEC_OK, RMEC_ERROR_BUSY, RMEC_OK, RMEC_ERROR_BUSY
    };
    CHECK(step < sizeof events / sizeof events[0]);
    *frame = (rmec_can_frame_t){.id = 0x201, .length = 8};
    return events[step++];
}

static void test_can_receive(void)
{
    const rmec_can_port_t port = {.receive = receive};
    rmec_can_rx_t rx = {0};
    rmec_dji_bank_t bank = {0};
    unsigned int accepted;
    CHECK(rmec_bench_read_can(&bank, &port, &rx, 10, &accepted) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(accepted == 0 && bank.slots[0].state == RMEC_DJI_WAITING);
    CHECK(rmec_bench_read_can(&bank, &port, &rx, 15, &accepted) == RMEC_ERROR_HARDWARE);
    CHECK(accepted == 0 && bank.slots[0].state == RMEC_DJI_WAITING);
    CHECK(rmec_bench_read_can(&bank, &port, &rx, 20, &accepted) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(accepted == 0 && bank.slots[0].state == RMEC_DJI_WAITING);
    CHECK(rmec_bench_read_can(&bank, &port, &rx, 25, &accepted) == RMEC_OK);
    CHECK(accepted == 1 && bank.slots[0].state == RMEC_DJI_ONLINE && bank.slots[0].feedback_ms == 20);
}

int main(void)
{
    test_can_receive();
    rmec_motor_pid_t pids[4] = {0};
    rmec_dji_bank_t bank = {0};
    pids[0].kp = pids[1].kp = 2.0f;
    pids[0].ki = pids[1].ki = 1.0f;
    rmec_can_frame_t frame = {.id = 0x201, .length = 8, .data = {0x1f, 0xff, 0xff, 0x9c, 0x80, 0x00, 35}};
    CHECK(rmec_dji_accept(&bank, &frame, UINT32_MAX - 9U));
    CHECK(bank.slots[0].feedback.angle == 8191 && bank.slots[0].feedback.rpm == -100);
    CHECK(bank.slots[0].feedback.current == INT16_MIN && bank.slots[0].feedback.temperature == 35);
    CHECK(bank.slots[1].state == RMEC_DJI_WAITING);
    frame.id = 0x202;
    CHECK(rmec_dji_accept(&bank, &frame, 1));
    frame.length = 7;
    CHECK(!rmec_dji_accept(&bank, &frame, 9) && bank.slots[1].feedback_ms == 1);
    frame.length = 8;
    frame.data[0] = 0x20;
    CHECK(!rmec_dji_accept(&bank, &frame, 9));
    frame.id = 0x205;
    CHECK(!rmec_dji_accept(&bank, &frame, 9));
    
    const int16_t targets[] = {100, -200, 100, 0};
    frame = rmec_bench_step(pids, &bank, targets, 5, true);
    CHECK(frame.id == 0x200 && frame.length == 8);
    CHECK(frame.data[0] == 1 && frame.data[1] == 145 && frame.data[2] == 0xff && frame.data[3] == 0x38);
    CHECK(frame.data[4] == 0 && frame.data[5] == 0 && pids[0].integral > 0 && pids[1].integral < 0);
    rmec_dji_update(&bank, 39U, 50U, false);
    CHECK(bank.slots[0].state == RMEC_DJI_ONLINE);
    rmec_dji_update(&bank, 40U, 50U, false);
    CHECK(bank.slots[0].state == RMEC_DJI_TIMED_OUT && bank.slots[1].state == RMEC_DJI_ONLINE);
    frame = rmec_bench_step(pids, &bank, targets, 5, true);
    CHECK(frame.data[0] == 0 && frame.data[1] == 0 && !pids[0].running && pids[0].integral == 0);
    CHECK(frame.data[2] == 0xff);
    frame = rmec_bench_step(pids, &bank, targets, 5, false);
    for (unsigned int i = 0; i < 8U; ++i) { CHECK(frame.data[i] == 0); }
    CHECK(!pids[1].running);
    const int16_t command[] = {INT16_MAX, INT16_MIN, 0, -1};
    frame = rmec_dji_command(command);
    CHECK(frame.data[0] == 0x40 && frame.data[1] == 0 && frame.data[2] == 0xc0 && frame.data[3] == 0);
    CHECK(frame.data[6] == 0xff && frame.data[7] == 0xff);
    CHECK(rmec_motor_current(&pids[0], 300, INT16_MIN, 0.005f, true) == 2000);
    CHECK(rmec_motor_current(&pids[0], 300, 0, 0.051f, true) == 0);
    bank.slots[7].model = RMEC_DJI_C610;
    frame = (rmec_can_frame_t){.id = 0x208, .length = 8, .data = {0, 12, 0, 30, 0xff, 0xff, 99}};
    CHECK(rmec_dji_accept(&bank, &frame, 42));
    CHECK(bank.slots[7].feedback.rpm == 30 && bank.slots[7].feedback.current == -1 &&
          bank.slots[7].feedback.temperature == 0 && bank.slots[0].feedback.rpm == -100);
    CHECK(bank.slots[0].timeouts == 1 && bank.slots[0].event_ms == 40);
    frame.id = 0x201;
    frame.length = 7;
    CHECK(!rmec_dji_accept(&bank, &frame, 43) && bank.slots[0].state == RMEC_DJI_TIMED_OUT);
    frame.length = 8;
    CHECK(rmec_dji_accept(&bank, &frame, 44) && bank.slots[0].recoveries == 1 && bank.slots[0].event_ms == 44);
    CHECK(rmec_dji_accept(&bank, &frame, 45) && bank.slots[0].recoveries == 1 && bank.slots[0].event_ms == 44);
    rmec_dji_update(&bank, 46, 50, true);
    CHECK(bank.slots[0].timeouts == 2 && bank.slots[7].timeouts == 1 && bank.slots[2].state == RMEC_DJI_WAITING);
    const rmec_dji_model_t models[4] = {RMEC_DJI_C610, RMEC_DJI_C610, RMEC_DJI_C620, RMEC_DJI_C620};
    CHECK(rmec_dji_group_command(5, models, command, &frame));
    CHECK(frame.id == 0x1ff && frame.data[0] == 0x27 && frame.data[1] == 0x10 &&
          frame.data[2] == 0xd8 && frame.data[3] == 0xf0);
    CHECK(!rmec_dji_group_command(2, models, command, &frame) && frame.id == 0x1ff);
    return 0;
}
