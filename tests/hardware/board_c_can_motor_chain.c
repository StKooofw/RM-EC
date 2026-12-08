#include "robot_control.h"
#include "robot_diagnostics.h"
#include "rmec_diagnostics.h"
#include "FreeRTOS.h"
#include "task.h"
#include "stm32f4xx_hal.h"
#include <string.h>

extern const rmec_can_port_t rmec_bench_can;
static StaticTask_t task;
_Alignas(portBYTE_ALIGNMENT) static StackType_t stack[512];
static rmec_robot_control_t robot;
volatile struct {
    uint32_t stage, failure_line, frames, pd_mode, btr, timeout_age, events;
    int64_t forward_counts, reverse_counts;
    int16_t initial[2], stopped[2], recovered[2], rearmed[2];
} rmec_chain_result;

#define CHECK(condition) do { if (!(condition)) { rmec_chain_result.failure_line = __LINE__; return; } } while (0)

static bool exchange(const rmec_can_frame_t *tx, rmec_can_frame_t *rx)
{
    if ((GPIOD->MODER & 15U) != 2U ||
        (CAN1->BTR & (CAN_BTR_SILM | CAN_BTR_LBKM)) != (CAN_BTR_SILM | CAN_BTR_LBKM)) { return false; }
    if (rmec_bench_can.send(tx) != RMEC_OK) { return false; }
    const uint32_t start = HAL_GetTick();
    rmec_status_t status;
    do { status = rmec_bench_can.receive(rx); }
    while (status == RMEC_ERROR_BUSY && HAL_GetTick() - start < 10U);
    const bool equal = status == RMEC_OK && rx->id == tx->id && rx->length == tx->length &&
                       memcmp(rx->data, tx->data, tx->length) == 0;
    rmec_chain_result.frames += equal;
    return equal;
}

static bool feedback(uint8_t id, uint16_t angle, int16_t rpm, uint32_t stamp)
{
    const rmec_can_frame_t tx = {.id = 0x200U + id, .length = 8,
        .data = {(uint8_t)(angle >> 8), (uint8_t)angle, (uint8_t)((uint16_t)rpm >> 8), (uint8_t)rpm}};
    rmec_can_frame_t rx;
    return exchange(&tx, &rx) && rmec_robot_motor_receive(&robot, &rx, stamp);
}

static bool verify_groups(const rmec_can_frame_t tx[2], volatile int16_t output[2], bool zero)
{
    /* Monitor acceptance filters intentionally exclude command IDs. For this
     * isolated controller only, use an all-ID mask to read back both groups. */
    rmec_can_frame_t rx;
    for (unsigned int group = 0; group < 2U; ++group) {
        if (tx[group].id != (group == 0U ? 0x200U : 0x1ffU) || !exchange(&tx[group], &rx)) { return false; }
        const unsigned int slot = group == 0U ? 2U : 4U; /* Fixture IDs 2 and 7. */
        const int32_t word = ((int32_t)rx.data[slot] << 8) | rx.data[slot + 1U];
        output[group] = (int16_t)(word < 32768 ? word : word - 65536);
        if (zero) {
            for (unsigned int i = 0; i < 8U; ++i) { if (rx.data[i] != 0U) { return false; } }
        }
    }
    return zero || (output[0] == 800 && output[1] == -800);
}

