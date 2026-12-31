#include <stddef.h>
#include "rmec_can.h"
#include "stm32f4xx_hal.h"
#include "stm32f4xx_hal_can.h"

#ifdef RMEC_CAN_INSTANCE_ENABLED
#include "stm32f407_can_backend.h"
#endif

static CAN_HandleTypeDef controller = {.Instance = CAN1};
static bool silent_mode;
/* V1 cannot prove cancellation or FIFO isolation after an APB clock loss. */
static GPIO_TypeDef *legacy_gpio;
static bool legacy_has_tx;
static bool legacy_clock_lost;

static void isolate_tx(GPIO_TypeDef *gpio)
{
    GPIO_InitTypeDef safe = {.Pin = GPIO_PIN_1, .Mode = GPIO_MODE_INPUT, .Pull = GPIO_PULLUP};
    HAL_GPIO_Init(gpio, &safe);
}

/* The fixed bit timing is valid only at the configured APB1 rate. */
static bool clock_ok(void)
{
    return __HAL_RCC_CAN1_IS_CLK_ENABLED() && HAL_RCC_GetPCLK1Freq() == 42000000U;
}

static bool legacy_clock_ok(void)
{
    if (legacy_gpio == NULL || legacy_clock_lost) { return false; }
    if (!clock_ok()) {
        legacy_clock_lost = true;
        if (legacy_has_tx) {
            isolate_tx(legacy_gpio);
        }
        return false;
    }
    return true;
}

static rmec_status_t start_controller(GPIO_TypeDef *gpio, uint32_t pins, uint32_t af, bool silent, bool loopback,
                                 uint16_t id, uint16_t mask, bool *clocked)
{
    if (HAL_RCC_GetPCLK1Freq() != 42000000U) { return RMEC_ERROR_HARDWARE; }
    __HAL_RCC_CAN1_CLK_ENABLE();
    *clocked = true;
    if (!clock_ok()) { return RMEC_ERROR_HARDWARE; }
    controller.Init = (CAN_InitTypeDef){.Prescaler = 3, .Mode = silent ? CAN_MODE_SILENT : CAN_MODE_NORMAL,
        .SyncJumpWidth = CAN_SJW_1TQ, .TimeSeg1 = CAN_BS1_10TQ, .TimeSeg2 = CAN_BS2_3TQ};
    CAN_FilterTypeDef filter = {.FilterIdHigh = (uint32_t)id << 5, .FilterMaskIdHigh = (uint32_t)mask << 5,
        .FilterMaskIdLow = 6, .FilterFIFOAssignment = CAN_FILTER_FIFO0, .FilterMode = CAN_FILTERMODE_IDMASK,
        .FilterScale = CAN_FILTERSCALE_32BIT, .FilterActivation = ENABLE, .SlaveStartFilterBank = 14};
    GPIO_InitTypeDef input = {.Pin = GPIO_PIN_0, .Mode = GPIO_MODE_AF_PP,
                             .Pull = GPIO_PULLUP, .Alternate = af};
    /* Normal operation needs a recessive RX pad before bxCAN leaves Sleep. */
    if (!loopback) { HAL_GPIO_Init(gpio, &input); }
    CAN1->MCR = (CAN1->MCR & ~CAN_MCR_SLEEP) | CAN_MCR_INRQ;
#if defined(RMEC_CAN_INSTANCE_ENABLED) || defined(RMEC_CAN_INTERNAL_TEST)
    if (loopback) { controller.Init.Mode = CAN_MODE_SILENT_LOOPBACK; }
#endif
    if (HAL_CAN_Init(&controller) != HAL_OK || HAL_CAN_ConfigFilter(&controller, &filter) != HAL_OK) {
        return RMEC_ERROR_HARDWARE;
    }
    if (loopback) {
        HAL_GPIO_Init(gpio, &input);
    } else {
        GPIO_InitTypeDef settings = {.Pin = pins, .Mode = GPIO_MODE_AF_PP,
                                     .Speed = GPIO_SPEED_FREQ_VERY_HIGH, .Alternate = af};
        HAL_GPIO_Init(gpio, &settings);
    }
    silent_mode = silent && !loopback;
    if (HAL_CAN_Start(&controller) != HAL_OK || !clock_ok()) {
        if (!loopback && (pins & GPIO_PIN_1) != 0U) { isolate_tx(gpio); }
        return RMEC_ERROR_HARDWARE;
    }
    return RMEC_OK;
}

