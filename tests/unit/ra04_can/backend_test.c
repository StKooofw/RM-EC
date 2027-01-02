#include <string.h>

#include "check.h"
#include "can_hal_mock.h"
#include "rmec_can_instance.h"
#ifdef CAN_TEST_BXCAN
#include "board_c_can.h"
#include "stm32f4xx_hal_can.h"
#define BOARD_BINDING rmec_board_c_can1_binding
#define LOOPBACK_MODE CAN_MODE_SILENT_LOOPBACK
#else
#include "dmmc02_can.h"
#include "stm32h7xx_hal_fdcan.h"
#define BOARD_BINDING rmec_dmmc02_can1_binding
#define LOOPBACK_MODE FDCAN_MODE_INTERNAL_LOOPBACK
#endif

mock_can_regs_t mock_regs = {.CR = 2U};
GPIO_TypeDef mock_gpio;
extern const rmec_can_port_t rmec_bench_can;
static uint32_t gpio_af;
static unsigned int config_count, mode, filter_id, filter_mask, posts, aborts;
static bool fail_start, complete_at_abort, loss_on_pop, backpressure, hold_pending;
static rmec_can_frame_t wire;

void HAL_GPIO_Init(GPIO_TypeDef *port, const GPIO_InitTypeDef *config)
{
    CHECK(port == GPIOD);
    port->value = (port->value & ~config->Pin) | (config->Mode == GPIO_MODE_AF_PP ? config->Pin : 0U);
    if (config->Mode == GPIO_MODE_AF_PP) { gpio_af = config->Alternate; }
#ifdef CAN_TEST_BXCAN
    if (config->Mode == GPIO_MODE_INPUT && (CAN1->MCR & CAN_MCR_INRQ) != 0U) { CAN1->MSR |= CAN_MSR_INAK; }
#endif
}

void HAL_GPIO_DeInit(GPIO_TypeDef *port, uint32_t pins) { port->value &= ~pins; }
static uint32_t pclk1 = 42000000U;
static bool drop_pclk1;
uint32_t HAL_RCC_GetPCLK1Freq(void)
{
    uint32_t current = pclk1;
    if (drop_pclk1) { pclk1 = 21000000U; }
    return current;
}
#ifndef CAN_TEST_BXCAN
static uint32_t hal_tick = UINT32_MAX - 50U;
static unsigned int hal_tick_reads;
static unsigned int start_delay, pending_start;
static bool block_init, frozen_tick, lose_hse_on_start, lose_hse_on_gate;

void mock_enable_fdcan(void)
{
    mock_regs.can_clock = 1U;
    if (lose_hse_on_gate) { RCC->CR &= ~RCC_CR_HSERDY; }
}

uint32_t HAL_GetTick(void)
{
    if (block_init) { FDCAN1->CCCR &= ~FDCAN_CCCR_INIT; }
    if (pending_start && --pending_start == 0U) { FDCAN1->CCCR &= ~FDCAN_CCCR_INIT; }
    ++hal_tick_reads;
    if (frozen_tick) {
        CHECK(hal_tick_reads <= 6400001U);
        return hal_tick;
    }
    return hal_tick++;
}
#else
uint32_t HAL_GetTick(void) { return 0U; }
#endif

#ifdef CAN_TEST_BXCAN
static bool lose_pclk_on_start;
#define TX_EMPTY (CAN_TSR_TME0 | CAN_TSR_TME1 | CAN_TSR_TME2)
#define COMPLETE2 (CAN_TSR_RQCP0 << 16)
#define SENT2 (CAN_TSR_TXOK0 << 16)
#define ERROR2 (CAN_TSR_TERR0 << 16)
static void mark_bus_off(void) { CAN1->ESR = CAN_ESR_BOFF; }
static void complete(bool sent) { CAN1->TSR = TX_EMPTY | COMPLETE2 | (sent ? SENT2 : ERROR2); }
static void mark_overrun(void) { CAN1->RF0R |= CAN_RF0R_FOVR0; }

void mock_write(volatile uint32_t *reg, uint32_t value)
{
    if (reg == &CAN1->RF0R) {
        if ((value & CAN_RF0R_RFOM0) != 0U) {
            *reg &= ~CAN_RF0R_FMP0;
            if (loss_on_pop) { mark_overrun(); }
            loss_on_pop = false;
        }
        *reg &= ~(value & CAN_RF0R_FOVR0);
        return;
    }
    CHECK(reg == &CAN1->TSR);
    if ((value & COMPLETE2) != 0U) { *reg &= ~(COMPLETE2 | SENT2 | ERROR2); }
    if ((value & CAN_TSR_ABRQ2) != 0U) {
        ++aborts;
        if (complete_at_abort) {
            complete(true);
        } else if (!hold_pending && (*reg & CAN_TSR_TME2) == 0U) {
            *reg = TX_EMPTY | COMPLETE2;
        }
    }
}

