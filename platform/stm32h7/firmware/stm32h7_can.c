#include <stddef.h>

#include "rmec_can.h"
#include "stm32h7xx_hal.h"
#include "stm32h7xx_hal_fdcan.h"

#ifdef RMEC_CAN_INSTANCE_ENABLED
#include "stm32h7_can_backend.h"
#endif

static FDCAN_HandleTypeDef controller = {.Instance = FDCAN1};
static bool silent_mode;
/* V1 cannot prove cancellation or FIFO isolation after clock loss. */
static GPIO_TypeDef *legacy_gpio;
static bool legacy_has_tx;
static bool legacy_clock_lost;

static void isolate_tx(GPIO_TypeDef *gpio)
{
    GPIO_InitTypeDef safe = {.Pin = GPIO_PIN_1, .Mode = GPIO_MODE_INPUT, .Pull = GPIO_PULLUP};
    HAL_GPIO_Init(gpio, &safe);
}

static bool controller_clock_ok(void)
{
    const uint32_t hse = RCC_CR_HSEON | RCC_CR_HSERDY;
    return __HAL_RCC_FDCAN_IS_CLK_ENABLED() && (RCC->CR & hse) == hse &&
           (RCC->D2CCIP1R & RCC_D2CCIP1R_FDCANSEL) == 0U;
}

static bool legacy_clock_ok(void)
{
    if (legacy_gpio == NULL || legacy_clock_lost) { return false; }
    if (!controller_clock_ok()) {
        legacy_clock_lost = true;
        if (legacy_has_tx) {
            isolate_tx(legacy_gpio);
        }
        return false;
    }
    return true;
}

/* Bound controller transitions even if the HAL tick stops advancing. */
static rmec_status_t wait_control(uint32_t mask, uint32_t expected)
{
    const uint32_t start = HAL_GetTick();
    for (uint32_t i = 0U; i < 704000U; ++i) {
        if (!controller_clock_ok()) { return RMEC_ERROR_HARDWARE; }
        if ((FDCAN1->CCCR & mask) == expected) { return RMEC_OK; }
        if (HAL_GetTick() - start > 10U) { break; }
    }
    return RMEC_ERROR_TIMEOUT;
}

static rmec_status_t start_controller(GPIO_TypeDef *gpio, uint32_t pins, uint32_t af, bool silent, bool loopback,
                                 uint16_t id, uint16_t mask, bool *clocked)
{
    /* Keep HSI as SYSCLK. Feed only the FDCAN kernel from the board's 24 MHz crystal. */
    RCC->CR |= RCC_CR_HSEON;
    const uint32_t start = HAL_GetTick();
    /* At 64 MHz this many polls cannot precede the normal 100 ms deadline.
     * Bound the wait even when the HAL timebase is suspended. */
    uint32_t remaining = 6400000U;
    while ((RCC->CR & RCC_CR_HSERDY) == 0U) {
        if (remaining == 0U || HAL_GetTick() - start >= 100U) { return RMEC_ERROR_TIMEOUT; }
        --remaining;
    }
    RCC->D2CCIP1R &= ~RCC_D2CCIP1R_FDCANSEL;
    __HAL_RCC_FDCAN_CLK_ENABLE();
    *clocked = true;
    if (!controller_clock_ok()) { return RMEC_ERROR_HARDWARE; }
    FDCAN1->CCCR &= ~FDCAN_CCCR_CSR;
    rmec_status_t status = wait_control(FDCAN_CCCR_CSA, 0U);
    if (status != RMEC_OK) { return status; }
    FDCAN1->CCCR |= FDCAN_CCCR_INIT;
    status = wait_control(FDCAN_CCCR_INIT, FDCAN_CCCR_INIT);
    if (status != RMEC_OK) { return status; }
    controller.Init = (FDCAN_InitTypeDef){.FrameFormat = FDCAN_FRAME_CLASSIC,
        .Mode = silent ? FDCAN_MODE_BUS_MONITORING : FDCAN_MODE_NORMAL,
        .NominalPrescaler = 1, .NominalSyncJumpWidth = 1, .NominalTimeSeg1 = 17, .NominalTimeSeg2 = 6,
        .DataPrescaler = 1, .DataSyncJumpWidth = 1, .DataTimeSeg1 = 1, .DataTimeSeg2 = 1,
        .StdFiltersNbr = 1, .RxFifo0ElmtsNbr = 8, .RxFifo0ElmtSize = FDCAN_DATA_BYTES_8,
        .TxFifoQueueElmtsNbr = 1, .TxFifoQueueMode = FDCAN_TX_FIFO_OPERATION, .TxElmtSize = FDCAN_DATA_BYTES_8};
#ifdef RMEC_CAN_INSTANCE_ENABLED
    if (loopback) { controller.Init.Mode = FDCAN_MODE_INTERNAL_LOOPBACK; }
#else
    (void)loopback;
#endif
    FDCAN_FilterTypeDef filter = {.IdType = FDCAN_STANDARD_ID, .FilterType = FDCAN_FILTER_MASK,
        .FilterConfig = FDCAN_FILTER_TO_RXFIFO0, .FilterID1 = id, .FilterID2 = mask};
    if (HAL_FDCAN_Init(&controller) != HAL_OK || HAL_FDCAN_ConfigFilter(&controller, &filter) != HAL_OK ||
        HAL_FDCAN_ConfigGlobalFilter(&controller, FDCAN_REJECT, FDCAN_REJECT, FDCAN_REJECT_REMOTE,
                                    FDCAN_REJECT_REMOTE) != HAL_OK) {
        return RMEC_ERROR_HARDWARE;
    }
    if (HAL_FDCAN_ConfigRxFifoOverwrite(&controller, FDCAN_RX_FIFO0, FDCAN_RX_FIFO_BLOCKING) != HAL_OK) {
        return RMEC_ERROR_HARDWARE;
    }
    if (!controller_clock_ok()) { return RMEC_ERROR_HARDWARE; }
    GPIO_InitTypeDef settings = {.Pin = pins, .Mode = GPIO_MODE_AF_PP, .Speed = GPIO_SPEED_FREQ_VERY_HIGH, .Alternate = af};
    HAL_GPIO_Init(gpio, &settings);
    silent_mode = silent;
    if (HAL_FDCAN_Start(&controller) != HAL_OK || !controller_clock_ok()) {
        if (!loopback && (pins & GPIO_PIN_1) != 0U) { isolate_tx(gpio); }
        return RMEC_ERROR_HARDWARE;
    }
    return RMEC_OK;
}

