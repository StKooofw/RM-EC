#include "rmec_can.h"
#include "stm32f4xx_hal.h"
#include "stm32f4xx_hal_can.h"

static CAN_HandleTypeDef controller = {.Instance = CAN1};
static bool silent_mode;

rmec_status_t stm32f407_can1_start(GPIO_TypeDef *gpio, uint32_t pins, uint32_t af, bool silent,
                                 uint16_t id, uint16_t mask)
{
    if (HAL_RCC_GetPCLK1Freq() != 42000000U) { return RMEC_ERROR_HARDWARE; }
    __HAL_RCC_CAN1_CLK_ENABLE();
    controller.Init = (CAN_InitTypeDef){.Prescaler = 3, .Mode = silent ? CAN_MODE_SILENT : CAN_MODE_NORMAL,
        .SyncJumpWidth = CAN_SJW_1TQ, .TimeSeg1 = CAN_BS1_10TQ, .TimeSeg2 = CAN_BS2_3TQ};
    CAN_FilterTypeDef filter = {.FilterIdHigh = (uint32_t)id << 5, .FilterMaskIdHigh = (uint32_t)mask << 5,
        .FilterMaskIdLow = 6, .FilterFIFOAssignment = CAN_FILTER_FIFO0, .FilterMode = CAN_FILTERMODE_IDMASK,
        .FilterScale = CAN_FILTERSCALE_32BIT, .FilterActivation = ENABLE, .SlaveStartFilterBank = 14};
#ifdef RMEC_CAN_INTERNAL_TEST
    /* Request initialization during wake-up with the external RX pad disconnected. */
    CAN1->MCR = (CAN1->MCR & ~CAN_MCR_SLEEP) | CAN_MCR_INRQ;
    controller.Init.Mode = CAN_MODE_SILENT_LOOPBACK;
#else
    /* Connect Board C's RX before the controller leaves sleep. TX remains
     * disconnected until the existing GPIO setup after HAL initialization. */
    GPIO_InitTypeDef input = {.Pin = GPIO_PIN_0, .Mode = GPIO_MODE_AF_PP,
                             .Pull = GPIO_PULLUP, .Alternate = af};
    HAL_GPIO_Init(gpio, &input);
    CAN1->MCR = (CAN1->MCR & ~CAN_MCR_SLEEP) | CAN_MCR_INRQ;
#endif
    if (HAL_CAN_Init(&controller) != HAL_OK || HAL_CAN_ConfigFilter(&controller, &filter) != HAL_OK) {
        return RMEC_ERROR_HARDWARE;
    }
#ifdef RMEC_CAN_INTERNAL_TEST
    /* bxCAN needs a recessive RX level to leave initialization. Only the
     * Board C RX pin is muxed. PD1 (TX) stays disconnected from bxCAN. */
    (void)pins;
    GPIO_InitTypeDef input = {.Pin = GPIO_PIN_0, .Mode = GPIO_MODE_AF_PP,
                             .Pull = GPIO_PULLUP, .Alternate = af};
    HAL_GPIO_Init(gpio, &input);
    silent_mode = false; /* Send is permitted only inside the disconnected controller. */
#else
    GPIO_InitTypeDef settings = {.Pin = pins, .Mode = GPIO_MODE_AF_PP, .Speed = GPIO_SPEED_FREQ_VERY_HIGH, .Alternate = af};
    HAL_GPIO_Init(gpio, &settings);
    silent_mode = silent;
#endif
    return HAL_CAN_Start(&controller) == HAL_OK ? RMEC_OK : RMEC_ERROR_HARDWARE;
}

static bool rx_fault(uint32_t fifo)
{
    if ((fifo & CAN_RF0R_FOVR0) != 0U) {
        WRITE_REG(CAN1->RF0R, CAN_RF0R_FOVR0);
        return true;
    }
    return (CAN1->ESR & CAN_ESR_BOFF) != 0U;
}

rmec_status_t stm32f407_can1_receive(rmec_can_frame_t *frame)
{
    const uint32_t fifo = CAN1->RF0R;
    if (rx_fault(fifo)) { return RMEC_ERROR_HARDWARE; }
    if ((fifo & CAN_RF0R_FMP0) == 0U) { return RMEC_ERROR_BUSY; }
    const uint32_t id = CAN1->sFIFOMailBox[0].RIR;
    const uint32_t length = CAN1->sFIFOMailBox[0].RDTR & CAN_RDT0R_DLC;
    const uint32_t low = CAN1->sFIFOMailBox[0].RDLR, high = CAN1->sFIFOMailBox[0].RDHR;
    /* HAL uses a read-modify-write to release. Writing only RFOM preserves
     * an overrun latched while reading the mailbox. */
    WRITE_REG(CAN1->RF0R, CAN_RF0R_RFOM0);
    if (rx_fault(CAN1->RF0R) || (id & (CAN_RI0R_IDE | CAN_RI0R_RTR)) != 0U || length > 8U) {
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

rmec_status_t stm32f407_can1_send(const rmec_can_frame_t *frame)
{
    if (silent_mode) { return RMEC_ERROR_NOT_SUPPORTED; }
    if ((CAN1->ESR & CAN_ESR_BOFF) != 0U) { return RMEC_ERROR_HARDWARE; }
    if (frame->id > 0x7ffU || frame->length > 8U) { return RMEC_ERROR_INVALID_PARAM; }
    if (HAL_CAN_GetTxMailboxesFreeLevel(&controller) != 3U) { return RMEC_ERROR_BUSY; }
    CAN_TxHeaderTypeDef header = {.StdId = frame->id, .IDE = CAN_ID_STD, .RTR = CAN_RTR_DATA, .DLC = frame->length};
    uint32_t mailbox;
    uint8_t data[8];
    for (unsigned int i = 0; i < 8U; ++i) { data[i] = frame->data[i]; }
    return HAL_CAN_AddTxMessage(&controller, &header, data, &mailbox) == HAL_OK ? RMEC_OK : RMEC_ERROR_HARDWARE;
}

void stm32f407_can1_cancel(void)
{
    (void)HAL_CAN_AbortTxRequest(&controller, CAN_TX_MAILBOX0 | CAN_TX_MAILBOX1 | CAN_TX_MAILBOX2);
}