int HAL_CAN_Init(CAN_HandleTypeDef *can)
{
    CHECK(can->Instance == CAN1 && (CAN1->MCR & CAN_MCR_INRQ) != 0U);
    CHECK(can->Init.Prescaler == 3U && can->Init.TimeSeg1 == CAN_BS1_10TQ && can->Init.TimeSeg2 == CAN_BS2_3TQ);
    CHECK(can->Init.AutoRetransmission == 0U && can->Init.AutoBusOff == 0U);
    mode = can->Init.Mode;
    CAN1->TSR |= TX_EMPTY;
    return HAL_OK;
}
int HAL_CAN_ConfigFilter(CAN_HandleTypeDef *can, CAN_FilterTypeDef *filter)
{
    (void)can;
    ++config_count;
    CHECK(filter->FilterMaskIdLow == 6U && filter->FilterFIFOAssignment == CAN_FILTER_FIFO0);
    CHECK(filter->FilterMode == CAN_FILTERMODE_IDMASK && filter->SlaveStartFilterBank == 14U);
    filter_id = filter->FilterIdHigh >> 5U;
    filter_mask = filter->FilterMaskIdHigh >> 5U;
    return HAL_OK;
}
int HAL_CAN_Start(CAN_HandleTypeDef *can)
{
    (void)can;
    CAN1->MCR &= ~CAN_MCR_INRQ;
    CAN1->MSR &= ~CAN_MSR_INAK;
    CAN1->ESR = 0U;
    if (lose_pclk_on_start) { pclk1 = 21000000U; }
    return fail_start ? HAL_ERROR : HAL_OK;
}
uint32_t HAL_CAN_GetTxMailboxesFreeLevel(CAN_HandleTypeDef *can)
{
    (void)can;
    return backpressure || (CAN1->TSR & TX_EMPTY) != TX_EMPTY ? 2U : 3U;
}
int HAL_CAN_AddTxMessage(CAN_HandleTypeDef *can, CAN_TxHeaderTypeDef *header, uint8_t *data, uint32_t *mailbox)
{
    (void)can;
    CHECK(header->StdId == 0x205U && header->DLC == 8U && data[0] == 0xa5U);
    CHECK(header->IDE == CAN_ID_STD && header->RTR == CAN_RTR_DATA);
    ++posts;
    *mailbox = CAN_TX_MAILBOX2;
    CAN1->TSR &= ~CAN_TSR_TME2;
    return HAL_OK;
}
int HAL_CAN_AbortTxRequest(CAN_HandleTypeDef *can, uint32_t mask)
{
    (void)can;
    (void)mask;
    CHECK(false);
    return HAL_ERROR;
}

static void post_rx(uint8_t length)
{
    CAN1->RF0R |= 1U;
    CAN1->sFIFOMailBox[0].RIR = (uint32_t)wire.id << CAN_RI0R_STID_Pos;
    CAN1->sFIFOMailBox[0].RDTR = length;
    CAN1->sFIFOMailBox[0].RDLR = wire.data[0];
}
#else
static uint32_t rx_ram[8U * 4U];
static void mark_bus_off(void) { FDCAN1->PSR = FDCAN_PSR_BO; FDCAN1->IR |= FDCAN_IR_BO; }
static void complete(bool sent)
{
    FDCAN1->TXBRP = 0U;
    FDCAN1->TXBTO = sent ? FDCAN_TX_BUFFER0 : 0U;
    FDCAN1->TXBCF = sent ? 0U : FDCAN_TX_BUFFER0;
}
static void mark_overrun(void) { FDCAN1->IR |= FDCAN_IR_RF0L; }

void mock_write(volatile uint32_t *reg, uint32_t value)
{
    if (reg == &FDCAN1->IR) {
        *reg &= ~value;
    } else if (reg == &FDCAN1->RXF0A) {
        CHECK(value == 1U);
        FDCAN1->RXF0S &= ~FDCAN_RXF0S_F0FL;
    } else {
        CHECK(reg == &FDCAN1->TXBCR && value == FDCAN_TX_BUFFER0);
        ++aborts;
        if (FDCAN1->TXBRP != 0U && !hold_pending) {
            complete(complete_at_abort);
            FDCAN1->TXBCF = FDCAN_TX_BUFFER0;
        }
    }
}