static void exercise(void)
{
    CHECK(rmec_bench_can.start(true) == RMEC_OK);
    rmec_chain_result.pd_mode = GPIOD->MODER & 15U;
    rmec_chain_result.btr = CAN1->BTR;
    CHECK(rmec_chain_result.pd_mode == 2U);
    CHECK((CAN1->BTR & (CAN_BTR_SILM | CAN_BTR_LBKM)) == (CAN_BTR_SILM | CAN_BTR_LBKM));
    CAN1->FMR |= CAN_FMR_FINIT;
    CAN1->sFilterRegister[0].FR2 = 6U; /* Standard data frames, any standard ID. */
    CAN1->FMR &= ~CAN_FMR_FINIT;
    CHECK(rmec_robot_init(&robot, &rmec_robot_fixture_config));
    const uint8_t remote[18] = {0,0xa4,0x34,0,1,0x58};
    const uint8_t status[] = {0xa5,13,0,1,0x8d,1,2,0,0,0,0,0,0,0,0,0,0,80,0,2,0x75,0xfa};
    const uint8_t power[] = {0xa5,16,0,1,0xd7,2,2,0,0,0,0,0,0,0xb4,0x42,10,0,0,0,0,0,0,0,0x8a,0xdc};
    const uint32_t now = HAL_GetTick();
    CHECK(rmec_robot_remote(&robot, remote, now));
    rmec_subscription_t observer = {0};
    rmec_robot_command_t observed = {0};
    CHECK(rmec_robot_read_command(&robot, &observer, &observed, now) == RMEC_TOPIC_NEW);
    CHECK(observed.enabled && observed.received_ms == now && !robot.cursor.seen);
    static rmec_referee_t parser;
    unsigned int accepted = 0;
    for (size_t i = 0; i < sizeof status; ++i) { accepted |= rmec_referee_feed(&parser, status[i], now); }
    for (size_t i = 0; i < sizeof power; ++i) { accepted |= rmec_referee_feed(&parser, power[i], now); }
    rmec_robot_publish_referee(&robot, &parser, accepted, now);
    CHECK(feedback(7, 8190, INT16_MAX, now));
    CHECK(feedback(2, 3, INT16_MIN, now));
    CHECK(feedback(7, 3, INT16_MAX, now));
    CHECK(feedback(2, 8190, INT16_MIN, now));
    CHECK(feedback(5, 0, 0, now) && feedback(4, 0, 0, now));
    rmec_chain_result.forward_counts = robot.wheel_motor[0].position_counts;
    rmec_chain_result.reverse_counts = robot.wheel_motor[1].position_counts;
    CHECK(rmec_chain_result.forward_counts == 5 && rmec_chain_result.reverse_counts == -5);
    const rmec_can_frame_t short_frame = {.id = 0x207, .length = 7};
    rmec_can_frame_t received, commands[2];
    CHECK(exchange(&short_frame, &received));
    CHECK(!rmec_robot_motor_receive(&robot, &received, now + 1U));
    CHECK(robot.wheel_motor[0].feedback_ms == now);
    rmec_robot_poll(&robot, now, false);
    bool armed = rmec_robot_step(&robot, now, 3, true, commands);
    CHECK(armed && verify_groups(commands, rmec_chain_result.initial, false));
    CHECK(robot.cursor.sequence == observer.sequence && robot.cursor.seen);
    CHECK(rmec_robot_read_command(&robot, &observer, &observed, now) == RMEC_TOPIC_SAME);
    rmec_chain_result.stage = 1;
    vTaskDelay(pdMS_TO_TICKS(55));
    const uint32_t later = HAL_GetTick();
    CHECK(feedback(2, 8190, INT16_MIN, later) && feedback(4, 0, 0, later) && feedback(5, 0, 0, later));
    rmec_robot_poll(&robot, later, false);
    armed = rmec_robot_step(&robot, later, 3, armed, commands);
    CHECK(!armed && !robot.wheel_motor[0].online && !robot.wheel_motor[0].position_valid &&
          !robot.wheel_motor[0].enabled && robot.wheel_motor[1].online);
    CHECK(verify_groups(commands, rmec_chain_result.stopped, true));
    rmec_chain_result.timeout_age = later - now;
    CHECK(rmec_diag_event_write(RMEC_EVENT_TIMEOUT, later, 7U, rmec_robot_record_line, NULL));
    rmec_chain_result.stage = 2;
    CHECK(feedback(7, 4, INT16_MAX, later));
    rmec_robot_poll(&robot, later, false);
    CHECK(robot.wheel_motor[0].online && !robot.wheel_motor[0].position_valid && !robot.wheel_motor[0].enabled);
    CHECK(!rmec_robot_step(&robot, later, 3, armed, commands));
    CHECK(verify_groups(commands, rmec_chain_result.recovered, true));
    CHECK(rmec_diag_event_write(RMEC_EVENT_RECOVER, later, 7U, rmec_robot_record_line, NULL));
    CHECK(rmec_robot_step(&robot, later, 3, true, commands));
    CHECK(verify_groups(commands, rmec_chain_result.rearmed, false));
    rmec_chain_result.events = robot.log.count;
    rmec_chain_result.stage = 3;
}

static void run(void *argument)
{
    (void)argument;
    exercise();
    for (;;) { vTaskDelay(pdMS_TO_TICKS(1000)); }
}

bool rmec_can_internal_create(void)
{
    return xTaskCreateStatic(run, "CAN Motor chain", 512, NULL, 1, stack, &task) != NULL;
}