rmec_status_t stm32h7_fdcan1_start(GPIO_TypeDef *gpio, uint32_t pins, uint32_t af, bool silent,
                                 uint16_t id, uint16_t mask)
{
    if (legacy_clock_lost || (legacy_gpio != NULL && !legacy_clock_ok())) { return RMEC_ERROR_HARDWARE; }
    bool clocked = false;
    rmec_status_t status = start_controller(gpio, pins, af, silent, false, id, mask, &clocked);
    if (status == RMEC_OK) {
        /* HAL_Start requests exit from INIT without waiting for acknowledgement. */
        status = wait_control(FDCAN_CCCR_INIT, 0U);
        if (status != RMEC_OK && (pins & GPIO_PIN_1) != 0U) { isolate_tx(gpio); }
    }
    if (status == RMEC_OK) {
        legacy_gpio = gpio;
        legacy_has_tx = (pins & GPIO_PIN_1) != 0U;
    } else {
        if ((clocked || legacy_gpio != NULL) && !controller_clock_ok()) { legacy_clock_lost = true; }
        if (legacy_gpio != NULL && legacy_has_tx) { isolate_tx(legacy_gpio); }
        legacy_gpio = NULL;
    }
    return status;
}

static bool controller_stopped(void)
{
    return (FDCAN1->CCCR & FDCAN_CCCR_INIT) != 0U || (FDCAN1->PSR & FDCAN_PSR_BO) != 0U;
}

static bool rx_fault(void)
{
    const uint32_t events = FDCAN1->IR & (FDCAN_IR_RF0L | FDCAN_IR_BO);
    if (events != 0U) {
        WRITE_REG(FDCAN1->IR, events);
        return true;
    }
    return controller_stopped();
}

static uint32_t fifo0_get_index(void)
{
    return (FDCAN1->RXF0S & FDCAN_RXF0S_F0GI) >> FDCAN_RXF0S_F0GI_Pos;
}