int HAL_FDCAN_Init(FDCAN_HandleTypeDef *can)
{
    CHECK(can->Instance == FDCAN1 && can->Init.FrameFormat == FDCAN_FRAME_CLASSIC);
    CHECK(can->Init.NominalPrescaler == 1U && can->Init.NominalTimeSeg1 == 17U && can->Init.NominalTimeSeg2 == 6U);
    CHECK(can->Init.AutoRetransmission == 0U && can->Init.MessageRAMOffset == 0U);
    CHECK(can->Init.StdFiltersNbr == 1U && can->Init.RxFifo0ElmtsNbr == 8U && can->Init.TxFifoQueueElmtsNbr == 1U);
    can->msgRam.RxFIFO0SA = (uintptr_t)rx_ram;
    mode = can->Init.Mode;
    return HAL_OK;
}
int HAL_FDCAN_ConfigFilter(FDCAN_HandleTypeDef *can, FDCAN_FilterTypeDef *filter)
{
    (void)can;
    ++config_count;
    CHECK(filter->IdType == FDCAN_STANDARD_ID && filter->FilterType == FDCAN_FILTER_MASK);
    CHECK(filter->FilterConfig == FDCAN_FILTER_TO_RXFIFO0);
    filter_id = filter->FilterID1;
    filter_mask = filter->FilterID2;
    return HAL_OK;
}
int HAL_FDCAN_ConfigGlobalFilter(FDCAN_HandleTypeDef *can, uint32_t std, uint32_t ext, uint32_t rs, uint32_t re)
{
    (void)can;
    CHECK(std == FDCAN_REJECT && ext == FDCAN_REJECT && rs == FDCAN_REJECT_REMOTE && re == FDCAN_REJECT_REMOTE);
    return HAL_OK;
}
int HAL_FDCAN_ConfigRxFifoOverwrite(FDCAN_HandleTypeDef *can, uint32_t fifo, uint32_t operation)
{
    CHECK(can->Instance == FDCAN1 && fifo == FDCAN_RX_FIFO0 && operation == FDCAN_RX_FIFO_BLOCKING);
    return HAL_OK;
}
int HAL_FDCAN_Start(FDCAN_HandleTypeDef *can)
{
    (void)can;
    pending_start = start_delay;
    if (!pending_start) { FDCAN1->CCCR &= ~FDCAN_CCCR_INIT; }
    FDCAN1->PSR = 0U;
    if (lose_hse_on_start) { RCC->CR &= ~RCC_CR_HSERDY; }
    return fail_start ? HAL_ERROR : HAL_OK;
}
uint32_t HAL_FDCAN_GetRxFifoFillLevel(FDCAN_HandleTypeDef *can, uint32_t fifo)
{
    (void)can;
    CHECK(fifo == FDCAN_RX_FIFO0);
    return FDCAN1->RXF0S & FDCAN_RXF0S_F0FL;
}
int HAL_FDCAN_GetRxMessage(FDCAN_HandleTypeDef *can, uint32_t fifo, FDCAN_RxHeaderTypeDef *header, uint8_t *data)
{
    (void)can;
    CHECK(fifo == FDCAN_RX_FIFO0 && wire.length <= 8U);
    *header = (FDCAN_RxHeaderTypeDef){.Identifier = wire.id, .DataLength = (uint32_t)wire.length << 16U};
    memcpy(data, wire.data, sizeof(wire.data));
    FDCAN1->RXF0S &= ~FDCAN_RXF0S_F0FL;
    if (loss_on_pop) { mark_overrun(); }
    loss_on_pop = false;
    return HAL_OK;
}
uint32_t HAL_FDCAN_GetTxFifoFreeLevel(FDCAN_HandleTypeDef *can)
{
    (void)can;
    return !backpressure && FDCAN1->TXBRP == 0U;
}
int HAL_FDCAN_AddMessageToTxFifoQ(FDCAN_HandleTypeDef *can, FDCAN_TxHeaderTypeDef *header, uint8_t *data)
{
    (void)can;
    CHECK(header->Identifier == 0x205U && header->DataLength == FDCAN_DLC_BYTES_8 && data[0] == 0xa5U);
    CHECK(header->IdType == FDCAN_STANDARD_ID && header->FDFormat == FDCAN_CLASSIC_CAN);
    CHECK(header->TxFrameType == FDCAN_DATA_FRAME && header->BitRateSwitch == FDCAN_BRS_OFF);
    ++posts;
    FDCAN1->TXBRP = FDCAN_TX_BUFFER0;
    FDCAN1->TXBTO = 0U;
    FDCAN1->TXBCF = 0U;
    return HAL_OK;
}
int HAL_FDCAN_AbortTxRequest(FDCAN_HandleTypeDef *can, uint32_t mask)
{
    (void)can;
    (void)mask;
    CHECK(false);
    return HAL_ERROR;
}

static void post_rx(uint8_t length)
{
    wire.length = length;
    FDCAN1->RXF0S = (1U << FDCAN_RXF0S_F0GI_Pos) | 1U;
    rx_ram[5] = (uint32_t)length << 16U;
}
#endif

