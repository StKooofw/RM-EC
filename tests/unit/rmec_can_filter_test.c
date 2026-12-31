#include "dm_listen.h"
#include <stdio.h>
#include <string.h>
#ifdef RMEC_CAN_BENCH_BOARD_C
#include "stm32f4xx_hal_can.h"
#else
#include "stm32h7xx_hal_fdcan.h"
#endif

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%d: %s\n", __LINE__, #x); return 1; } } while (0)
extern const rmec_can_port_t rmec_bench_can;
mock_can_regs_t mock_regs = {.CR = 2};
GPIO_TypeDef mock_gpio;
static unsigned int id, mask, mode, format, global_reject, started, tx_count;
static rmec_can_frame_t wire;
static bool pending;
static bool loss_on_pop;
static bool fail_controller_init, fail_start;
static bool tx_isolated, tx_touched;
#if defined(RMEC_DM_LISTEN) && !defined(RMEC_CAN_BENCH_BOARD_C)
static uint32_t simulated_tick;
#endif

void HAL_GPIO_Init(GPIO_TypeDef *gpio, const GPIO_InitTypeDef *config)
{
    gpio->value = config->Pin;
    if (config->Pin & GPIO_PIN_1) {
        tx_touched = true;
        tx_isolated = config->Mode == GPIO_MODE_INPUT && config->Pull == GPIO_PULLUP;
    }
}
uint32_t HAL_RCC_GetPCLK1Freq(void)
{
    return 42000000U;
}
uint32_t HAL_GetTick(void)
{
#if defined(RMEC_DM_LISTEN) && !defined(RMEC_CAN_BENCH_BOARD_C)
    return simulated_tick++;
#else
    return 0;
#endif
}