rmec_status_t stm32f407_can1_start(GPIO_TypeDef *gpio, uint32_t pins, uint32_t af, bool silent,
                                 uint16_t id, uint16_t mask)
{
#ifdef RMEC_CAN_INTERNAL_TEST
    const bool loopback = true;
#else
    const bool loopback = false;
#endif
    if (legacy_clock_lost || (legacy_gpio != NULL && !legacy_clock_ok())) { return RMEC_ERROR_HARDWARE; }
    bool clocked = false;
    const rmec_status_t status = start_controller(gpio, pins, af, silent, loopback, id, mask, &clocked);
    if (status == RMEC_OK) {
        legacy_gpio = gpio;
        legacy_has_tx = !loopback && (pins & GPIO_PIN_1) != 0U;
    } else {
        if ((clocked || legacy_gpio != NULL) && !clock_ok()) { legacy_clock_lost = true; }
        if (legacy_gpio != NULL && legacy_has_tx) { isolate_tx(legacy_gpio); }
        legacy_gpio = NULL;
    }
    return status;
}

static bool controller_stopped(void)
{
    return (CAN1->MSR & CAN_MSR_INAK) != 0U || (CAN1->ESR & CAN_ESR_BOFF) != 0U;
}

static bool rx_fault(uint32_t fifo)
{
    if ((fifo & CAN_RF0R_FOVR0) != 0U) {
        WRITE_REG(CAN1->RF0R, CAN_RF0R_FOVR0);
        return true;
    }
    return controller_stopped();
}

static rmec_status_t read_fifo0(rmec_can_frame_t *frame, bool legacy)
{
    const uint32_t fifo = CAN1->RF0R;
    if (legacy && rx_fault(fifo)) { return RMEC_ERROR_HARDWARE; }
    if ((fifo & CAN_RF0R_FMP0) == 0U) { return RMEC_ERROR_BUSY; }
    const uint32_t id = CAN1->sFIFOMailBox[0].RIR;
    const uint32_t length = CAN1->sFIFOMailBox[0].RDTR & CAN_RDT0R_DLC;
    const uint32_t low = CAN1->sFIFOMailBox[0].RDLR, high = CAN1->sFIFOMailBox[0].RDHR;
    /* HAL uses a read-modify-write to release. Writing only RFOM preserves
     * an overrun latched while reading the mailbox. */
    WRITE_REG(CAN1->RF0R, CAN_RF0R_RFOM0);
    if ((legacy && rx_fault(CAN1->RF0R)) || (id & (CAN_RI0R_IDE | CAN_RI0R_RTR)) != 0U || length > 8U) {
        return RMEC_ERROR_HARDWARE;
    }
    frame->id = (uint16_t)(id >> CAN_RI0R_STID_Pos);
    frame->length = (uint8_t)length;
    for (unsigned int i = 0; i < 4U; ++i) {
        frame->data[i] = (uint8_t)(low >> (i * 8U));
        frame->data[i + 4U] = (uint8_t)(high >> (i * 8U));
    }
    return RMEC_OK;
}