int main(int argc, char **argv)
{
#ifndef CAN_TEST_BXCAN
    if (argc == 2 && strcmp(argv[1], "legacy_restart_loss") == 0) {
        CHECK(rmec_bench_can.start(false) == RMEC_OK);
        lose_hse_on_start = true;
        CHECK(rmec_bench_can.start(false) == RMEC_ERROR_HARDWARE);
        CHECK((mock_gpio.value & GPIO_PIN_1) == 0U);
        lose_hse_on_start = false;
        RCC->CR |= RCC_CR_HSERDY;
        CHECK(rmec_bench_can.start(false) == RMEC_ERROR_HARDWARE);
        return 0;
    }
    if (argc == 2 && strcmp(argv[1], "frozen_control") == 0) {
        frozen_tick = true;
        FDCAN1->CCCR = FDCAN_CCCR_CSR | FDCAN_CCCR_CSA;
        CHECK(rmec_bench_can.start(false) == RMEC_ERROR_TIMEOUT);
        CHECK(config_count == 0U && mock_gpio.value == 0U && !(FDCAN1->CCCR & FDCAN_CCCR_CSR));
        FDCAN1->CCCR = 0U;
        block_init = true;
        CHECK(rmec_bench_can.start(false) == RMEC_ERROR_TIMEOUT);
        CHECK(config_count == 0U && mock_gpio.value == 0U);
        block_init = frozen_tick = false;
        CHECK(rmec_bench_can.start(false) == RMEC_OK);
        return 0;
    }
    if (argc == 2 && strcmp(argv[1], "legacy_hse_loss") == 0) {
        rmec_can_frame_t input = {.id = 0x123U};
        CHECK(rmec_bench_can.start(false) == RMEC_OK);
        RCC->CR &= ~RCC_CR_HSERDY;
        CHECK(rmec_bench_can.receive(&input) == RMEC_ERROR_HARDWARE && input.id == 0x123U);
        CHECK((mock_gpio.value & GPIO_PIN_1) == 0U);
        RCC->CR |= RCC_CR_HSERDY;
        CHECK(rmec_bench_can.send(&input) == RMEC_ERROR_HARDWARE && posts == 0U);
        CHECK(rmec_bench_can.start(false) == RMEC_ERROR_HARDWARE);
        return 0;
    }
#else
    if (argc == 2 && strcmp(argv[1], "legacy_restart_loss") == 0) {
        CHECK(rmec_bench_can.start(false) == RMEC_OK);
        lose_pclk_on_start = true;
        CHECK(rmec_bench_can.start(false) == RMEC_ERROR_HARDWARE);
        CHECK((mock_gpio.value & GPIO_PIN_1) == 0U);
        lose_pclk_on_start = false;
        pclk1 = 42000000U;
        CHECK(rmec_bench_can.start(false) == RMEC_ERROR_HARDWARE);
        return 0;
    }
    if (argc == 2 && strcmp(argv[1], "legacy_pclk_loss") == 0) {
        rmec_can_frame_t input = {.id = 0x123U};
        CHECK(rmec_bench_can.start(false) == RMEC_OK);
        pclk1 = 21000000U;
        CHECK(rmec_bench_can.receive(&input) == RMEC_ERROR_HARDWARE && input.id == 0x123U);
        CHECK((mock_gpio.value & GPIO_PIN_1) == 0U);
        pclk1 = 42000000U;
        CHECK(rmec_bench_can.send(&input) == RMEC_ERROR_HARDWARE && posts == 0U);
        CHECK(rmec_bench_can.start(false) == RMEC_ERROR_HARDWARE);
        return 0;
    }
#endif
    rmec_can_instance_t dev = {0}, rival = {0};
    rmec_can_config_t config = {.filter_id = 0x200, .filter_mask = 0x7f0, .mode = RMEC_CAN_ACTIVE};
    const rmec_can_frame_t frame = {.id = 0x205, .length = 8, .data = {0xa5}};
    rmec_can_ticket_t ticket;
    rmec_can_tx_result_t tx;
    rmec_can_rx_result_t rx;
    rmec_can_diagnostics_t diag;
    wire = frame;

    CHECK(rmec_board_can1 == &BOARD_BINDING);
    CHECK(rmec_can_instance_init(&dev, rmec_board_can1) == RMEC_OK);
    CHECK(rmec_can_instance_init(&rival, &BOARD_BINDING) == RMEC_ERROR_BUSY);
    CHECK(rmec_bench_can.start(false) == RMEC_ERROR_BUSY && mock_gpio.value == 0U && config_count == 0U);
    fail_start = true;
    CHECK(rmec_can_instance_start(&dev, &config) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_can_instance_diagnostics(&dev, &diag) == RMEC_OK && diag.state == RMEC_CAN_STOPPED);
    CHECK(mock_gpio.value == 0U);
    fail_start = false;
    CHECK(rmec_can_instance_start(&dev, &config) == RMEC_OK && config_count == 2U);
    CHECK(gpio_af == 9U && mock_gpio.value == (GPIO_PIN_0 | GPIO_PIN_1));
    CHECK(filter_id == 0x200U && filter_mask == 0x7f0U && mode == 0U);
    CHECK(rmec_bench_can.send(&frame) == RMEC_ERROR_BUSY && posts == 0U);
    rmec_bench_can.cancel_tx();

    complete(true); /* Stale completion before this owner posts its first request. */
    CHECK(rmec_can_instance_submit(&dev, &frame, 0, 50, &ticket) == RMEC_OK);
    backpressure = true;
    CHECK(rmec_can_instance_service(&dev, 1) == RMEC_OK && posts == 0U);
    backpressure = false;
    CHECK(rmec_can_instance_service(&dev, 2) == RMEC_OK && posts == 1U);
    CHECK(rmec_can_instance_take_tx(&dev, &tx) == RMEC_ERROR_BUSY);
    complete_at_abort = true;
    CHECK(rmec_can_instance_cancel(&dev, ticket, 3) == RMEC_OK);
    CHECK(rmec_can_instance_take_tx(&dev, &tx) == RMEC_OK && tx.outcome == RMEC_CAN_TX_SENT);
    CHECK(tx.link_ack && tx.controller_enqueued && tx.controller_terminal && tx.stop_reason == RMEC_CAN_TX_USER_CANCEL);
    complete_at_abort = false;
    CHECK(rmec_can_instance_submit(&dev, &frame, 4, 50, &ticket) == RMEC_OK);
    CHECK(rmec_can_instance_service(&dev, 5) == RMEC_OK && posts == 2U);
    CHECK(rmec_can_instance_take_tx(&dev, &tx) == RMEC_ERROR_BUSY);
    CHECK(rmec_can_instance_cancel(&dev, ticket, 6) == RMEC_OK);
    CHECK(rmec_can_instance_take_tx(&dev, &tx) == RMEC_OK && !tx.link_ack && tx.controller_terminal);
#ifdef CAN_TEST_BXCAN
    CHECK(tx.outcome == RMEC_CAN_TX_CANCELLED);
#else
    CHECK(tx.outcome == RMEC_CAN_TX_UNCONFIRMED);
#endif
    CHECK(tx.stop_reason == RMEC_CAN_TX_USER_CANCEL);
    CHECK(rmec_can_instance_submit(&dev, &frame, 7, 50, &ticket) == RMEC_OK);
    CHECK(rmec_can_instance_service(&dev, 8) == RMEC_OK && posts == 3U);
    complete(false);
    CHECK(rmec_can_instance_service(&dev, 9) == RMEC_OK && posts == 3U);
    CHECK(rmec_can_instance_take_tx(&dev, &tx) == RMEC_OK && !tx.link_ack);
#ifdef CAN_TEST_BXCAN
    CHECK(tx.outcome == RMEC_CAN_TX_FAILED);
#else
    CHECK(tx.outcome == RMEC_CAN_TX_UNCONFIRMED);
#endif
    CHECK(tx.stop_reason == RMEC_CAN_TX_NO_STOP_REQUEST);

    post_rx(8U);
    CHECK(rmec_bench_can.receive(&rx.frame) == RMEC_ERROR_BUSY);
    CHECK(rmec_can_instance_receive(&dev, &rx) == RMEC_OK && rx.frame.id == frame.id && rx.frame.data[0] == 0xa5U);
    const uint32_t rx_epoch = rx.rx_epoch;
    post_rx(8U);
    mark_overrun();
    CHECK(rmec_can_instance_receive(&dev, &rx) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_can_instance_receive(&dev, &rx) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_can_instance_receive(&dev, &rx) == RMEC_ERROR_NOT_INITIALIZED);
    post_rx(8U);
    loss_on_pop = true;
    CHECK(rmec_can_instance_receive(&dev, &rx) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_can_instance_diagnostics(&dev, &diag) == RMEC_OK && diag.rx_overrun_events == 2U && diag.rx_epoch != rx_epoch);
    CHECK(rmec_can_instance_receive(&dev, &rx) == RMEC_ERROR_NOT_INITIALIZED);
    post_rx(9U);
    CHECK(rmec_can_instance_receive(&dev, &rx) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_can_instance_diagnostics(&dev, &diag) == RMEC_OK && diag.last_fault == RMEC_CAN_RX_INVALID);

    CHECK(rmec_can_instance_submit(&dev, &frame, 10, 50, &ticket) == RMEC_OK);
    CHECK(rmec_can_instance_service(&dev, 11) == RMEC_OK && posts == 4U);
    mark_bus_off();
#ifndef CAN_TEST_BXCAN
    FDCAN1->CCCR |= FDCAN_CCCR_INIT;
#endif
    CHECK(rmec_can_instance_service(&dev, 12) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_can_instance_diagnostics(&dev, &diag) == RMEC_OK && diag.last_fault == RMEC_CAN_BUS_OFF);
    CHECK(diag.state == RMEC_CAN_FAULTED && mock_gpio.value == 0U);
    CHECK(rmec_can_instance_start(&dev, &config) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_can_instance_deinit(&dev) == RMEC_ERROR_BUSY && rmec_bench_can.start(false) == RMEC_ERROR_BUSY);
    CHECK(rmec_can_instance_take_tx(&dev, &tx) == RMEC_OK && tx.stop_reason == RMEC_CAN_TX_BUS_OFF && !tx.link_ack);
    const rmec_can_ticket_t fault_ticket = tx.ticket;
    CHECK(rmec_can_instance_deinit(&dev) == RMEC_ERROR_BUSY);
    CHECK(rmec_can_instance_stop(&dev) == RMEC_OK && rmec_can_instance_deinit(&dev) == RMEC_OK);
    CHECK(rmec_can_instance_init(&dev, &BOARD_BINDING) == RMEC_OK);
    config.mode = RMEC_CAN_INTERNAL_LOOPBACK;
    CHECK(rmec_can_instance_start(&dev, &config) == RMEC_OK && mode == LOOPBACK_MODE && mock_gpio.value == GPIO_PIN_0);
    CHECK(rmec_can_instance_service(&dev, 13) == RMEC_OK && posts == 4U);
    complete(true); /* A previous controller completion must not complete the next request. */
    CHECK(rmec_can_instance_submit(&dev, &frame, 14, 50, &ticket) == RMEC_OK);
    CHECK(ticket.generation != fault_ticket.generation && rmec_can_instance_service(&dev, 15) == RMEC_OK);
    CHECK(posts == 5U && rmec_can_instance_take_tx(&dev, &tx) == RMEC_ERROR_BUSY);
    mark_overrun();
    CHECK(rmec_can_instance_cancel(&dev, fault_ticket, 15) == RMEC_ERROR_NOT_INITIALIZED);
    const rmec_can_ticket_t stale_generation = {.generation = fault_ticket.generation, .request = ticket.request};
    CHECK(rmec_can_instance_cancel(&dev, stale_generation, 15) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_can_instance_service(&dev, 15) == RMEC_ERROR_HARDWARE && posts == 5U);
    CHECK(rmec_can_instance_diagnostics(&dev, &diag) == RMEC_OK && diag.last_fault == RMEC_CAN_RX_OVERRUN);
    CHECK(rmec_can_instance_take_tx(&dev, &tx) == RMEC_ERROR_BUSY);
    complete(true);
    CHECK(rmec_can_instance_stop(&dev) == RMEC_OK);
    CHECK(rmec_can_instance_take_tx(&dev, &tx) == RMEC_OK && tx.outcome == RMEC_CAN_TX_SENT && !tx.link_ack);
    CHECK(tx.ticket.generation == ticket.generation && tx.ticket.request == ticket.request);
    CHECK(rmec_can_instance_deinit(&dev) == RMEC_OK);
    CHECK(rmec_can_instance_init(&dev, &BOARD_BINDING) == RMEC_OK);
    CHECK(rmec_can_instance_start(&dev, &config) == RMEC_OK);
    CHECK(rmec_can_instance_submit(&dev, &frame, 20, 50, &ticket) == RMEC_OK);
#ifdef CAN_TEST_BXCAN
    CAN1->MSR |= CAN_MSR_INAK;
#else
    FDCAN1->CCCR |= FDCAN_CCCR_INIT;
#endif
    CHECK(rmec_can_instance_receive(&dev, &rx) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_can_instance_service(&dev, 21) == RMEC_ERROR_HARDWARE && posts == 5U);
    CHECK(rmec_can_instance_diagnostics(&dev, &diag) == RMEC_OK && diag.state == RMEC_CAN_FAULTED);
    CHECK(mock_gpio.value == 0U && rmec_can_instance_deinit(&dev) == RMEC_ERROR_BUSY);
    CHECK(rmec_can_instance_take_tx(&dev, &tx) == RMEC_OK && tx.outcome == RMEC_CAN_TX_CANCELLED);
    CHECK(diag.last_fault == RMEC_CAN_UNEXPECTED_INIT && tx.stop_reason == RMEC_CAN_TX_CONTROLLER_STOPPED);
    CHECK(!tx.controller_enqueued && !tx.link_ack);
    CHECK(rmec_can_instance_stop(&dev) == RMEC_OK && rmec_can_instance_deinit(&dev) == RMEC_OK);

    config.mode = RMEC_CAN_ACTIVE;
    CHECK(rmec_can_instance_init(&dev, &BOARD_BINDING) == RMEC_OK);
    CHECK(rmec_can_instance_start(&dev, &config) == RMEC_OK);
    CHECK(rmec_can_instance_submit(&dev, &frame, 22, 50, &ticket) == RMEC_OK);
    CHECK(rmec_can_instance_service(&dev, 23) == RMEC_OK && posts == 6U);
    complete(true); /* Stale terminal flags cannot be trusted behind a disabled APB gate. */
    mock_regs.can_clock = 0U;
    const mock_can_regs_t frozen = mock_regs;
    CHECK(rmec_can_instance_service(&dev, 24) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_can_instance_diagnostics(&dev, &diag) == RMEC_OK && diag.state == RMEC_CAN_FAULTED);
    CHECK(diag.last_fault == RMEC_CAN_CLOCK_LOST);
    CHECK((mock_gpio.value & GPIO_PIN_1) == 0U);
    CHECK(rmec_can_instance_take_tx(&dev, &tx) == RMEC_OK && tx.outcome == RMEC_CAN_TX_FAULT);
    CHECK(tx.stop_reason == RMEC_CAN_TX_CONTROLLER_STOPPED && tx.controller_enqueued);
    CHECK(!tx.controller_terminal && !tx.link_ack);
    CHECK(rmec_can_instance_stop(&dev) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_can_instance_deinit(&dev) == RMEC_ERROR_BUSY);
    CHECK(rmec_can_instance_init(&rival, &BOARD_BINDING) == RMEC_ERROR_BUSY);
    CHECK(memcmp(&frozen, &mock_regs, sizeof(frozen)) == 0);
    mock_regs.can_clock = 1U;
    CHECK(rmec_can_instance_stop(&dev) == RMEC_OK && rmec_can_instance_deinit(&dev) == RMEC_OK);

    CHECK(rmec_can_instance_init(&dev, &BOARD_BINDING) == RMEC_OK);
    CHECK(rmec_can_instance_start(&dev, &config) == RMEC_OK);
    post_rx(8U);
    mock_regs.can_clock = 0U;
    rx.frame.id = 0U;
    CHECK(rmec_can_instance_receive(&dev, &rx) == RMEC_ERROR_HARDWARE && rx.frame.id == 0U);
    mock_regs.can_clock = 1U;
    CHECK(rmec_can_instance_stop(&dev) == RMEC_OK && rmec_can_instance_deinit(&dev) == RMEC_OK);
    CHECK(rmec_can_instance_init(&dev, &BOARD_BINDING) == RMEC_OK);
    CHECK(rmec_can_instance_start(&dev, &config) == RMEC_OK);
    CHECK(rmec_can_instance_receive(&dev, &rx) == RMEC_ERROR_BUSY);
    CHECK(rmec_can_instance_stop(&dev) == RMEC_OK && rmec_can_instance_deinit(&dev) == RMEC_OK);
#ifdef CAN_TEST_BXCAN
    /* A changed APB divider leaves the peripheral gate and TXOK readable. */
    CHECK(rmec_can_instance_init(&dev, &BOARD_BINDING) == RMEC_OK);
    CHECK(rmec_can_instance_start(&dev, &config) == RMEC_OK);
    CHECK(rmec_can_instance_submit(&dev, &frame, 25, 50, &ticket) == RMEC_OK);
    CHECK(rmec_can_instance_service(&dev, 26) == RMEC_OK);
    complete(true);
    pclk1 = 21000000U;
    CHECK(rmec_can_instance_service(&dev, 27) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_can_instance_diagnostics(&dev, &diag) == RMEC_OK &&
          diag.last_fault == RMEC_CAN_CLOCK_LOST && diag.state == RMEC_CAN_FAULTED);
    CHECK(rmec_can_instance_take_tx(&dev, &tx) == RMEC_OK && !tx.link_ack &&
          !tx.controller_terminal && tx.outcome == RMEC_CAN_TX_FAULT);
    CHECK((mock_gpio.value & GPIO_PIN_1) == 0U);
    CHECK(rmec_can_instance_stop(&dev) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_can_instance_deinit(&dev) == RMEC_ERROR_BUSY);
    pclk1 = 42000000U;
    CHECK(rmec_can_instance_stop(&dev) == RMEC_OK && rmec_can_instance_deinit(&dev) == RMEC_OK);
#else
    CHECK(rmec_can_instance_init(&dev, &BOARD_BINDING) == RMEC_OK);
    mock_regs.can_clock = 0U;
    lose_hse_on_gate = true;
    CHECK(rmec_can_instance_start(&dev, &config) == RMEC_ERROR_HARDWARE);
    CHECK(mock_regs.can_clock && rmec_can_instance_deinit(&dev) == RMEC_ERROR_BUSY);
    CHECK(rmec_can_instance_init(&rival, &BOARD_BINDING) == RMEC_ERROR_BUSY);
    lose_hse_on_gate = false;
    RCC->CR |= RCC_CR_HSERDY;
    CHECK(rmec_can_instance_stop(&dev) == RMEC_OK && rmec_can_instance_deinit(&dev) == RMEC_OK);
    CHECK(rmec_can_instance_init(&dev, &BOARD_BINDING) == RMEC_OK);
    lose_hse_on_start = true;
    CHECK(rmec_can_instance_start(&dev, &config) == RMEC_ERROR_HARDWARE);
    CHECK((mock_gpio.value & GPIO_PIN_1) == 0U && rmec_can_instance_deinit(&dev) == RMEC_ERROR_BUSY);
    lose_hse_on_start = false;
    RCC->CR |= RCC_CR_HSERDY;
    CHECK(rmec_can_instance_stop(&dev) == RMEC_OK && rmec_can_instance_deinit(&dev) == RMEC_OK);
    /* APB remains readable even when the FDCAN kernel clock is lost. */
    for (unsigned int mux = 0U; mux < 2U; ++mux) {
        CHECK(rmec_can_instance_init(&dev, &BOARD_BINDING) == RMEC_OK);
        CHECK(rmec_can_instance_start(&dev, &config) == RMEC_OK);
        CHECK(rmec_can_instance_submit(&dev, &frame, 25, 50, &ticket) == RMEC_OK);
        CHECK(rmec_can_instance_service(&dev, 26) == RMEC_OK);
        complete(true);
        if (mux) { RCC->D2CCIP1R |= RCC_D2CCIP1R_FDCANSEL; }
        else { RCC->CR &= ~RCC_CR_HSERDY; }
        CHECK(rmec_can_instance_service(&dev, 27) == RMEC_ERROR_HARDWARE);
        CHECK(rmec_can_instance_diagnostics(&dev, &diag) == RMEC_OK &&
              diag.last_fault == RMEC_CAN_CLOCK_LOST && diag.state == RMEC_CAN_FAULTED);
        CHECK(rmec_can_instance_take_tx(&dev, &tx) == RMEC_OK && !tx.link_ack &&
              !tx.controller_terminal && tx.outcome == RMEC_CAN_TX_FAULT);
        CHECK((mock_gpio.value & GPIO_PIN_1) == 0U);
        CHECK(rmec_can_instance_stop(&dev) == RMEC_ERROR_HARDWARE);
        CHECK(rmec_can_instance_deinit(&dev) == RMEC_ERROR_BUSY);
        RCC->CR |= RCC_CR_HSERDY;
        RCC->D2CCIP1R &= ~RCC_D2CCIP1R_FDCANSEL;
        CHECK(rmec_can_instance_stop(&dev) == RMEC_OK && rmec_can_instance_deinit(&dev) == RMEC_OK);
    }
#endif
    const unsigned int posts_before_restart = posts;
    /* A new owner fails before enabling CAN. The previous session's clock
     * must not cause a rollback against an unrelated GPIO configuration. */
    mock_regs.can_clock = 0U;
    mock_gpio.value = GPIO_PIN_0 | GPIO_PIN_1;
    CHECK(rmec_can_instance_init(&rival, &BOARD_BINDING) == RMEC_OK);
#ifdef CAN_TEST_BXCAN
    pclk1 = 21000000U;
    CHECK(rmec_can_instance_start(&rival, &config) == RMEC_ERROR_HARDWARE);
    pclk1 = 42000000U;
    drop_pclk1 = true;
    CHECK(rmec_can_instance_start(&rival, &config) == RMEC_ERROR_HARDWARE);
    drop_pclk1 = false;
    pclk1 = 42000000U;
#else
    RCC->CR &= ~RCC_CR_HSERDY;
    CHECK(rmec_can_instance_start(&rival, &config) == RMEC_ERROR_TIMEOUT);
    frozen_tick = true;
    hal_tick_reads = 0U;
    CHECK(rmec_can_instance_start(&rival, &config) == RMEC_ERROR_TIMEOUT);
    CHECK(hal_tick_reads > 101U);
    frozen_tick = false;
    RCC->CR |= RCC_CR_HSERDY;
#endif
    CHECK(mock_gpio.value == (GPIO_PIN_0 | GPIO_PIN_1) && mock_regs.can_clock == 0U);
    CHECK(rmec_can_instance_diagnostics(&rival, &diag) == RMEC_OK &&
          diag.state == RMEC_CAN_STOPPED && diag.last_fault == RMEC_CAN_START_FAILED);
    CHECK(rmec_can_instance_deinit(&rival) == RMEC_OK);
    mock_gpio.value = 0U;
#ifndef CAN_TEST_BXCAN
    const unsigned int initial_configs = config_count;
    const unsigned int initial_reads = hal_tick_reads;
    RCC->CR &= ~RCC_CR_HSERDY;
    CHECK(rmec_bench_can.start(true) == RMEC_ERROR_TIMEOUT);
    CHECK((RCC->CR & RCC_CR_HSEON) != 0U && hal_tick_reads - initial_reads == 101U);
    CHECK(config_count == initial_configs && mock_gpio.value == 0U);
    RCC->CR |= RCC_CR_HSERDY;
#endif
    CHECK(rmec_bench_can.start(true) == RMEC_OK && rmec_can_instance_init(&dev, &BOARD_BINDING) == RMEC_ERROR_BUSY);
    CHECK(rmec_bench_can.send(&frame) == RMEC_ERROR_NOT_SUPPORTED && posts == posts_before_restart);
    post_rx(15U);
    CHECK(rmec_bench_can.receive(&rx.frame) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_bench_can.receive(&rx.frame) == RMEC_ERROR_BUSY);
    post_rx(8U);
    CHECK(rmec_bench_can.receive(&rx.frame) == RMEC_OK && rx.frame.id == frame.id);

#ifndef CAN_TEST_BXCAN
    start_delay = 100U;
    CHECK(rmec_bench_can.start(false) == RMEC_ERROR_TIMEOUT);
    CHECK((mock_gpio.value & GPIO_PIN_1) == 0U);
    start_delay = 3U;
    CHECK(rmec_bench_can.start(false) == RMEC_OK);
    CHECK(pending_start == 0U);
    post_rx(8U);
    CHECK(rmec_bench_can.receive(&rx.frame) == RMEC_OK && rx.frame.id == frame.id);
    start_delay = 0U;
#endif
    CHECK(rmec_bench_can.start(false) == RMEC_OK);
    post_rx(8U);
#ifdef CAN_TEST_BXCAN
    CAN1->MSR |= CAN_MSR_INAK;
#else
    FDCAN1->CCCR |= FDCAN_CCCR_INIT;
#endif
    rx.frame.id = 0U;
    CHECK(rmec_bench_can.send(&frame) == RMEC_ERROR_HARDWARE && posts == posts_before_restart);
    CHECK(rmec_bench_can.receive(&rx.frame) == RMEC_ERROR_HARDWARE && rx.frame.id == 0U);
    CHECK(rmec_bench_can.start(false) == RMEC_OK);
    post_rx(8U);
    mock_regs.can_clock = 0U;
    const mock_can_regs_t legacy_frozen = mock_regs;
    rx.frame.id = 0U;
    CHECK(rmec_bench_can.receive(&rx.frame) == RMEC_ERROR_HARDWARE && rx.frame.id == 0U);
    CHECK(rmec_bench_can.send(&frame) == RMEC_ERROR_HARDWARE && posts == posts_before_restart);
    rmec_bench_can.cancel_tx();
    CHECK(memcmp(&legacy_frozen, &mock_regs, sizeof(mock_regs)) == 0);
    CHECK((mock_gpio.value & GPIO_PIN_1) == 0U);
    mock_regs.can_clock = 1U;
    CHECK(rmec_bench_can.start(false) == RMEC_ERROR_HARDWARE);
    CHECK((mock_gpio.value & GPIO_PIN_1) == 0U);
    CHECK(rmec_bench_can.receive(&rx.frame) == RMEC_ERROR_HARDWARE && rx.frame.id == 0U);
    CHECK(rmec_bench_can.send(&frame) == RMEC_ERROR_HARDWARE && posts == posts_before_restart);
    return 0;
}