static rmec_status_t read_fifo0(rmec_can_frame_t *frame, bool legacy)
{
    if (legacy && rx_fault()) { return RMEC_ERROR_HARDWARE; }
    if (HAL_FDCAN_GetRxFifoFillLevel(&controller, FDCAN_RX_FIFO0) == 0U) {
        return legacy && rx_fault() ? RMEC_ERROR_HARDWARE : RMEC_ERROR_BUSY;
    }
    /* Blocking mode keeps the head stable. HAL would expand DLC 9..15 beyond
     * this element's two header words and eight data bytes. */
    const uint32_t index = fifo0_get_index();
    const volatile uint32_t *fifo = (const volatile uint32_t *)(uintptr_t)controller.msgRam.RxFIFO0SA;
    if (((fifo[index * 4U + 1U] >> 16U) & 0xfU) > 8U) {
        WRITE_REG(FDCAN1->RXF0A, index);
        return RMEC_ERROR_HARDWARE;
    }
    FDCAN_RxHeaderTypeDef header;
    uint8_t data[64];
    if (HAL_FDCAN_GetRxMessage(&controller, FDCAN_RX_FIFO0, &header, data) != HAL_OK || (legacy && rx_fault()) ||
        header.IdType != FDCAN_STANDARD_ID || header.RxFrameType != FDCAN_DATA_FRAME ||
        header.FDFormat != FDCAN_CLASSIC_CAN || header.DataLength > FDCAN_DLC_BYTES_8) {
        return RMEC_ERROR_HARDWARE;
    }
    frame->id = (uint16_t)header.Identifier;
    frame->length = (uint8_t)(header.DataLength >> 16);
    for (unsigned int i = 0; i < frame->length; ++i) { frame->data[i] = data[i]; }
    return RMEC_OK;
}

rmec_status_t stm32h7_fdcan1_receive(rmec_can_frame_t *frame)
{
    if (!legacy_clock_ok()) { return RMEC_ERROR_HARDWARE; }
    return read_fifo0(frame, true);
}

static rmec_status_t send_frame(const rmec_can_frame_t *frame)
{
    if (silent_mode) { return RMEC_ERROR_NOT_SUPPORTED; }
    if (controller_stopped()) { return RMEC_ERROR_HARDWARE; }
    if (frame->id > 0x7ffU || frame->length > 8U) { return RMEC_ERROR_INVALID_PARAM; }
    if (HAL_FDCAN_GetTxFifoFreeLevel(&controller) == 0U) { return RMEC_ERROR_BUSY; }
    FDCAN_TxHeaderTypeDef header = {.Identifier = frame->id, .IdType = FDCAN_STANDARD_ID,
        .TxFrameType = FDCAN_DATA_FRAME, .DataLength = (uint32_t)frame->length << 16,
        .ErrorStateIndicator = FDCAN_ESI_ACTIVE, .BitRateSwitch = FDCAN_BRS_OFF, .FDFormat = FDCAN_CLASSIC_CAN,
        .TxEventFifoControl = FDCAN_NO_TX_EVENTS};
    uint8_t data[8];
    for (unsigned int i = 0; i < 8U; ++i) { data[i] = frame->data[i]; }
    return HAL_FDCAN_AddMessageToTxFifoQ(&controller, &header, data) == HAL_OK ? RMEC_OK : RMEC_ERROR_HARDWARE;
}

rmec_status_t stm32h7_fdcan1_send(const rmec_can_frame_t *frame)
{
    if (!legacy_clock_ok()) { return RMEC_ERROR_HARDWARE; }
    return send_frame(frame);
}

void stm32h7_fdcan1_cancel(void)
{
    if (!legacy_clock_ok()) { return; }
    (void)HAL_FDCAN_AbortTxRequest(&controller, FDCAN_TX_BUFFER0);
}

#ifdef RMEC_CAN_INSTANCE_ENABLED
static rmec_status_t start_instance(void *context, const rmec_can_config_t *config)
{
    stm32h7_fdcan1_context_t *can = context;
    /* Rollback only covers resources touched by this start attempt. */
    can->clocked = false;
#ifdef RMEC_DM_LISTEN
    if (config->mode == RMEC_CAN_ACTIVE) { return RMEC_ERROR_NOT_SUPPORTED; }
#endif
    __HAL_RCC_GPIOD_CLK_ENABLE();
    const uint32_t pins = config->mode == RMEC_CAN_ACTIVE ? GPIO_PIN_0 | GPIO_PIN_1 : GPIO_PIN_0;
    const rmec_status_t started = start_controller(can->gpio, pins, can->af, config->mode == RMEC_CAN_SILENT,
                                                  config->mode == RMEC_CAN_INTERNAL_LOOPBACK, config->filter_id,
                                                  config->filter_mask, &can->clocked);
    if (started != RMEC_OK) { return started; }
    /* HAL_Start only requests the transition. Clearing INIT also initiates
     * hardware bus-off recovery. Do not start a generation until both finish. */
    for (uint32_t polls = 0U; polls < 200000U; ++polls) {
        if (!controller_clock_ok()) { return RMEC_ERROR_HARDWARE; }
        if ((FDCAN1->CCCR & FDCAN_CCCR_INIT) == 0U && (FDCAN1->PSR & FDCAN_PSR_BO) == 0U) {
            WRITE_REG(FDCAN1->IR, FDCAN_IR_BO);
            return RMEC_OK;
        }
    }
    return RMEC_ERROR_TIMEOUT;
}