static rmec_status_t send_frame(const rmec_can_frame_t *frame, uint32_t *mailbox)
{
    if (silent_mode) { return RMEC_ERROR_NOT_SUPPORTED; }
    if (controller_stopped()) { return RMEC_ERROR_HARDWARE; }
    if (frame->id > 0x7ffU || frame->length > 8U) { return RMEC_ERROR_INVALID_PARAM; }
    if (HAL_CAN_GetTxMailboxesFreeLevel(&controller) != 3U) { return RMEC_ERROR_BUSY; }
    CAN_TxHeaderTypeDef header = {.StdId = frame->id, .IDE = CAN_ID_STD, .RTR = CAN_RTR_DATA, .DLC = frame->length};
    uint8_t data[8];
    for (unsigned int i = 0; i < 8U; ++i) { data[i] = frame->data[i]; }
    return HAL_CAN_AddTxMessage(&controller, &header, data, mailbox) == HAL_OK ? RMEC_OK : RMEC_ERROR_HARDWARE;
}

rmec_status_t stm32f407_can1_receive(rmec_can_frame_t *frame)
{
    if (!legacy_clock_ok()) { return RMEC_ERROR_HARDWARE; }
    return read_fifo0(frame, true);
}

rmec_status_t stm32f407_can1_send(const rmec_can_frame_t *frame)
{
    if (!legacy_clock_ok()) { return RMEC_ERROR_HARDWARE; }
    uint32_t mailbox;
    return send_frame(frame, &mailbox);
}

void stm32f407_can1_cancel(void)
{
    if (!legacy_clock_ok()) { return; }
    (void)HAL_CAN_AbortTxRequest(&controller, CAN_TX_MAILBOX0 | CAN_TX_MAILBOX1 | CAN_TX_MAILBOX2);
}

#ifdef RMEC_CAN_INSTANCE_ENABLED
#define TX_EMPTY (CAN_TSR_TME0 | CAN_TSR_TME1 | CAN_TSR_TME2)
#define TX_COMPLETE (CAN_TSR_RQCP0 | CAN_TSR_RQCP1 | CAN_TSR_RQCP2)
#define TX_ABORT (CAN_TSR_ABRQ0 | CAN_TSR_ABRQ1 | CAN_TSR_ABRQ2)

static rmec_status_t start_instance(void *context, const rmec_can_config_t *config)
{
    stm32f407_can1_context_t *can = context;
    /* Rollback only covers resources touched by this start attempt. */
    can->clocked = false;
#if defined(RMEC_CAN_INTERNAL_TEST) || defined(RMEC_CAN_CAPTURE) || defined(RMEC_DM_LISTEN)
    if (config->mode == RMEC_CAN_ACTIVE) { return RMEC_ERROR_NOT_SUPPORTED; }
#endif
    if (HAL_RCC_GetPCLK1Freq() != 42000000U) { return RMEC_ERROR_HARDWARE; }
    __HAL_RCC_GPIOD_CLK_ENABLE();
    can->tx_mailbox = 0U;
    const uint32_t pins = config->mode == RMEC_CAN_ACTIVE ? GPIO_PIN_0 | GPIO_PIN_1 : GPIO_PIN_0;
    const rmec_status_t started = start_controller(can->gpio, pins, can->af, config->mode == RMEC_CAN_SILENT,
                                                   config->mode == RMEC_CAN_INTERNAL_LOOPBACK, config->filter_id,
                                                   config->filter_mask, &can->clocked);
    if (started != RMEC_OK) { return started; }
    for (uint32_t polls = 0U; polls < 200000U; ++polls) {
        if (!clock_ok()) { return RMEC_ERROR_HARDWARE; }
        if ((CAN1->ESR & CAN_ESR_BOFF) == 0U) { return RMEC_OK; }
    }
    return RMEC_ERROR_TIMEOUT;
}