#ifdef RMEC_CAN_BENCH_BOARD_C
int HAL_CAN_Init(CAN_HandleTypeDef *can)
{
    mode = can->Init.Mode;
    return !fail_controller_init && (mode == CAN_MODE_SILENT_LOOPBACK || mock_gpio.value == GPIO_PIN_0) &&
                   (CAN1->MCR & CAN_MCR_INRQ) != 0U && (CAN1->MCR & CAN_MCR_SLEEP) == 0U
               ? HAL_OK
               : 1;
}
int HAL_CAN_ConfigFilter(CAN_HandleTypeDef *can, CAN_FilterTypeDef *filter)
{
    (void)can;
    id = filter->FilterIdHigh >> 5;
    mask = filter->FilterMaskIdHigh >> 5;
    global_reject = filter->FilterMaskIdLow == 6 && filter->FilterActivation == ENABLE;
    format = filter->FilterMode == CAN_FILTERMODE_IDMASK && filter->FilterScale == CAN_FILTERSCALE_32BIT;
    return HAL_OK;
}
int HAL_CAN_Start(CAN_HandleTypeDef *can) { (void)can; if (fail_start) { return HAL_ERROR; } ++started; return HAL_OK; }
void mock_write(volatile uint32_t *reg, uint32_t value)
{
    if (value & CAN_RF0R_RFOM0) {
        *reg &= ~CAN_RF0R_FMP0;
        pending = false;
        if (loss_on_pop) { *reg |= CAN_RF0R_FOVR0; }
        loss_on_pop = false;
    }
    *reg &= ~(value & CAN_RF0R_FOVR0);
}
uint32_t HAL_CAN_GetTxMailboxesFreeLevel(CAN_HandleTypeDef *can) { (void)can; return 3; }
int HAL_CAN_AddTxMessage(CAN_HandleTypeDef *can, CAN_TxHeaderTypeDef *header, uint8_t *data, uint32_t *mailbox)
{ (void)can; (void)header; (void)data; (void)mailbox; ++tx_count; return HAL_OK; }
int HAL_CAN_AbortTxRequest(CAN_HandleTypeDef *can, uint32_t value)
{
    (void)can;
    (void)value;
    return HAL_OK;
}
#else
static uint32_t rx_ram[8U * 4U];
int HAL_FDCAN_ConfigRxFifoOverwrite(FDCAN_HandleTypeDef *can, uint32_t fifo, uint32_t operation)
{
    (void)can;
    CHECK(fifo == FDCAN_RX_FIFO0 && operation == FDCAN_RX_FIFO_BLOCKING);
    return HAL_OK;
}
int HAL_FDCAN_Init(FDCAN_HandleTypeDef *can)
{
    can->msgRam.RxFIFO0SA = (uintptr_t)rx_ram;
    mode = can->Init.Mode;
    format = can->Init.FrameFormat == FDCAN_FRAME_CLASSIC;
    return fail_controller_init ? 1 : HAL_OK;
}
int HAL_FDCAN_ConfigFilter(FDCAN_HandleTypeDef *can, FDCAN_FilterTypeDef *filter)
{
    (void)can;
    id = filter->FilterID1;
    mask = filter->FilterID2;
    format &= filter->IdType == FDCAN_STANDARD_ID && filter->FilterType == FDCAN_FILTER_MASK &&
              filter->FilterConfig == FDCAN_FILTER_TO_RXFIFO0;
    return HAL_OK;
}
int HAL_FDCAN_ConfigGlobalFilter(FDCAN_HandleTypeDef *can, uint32_t std, uint32_t ext, uint32_t rr_std, uint32_t rr_ext)
{
    (void)can;
    global_reject = std == FDCAN_REJECT && ext == FDCAN_REJECT && rr_std == FDCAN_REJECT_REMOTE && rr_ext == FDCAN_REJECT_REMOTE;
    return HAL_OK;
}
int HAL_FDCAN_Start(FDCAN_HandleTypeDef *can)
{
    (void)can;
    if (fail_start) { return HAL_ERROR; }
    FDCAN1->CCCR &= ~FDCAN_CCCR_INIT;
    ++started;
    return HAL_OK;
}
void mock_write(volatile uint32_t *reg, uint32_t value)
{
    if (reg == &mock_regs.RXF0A && value == 7U) { pending = false; }
    else { *reg &= ~value; }
}
uint32_t HAL_FDCAN_GetRxFifoFillLevel(FDCAN_HandleTypeDef *can, uint32_t fifo) { (void)can; (void)fifo; return pending; }
int HAL_FDCAN_GetRxMessage(FDCAN_HandleTypeDef *can, uint32_t fifo, FDCAN_RxHeaderTypeDef *header, uint8_t *data)
{
    (void)can; (void)fifo;
    CHECK(wire.length <= 8U);
    *header = (FDCAN_RxHeaderTypeDef){.Identifier = wire.id, .DataLength = (uint32_t)wire.length << 16};
    memcpy(data, wire.data, 8);
    pending = false;
    if (loss_on_pop) { mock_regs.IR |= FDCAN_IR_RF0L; }
    loss_on_pop = false;
    return HAL_OK;
}
uint32_t HAL_FDCAN_GetTxFifoFreeLevel(FDCAN_HandleTypeDef *can) { (void)can; return 1; }
int HAL_FDCAN_AddMessageToTxFifoQ(FDCAN_HandleTypeDef *can, FDCAN_TxHeaderTypeDef *header, uint8_t *data)
{ (void)can; (void)header; (void)data; ++tx_count; return HAL_OK; }
int HAL_FDCAN_AbortTxRequest(FDCAN_HandleTypeDef *can, uint32_t value) { (void)can; (void)value; return HAL_OK; }
#endif

static void inject(uint16_t frame_id, uint8_t dlc)
{
    wire = (rmec_can_frame_t){.id = frame_id, .length = dlc, .data = {0x91,0xff,0xff,0,0x0f,0xff,28,29}};
    pending = (frame_id & mask) == (id & mask);
#ifdef RMEC_CAN_BENCH_BOARD_C
    mock_regs.RF0R = (mock_regs.RF0R & ~CAN_RF0R_FMP0) | (unsigned int)pending;
    mock_regs.sFIFOMailBox[0].RIR = (uint32_t)frame_id << CAN_RI0R_STID_Pos;
    mock_regs.sFIFOMailBox[0].RDTR = dlc;
    mock_regs.sFIFOMailBox[0].RDLR = 0x00ffff91U;
    mock_regs.sFIFOMailBox[0].RDHR = 0x1d1cff0fU;
#else
    mock_regs.RXF0S = 7U << FDCAN_RXF0S_F0GI_Pos;
    rx_ram[7U * 4U + 1U] = (uint32_t)dlc << 16U;
#endif
}