static bool quiesce_instance(void *context)
{
    const stm32h7_fdcan1_context_t *can = context;
    if (!can->clocked) { return true; }
    const bool enabled = __HAL_RCC_FDCAN_IS_CLK_ENABLED();
    if (enabled) {
        FDCAN1->IE = 0U;
        FDCAN1->ILE = 0U;
        WRITE_REG(FDCAN1->TXBCR, FDCAN_TX_BUFFER0);
        SET_BIT(FDCAN1->CCCR, FDCAN_CCCR_INIT);
    }
    isolate_tx(can->gpio);
    /* Request abort while APB is available, but do not trust frozen status. */
    if (!controller_clock_ok()) { return false; }
    for (uint32_t polls = 0U; polls < 200000U; ++polls) {
        if ((FDCAN1->CCCR & FDCAN_CCCR_INIT) != 0U && (FDCAN1->TXBRP & FDCAN_TX_BUFFER0) == 0U) {
            for (unsigned int i = 0U; i < 8U && (FDCAN1->RXF0S & FDCAN_RXF0S_F0FL) != 0U; ++i) {
                WRITE_REG(FDCAN1->RXF0A, fifo0_get_index());
            }
            WRITE_REG(FDCAN1->IR, FDCAN_IR_RF0L | FDCAN_IR_BO);
            HAL_GPIO_DeInit(can->gpio, GPIO_PIN_0);
            return controller_clock_ok() && (FDCAN1->RXF0S & FDCAN_RXF0S_F0FL) == 0U;
        }
    }
    return false;
}

static unsigned int instance_events(void *context)
{
    if (!controller_clock_ok()) { return RMEC_CAN_HW_CLOCK_LOST; }
    (void)context;
    const uint32_t ir = FDCAN1->IR;
    unsigned int events = ((ir & FDCAN_IR_BO) != 0U || (FDCAN1->PSR & FDCAN_PSR_BO) != 0U)
                              ? RMEC_CAN_HW_BUS_OFF : 0U;
    if ((ir & FDCAN_IR_RF0L) != 0U) {
        WRITE_REG(FDCAN1->IR, FDCAN_IR_RF0L);
        events |= RMEC_CAN_HW_RX_OVERRUN;
    }
    if ((FDCAN1->CCCR & FDCAN_CCCR_INIT) != 0U) { events |= RMEC_CAN_HW_INIT; }
    return events;
}

static rmec_status_t instance_receive(void *context, rmec_can_frame_t *frame)
{
    (void)context;
    return read_fifo0(frame, false);
}

static rmec_status_t instance_enqueue(void *context, const rmec_can_frame_t *frame)
{
    (void)context;
    return send_frame(frame);
}

static rmec_can_hw_tx_t instance_tx_state(void *context)
{
    if (!controller_clock_ok()) { return RMEC_CAN_HW_PENDING; }
    (void)context;
    if ((FDCAN1->TXBRP & FDCAN_TX_BUFFER0) != 0U) { return RMEC_CAN_HW_PENDING; }
    if ((FDCAN1->TXBTO & FDCAN_TX_BUFFER0) != 0U) { return RMEC_CAN_HW_SENT; }
    /* DAR can set TXBCF on a failed attempt, even without software cancellation. */
    if ((FDCAN1->TXBCF & FDCAN_TX_BUFFER0) != 0U) {
        return (FDCAN1->TXBTO & FDCAN_TX_BUFFER0) != 0U ? RMEC_CAN_HW_SENT : RMEC_CAN_HW_UNCONFIRMED;
    }
    return RMEC_CAN_HW_PENDING;
}

static void instance_abort(void *context)
{
    (void)context;
    WRITE_REG(FDCAN1->TXBCR, FDCAN_TX_BUFFER0);
}

const rmec_can_backend_t stm32h7_fdcan1_backend = {
    .start = start_instance, .quiesce = quiesce_instance, .events = instance_events, .receive = instance_receive,
    .enqueue = instance_enqueue, .tx_state = instance_tx_state, .abort = instance_abort,
};
#endif