static bool quiesce_instance(void *context)
{
    const stm32f407_can1_context_t *can = context;
    if (!can->clocked) { return true; }
    const bool enabled = clock_ok();
    if (enabled) {
        CAN1->IER = 0U;
        WRITE_REG(CAN1->TSR, TX_ABORT);
        CAN1->MCR = (CAN1->MCR & ~CAN_MCR_SLEEP) | CAN_MCR_INRQ;
    }
    isolate_tx(can->gpio);
    if (!enabled) { return false; }
    for (uint32_t polls = 0U; polls < 200000U; ++polls) {
        if ((CAN1->MSR & CAN_MSR_INAK) != 0U && (CAN1->TSR & TX_EMPTY) == TX_EMPTY) {
            for (unsigned int i = 0U; i < 3U && (CAN1->RF0R & CAN_RF0R_FMP0) != 0U; ++i) {
                WRITE_REG(CAN1->RF0R, CAN_RF0R_RFOM0);
            }
            WRITE_REG(CAN1->RF0R, CAN_RF0R_FOVR0);
            HAL_GPIO_DeInit(can->gpio, GPIO_PIN_0);
            return (CAN1->RF0R & CAN_RF0R_FMP0) == 0U;
        }
    }
    return false;
}

static unsigned int instance_events(void *context)
{
    if (!clock_ok()) { return RMEC_CAN_HW_CLOCK_LOST; }
    (void)context;
    unsigned int events = (CAN1->ESR & CAN_ESR_BOFF) != 0U ? RMEC_CAN_HW_BUS_OFF : 0U;
    if ((CAN1->RF0R & CAN_RF0R_FOVR0) != 0U) {
        WRITE_REG(CAN1->RF0R, CAN_RF0R_FOVR0);
        events |= RMEC_CAN_HW_RX_OVERRUN;
    }
    if ((CAN1->MSR & CAN_MSR_INAK) != 0U) { events |= RMEC_CAN_HW_INIT; }
    return events;
}

static rmec_status_t instance_receive(void *context, rmec_can_frame_t *frame)
{
    (void)context;
    return read_fifo0(frame, false);
}

static rmec_status_t instance_enqueue(void *context, const rmec_can_frame_t *frame)
{
    stm32f407_can1_context_t *can = context;
    if (HAL_CAN_GetTxMailboxesFreeLevel(&controller) != 3U) { return RMEC_ERROR_BUSY; }
    WRITE_REG(CAN1->TSR, TX_COMPLETE);
    can->abort_requested = false;
    return send_frame(frame, &can->tx_mailbox);
}

static uint32_t mailbox_shift(uint32_t mailbox)
{
    return mailbox == CAN_TX_MAILBOX2 ? 16U : (mailbox == CAN_TX_MAILBOX1 ? 8U : 0U);
}

static rmec_can_hw_tx_t instance_tx_state(void *context)
{
    if (!clock_ok()) { return RMEC_CAN_HW_PENDING; }
    const stm32f407_can1_context_t *can = context;
    const uint32_t bits = CAN1->TSR >> mailbox_shift(can->tx_mailbox);
    if ((bits & CAN_TSR_RQCP0) == 0U) { return RMEC_CAN_HW_PENDING; }
    if ((bits & CAN_TSR_TXOK0) != 0U) { return RMEC_CAN_HW_SENT; }
    if ((bits & (CAN_TSR_ALST0 | CAN_TSR_TERR0)) != 0U) { return RMEC_CAN_HW_FAILED; }
    return can->abort_requested ? RMEC_CAN_HW_CANCELLED : RMEC_CAN_HW_UNCONFIRMED;
}

static void instance_abort(void *context)
{
    stm32f407_can1_context_t *can = context;
    can->abort_requested = true;
    /* A read-modify-write here could acknowledge a concurrent RQCP/TXOK. */
    WRITE_REG(CAN1->TSR, CAN_TSR_ABRQ0 << mailbox_shift(can->tx_mailbox));
}

const rmec_can_backend_t stm32f407_can1_backend = {
    .start = start_instance, .quiesce = quiesce_instance, .events = instance_events, .receive = instance_receive,
    .enqueue = instance_enqueue, .tx_state = instance_tx_state, .abort = instance_abort,
};
#endif