int main(void)
{
    const rmec_can_port_t *can = &rmec_bench_can;
#ifdef RMEC_DM_LISTEN
    const rmec_dm_config_t config = {0x31, 0x19, 12.5f, 45.0f, 18.0f, 20};
    rmec_dm_listen_t bench;
    const uint32_t baseline = UINT32_MAX - 12U;
    CHECK(can->start == NULL && can->send == NULL && can->cancel_tx == NULL);
    CHECK(can->start_listen(0x800) == RMEC_ERROR_INVALID_PARAM && started == 0);
    rmec_dm_config_t invalid_config = config;
    invalid_config.feedback_timeout_ms = 0U;
    CHECK(rmec_dm_listen_start(&bench, can, &invalid_config, baseline) ==
              RMEC_ERROR_INVALID_PARAM &&
          started == 0);
#ifndef RMEC_CAN_BENCH_BOARD_C
    mock_regs.CR &= ~RCC_CR_HSERDY;
    CHECK(rmec_dm_listen_start(&bench, can, &config, baseline) == RMEC_ERROR_TIMEOUT);
    CHECK(simulated_tick == 101U && started == 0U && mode == 0U && mock_gpio.value == 0U);
    CHECK(!bench.supervision.initialized);
    mock_regs.CR |= RCC_CR_HSERDY;
#endif
    fail_controller_init = true;
    CHECK(rmec_dm_listen_start(&bench, can, &config, baseline) == RMEC_ERROR_HARDWARE);
    CHECK(!bench.supervision.initialized && bench.start_status == RMEC_ERROR_HARDWARE &&
          started == 0);
    fail_controller_init = false;
    fail_start = true;
    CHECK(can->start_listen(0x19) == RMEC_ERROR_HARDWARE && !tx_touched);
    fail_start = false;
    CHECK(rmec_dm_listen_start(&bench, can, &config, baseline) == RMEC_OK && started == 1);
    CHECK(id == 0x19 && mask == 0x7ff && mock_gpio.value == GPIO_PIN_0 && mode == 1);
    inject(0x201, 8);
    rmec_dm_listen_step(&bench, can, baseline);
    CHECK(bench.accepted == 0 && !bench.motor.online);
    CHECK(bench.supervision_state.state == RMEC_MOTOR_SUPERVISION_WAITING);
    inject(0x19, 8);
    rmec_dm_listen_step(&bench, can, UINT32_MAX - 9U);
    CHECK(bench.accepted == 1 && bench.motor.online && !bench.motor.enabled);
    CHECK(bench.supervision_state.state == RMEC_MOTOR_SUPERVISION_ONLINE &&
          bench.supervision_state.last_valid_sample_ms == baseline);
    CHECK(bench.motor.feedback.time_ms == baseline);
    CHECK(bench.motor.feedback.position_rad == 12.5f && bench.motor.feedback.torque_nm == 18.0f);
    inject(0x19, 7);
    rmec_dm_listen_step(&bench, can, 0);
    CHECK(bench.rejected == 1 && bench.motor.online);
    CHECK(bench.supervision_state.state == RMEC_MOTOR_SUPERVISION_ONLINE);
    rmec_dm_listen_step(&bench, can, 10);
    CHECK(bench.rejected == 1 && !bench.motor.online && tx_count == 0);
    CHECK(bench.supervision_state.state == RMEC_MOTOR_SUPERVISION_OFFLINE &&
          bench.supervision_state.reason == RMEC_MOTOR_SUPERVISION_FEEDBACK_TIMEOUT);
    /* One frame reached FIFO just after the previous sweep, then the source
     * stopped while the task was delayed beyond the feedback deadline. */
    inject(0x19, 8);
    rmec_dm_listen_step(&bench, can, 30);
    CHECK(bench.accepted == 1 && !bench.motor.online);
    CHECK(bench.motor.feedback.time_ms == baseline && !pending);
    rmec_dm_listen_step(&bench, can, 31);
    CHECK(!bench.motor.online);
    inject(0x19, 8);
    rmec_dm_listen_step(&bench, can, 32);
    CHECK(bench.accepted == 2 && bench.motor.online && !bench.motor.enabled &&
          bench.motor.feedback.time_ms == 31);
    loss_on_pop = true;
    inject(0x19, 8);
    rmec_dm_listen_step(&bench, can, 33);
    CHECK(bench.bus_errors == 1 && !bench.motor.online &&
          bench.supervision_state.state == RMEC_MOTOR_SUPERVISION_OFFLINE &&
          bench.supervision_state.reason == RMEC_MOTOR_SUPERVISION_TRANSPORT_LOST);
    rmec_dm_listen_step(&bench, can, 34);
    CHECK(!bench.motor.online && bench.supervision_state.state == RMEC_MOTOR_SUPERVISION_OFFLINE);
    inject(0x19, 8);
    rmec_dm_listen_step(&bench, can, 35);
    CHECK(bench.accepted == 2 && bench.motor.feedback.time_ms == 31 &&
          bench.supervision_state.state == RMEC_MOTOR_SUPERVISION_OFFLINE);
    rmec_dm_listen_step(&bench, can, 36);
    inject(0x19, 8);
    rmec_dm_listen_step(&bench, can, 37);
    CHECK(bench.accepted == 3 && bench.motor.online && !bench.motor.enabled &&
          bench.motor.feedback.time_ms == 36 &&
          bench.supervision_state.state == RMEC_MOTOR_SUPERVISION_ONLINE &&
          bench.supervision_state.last_valid_sample_ms == 36);
#else
    fail_start = true;
    CHECK(can->start(false) == RMEC_ERROR_HARDWARE);
#ifdef RMEC_CAN_INTERNAL_TEST
    CHECK(!tx_touched);
#else
    CHECK(tx_touched && tx_isolated);
#endif
    fail_start = false;
    CHECK(can->start(true) == RMEC_OK && started == 1 && can->start_listen == NULL);
#ifdef RMEC_CAN_INTERNAL_TEST
    CHECK(mode == CAN_MODE_SILENT_LOOPBACK && mock_gpio.value == GPIO_PIN_0);
#else
    CHECK(id == 0x200 && mask == 0x7f0 && mock_gpio.value == (GPIO_PIN_0 | GPIO_PIN_1) && mode == 1);
#endif
    rmec_can_frame_t frame;
    fail_controller_init = true;
    CHECK(can->start(false) == RMEC_ERROR_HARDWARE);
    CHECK(can->receive(&frame) == RMEC_ERROR_HARDWARE);
#ifdef RMEC_CAN_INTERNAL_TEST
    CHECK(!tx_touched);
#else
    CHECK(tx_isolated);
#endif
    fail_controller_init = false;
    CHECK(can->start(true) == RMEC_OK && started == 2);
    inject(0x19, 8);
    CHECK(can->receive(&frame) == RMEC_ERROR_BUSY);
    inject(0x201, 8);
    CHECK(can->receive(&frame) == RMEC_OK && frame.id == 0x201 && frame.length == 8);
#ifndef RMEC_CAN_INTERNAL_TEST
    CHECK(can->send(&frame) == RMEC_ERROR_NOT_SUPPORTED && tx_count == 0);
#endif
#endif
    /* W1C loss before reading, then loss in the mailbox read/release window. */
    const uint16_t matching = (uint16_t)(id | (mask == 0x7f0));
    rmec_can_frame_t raw;
    inject(matching, 9);
    CHECK(can->receive(&raw) == RMEC_ERROR_HARDWARE && !pending);
    inject(matching, 8);
    CHECK(can->receive(&raw) == RMEC_OK && raw.id == matching && raw.length == 8);
    inject(matching, 8);
#ifdef RMEC_CAN_BENCH_BOARD_C
    mock_regs.RF0R |= CAN_RF0R_FOVR0;
#else
    mock_regs.IR |= FDCAN_IR_RF0L;
#endif
    CHECK(can->receive(&raw) == RMEC_ERROR_HARDWARE && pending);
    loss_on_pop = true;
    CHECK(can->receive(&raw) == RMEC_ERROR_HARDWARE && !pending);
    CHECK(can->receive(&raw) == RMEC_ERROR_BUSY);
#ifdef RMEC_CAN_BENCH_BOARD_C
    mock_regs.ESR = CAN_ESR_BOFF;
    CHECK(can->receive(&raw) == RMEC_ERROR_HARDWARE);
    mock_regs.ESR = 0;
#else
    mock_regs.IR = FDCAN_IR_BO;
    CHECK(can->receive(&raw) == RMEC_ERROR_HARDWARE);
    mock_regs.PSR = FDCAN_PSR_BO;
    CHECK(can->receive(&raw) == RMEC_ERROR_HARDWARE);
    mock_regs.PSR = 0;
#endif
    CHECK(can->receive(&raw) == RMEC_ERROR_BUSY);
    CHECK(global_reject && format);
    mock_regs.can_clock = 0U;
#ifdef RMEC_DM_LISTEN
    CHECK(can->start_listen(0x19) == RMEC_ERROR_HARDWARE);
    CHECK(mock_gpio.value == GPIO_PIN_0);
#else
    CHECK(can->start(true) == RMEC_ERROR_HARDWARE);
#endif
#ifdef RMEC_CAN_INTERNAL_TEST
    CHECK(mock_gpio.value == GPIO_PIN_0);
#endif
    CHECK(mock_regs.can_clock == 0U);
    mock_regs.can_clock = 1U;
    CHECK(can->receive(&raw) == RMEC_ERROR_HARDWARE);
    return 0;
}
