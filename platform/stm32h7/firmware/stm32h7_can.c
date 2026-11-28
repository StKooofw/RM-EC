#include "rmec_can.h"
#include "stm32h7xx_hal.h"
#include "stm32h7xx_hal_fdcan.h"

static FDCAN_HandleTypeDef controller = {.Instance = FDCAN1};
static bool silent_mode;

rmec_status_t stm32h7_fdcan1_start(GPIO_TypeDef *gpio, uint32_t pins, uint32_t af, bool silent,
                                 uint16_t id, uint16_t mask)
{
    /* Keep HSI as SYSCLK. Feed only the FDCAN kernel from the board's 24 MHz crystal. */
    RCC->CR |= RCC_CR_HSEON;
    uint32_t start = HAL_GetTick();
    while ((RCC->CR & RCC_CR_HSERDY) == 0U) {
        if (HAL_GetTick() - start >= 100U) { return RMEC_ERROR_TIMEOUT; }
    }
    RCC->D2CCIP1R &= ~RCC_D2CCIP1R_FDCANSEL;
    __HAL_RCC_FDCAN_CLK_ENABLE();
    controller.Init = (FDCAN_InitTypeDef){.FrameFormat = FDCAN_FRAME_CLASSIC,
        .Mode = silent ? FDCAN_MODE_BUS_MONITORING : FDCAN_MODE_NORMAL,
        .NominalPrescaler = 1, .NominalSyncJumpWidth = 1, .NominalTimeSeg1 = 17, .NominalTimeSeg2 = 6,
        .DataPrescaler = 1, .DataSyncJumpWidth = 1, .DataTimeSeg1 = 1, .DataTimeSeg2 = 1,
        .StdFiltersNbr = 1, .RxFifo0ElmtsNbr = 8, .RxFifo0ElmtSize = FDCAN_DATA_BYTES_8,
        .TxFifoQueueElmtsNbr = 1, .TxFifoQueueMode = FDCAN_TX_FIFO_OPERATION, .TxElmtSize = FDCAN_DATA_BYTES_8};
    FDCAN_FilterTypeDef filter = {.IdType = FDCAN_STANDARD_ID, .FilterType = FDCAN_FILTER_MASK,
        .FilterConfig = FDCAN_FILTER_TO_RXFIFO0, .FilterID1 = id, .FilterID2 = mask};
    if (HAL_FDCAN_Init(&controller) != HAL_OK || HAL_FDCAN_ConfigFilter(&controller, &filter) != HAL_OK ||
        HAL_FDCAN_ConfigGlobalFilter(&controller, FDCAN_REJECT, FDCAN_REJECT, FDCAN_REJECT_REMOTE,
                                    FDCAN_REJECT_REMOTE) != HAL_OK) {
        return RMEC_ERROR_HARDWARE;
    }
    GPIO_InitTypeDef settings = {.Pin = pins, .Mode = GPIO_MODE_AF_PP, .Speed = GPIO_SPEED_FREQ_VERY_HIGH, .Alternate = af};
    HAL_GPIO_Init(gpio, &settings);
    silent_mode = silent;
    return HAL_FDCAN_Start(&controller) == HAL_OK ? RMEC_OK : RMEC_ERROR_HARDWARE;
}

static bool rx_fault(void)
{
    const uint32_t events = FDCAN1->IR & (FDCAN_IR_RF0L | FDCAN_IR_BO);
    if (events != 0U) {
        WRITE_REG(FDCAN1->IR, events);
        return true;
    }
    return (FDCAN1->PSR & FDCAN_PSR_BO) != 0U;
}

rmec_status_t stm32h7_fdcan1_receive(rmec_can_frame_t *frame)
{
    if (rx_fault()) { return RMEC_ERROR_HARDWARE; }
    if (HAL_FDCAN_GetRxFifoFillLevel(&controller, FDCAN_RX_FIFO0) == 0U) {
        return rx_fault() ? RMEC_ERROR_HARDWARE : RMEC_ERROR_BUSY;
    }
    FDCAN_RxHeaderTypeDef header;
    /* HAL decodes the hardware DLC before the application checks Classical format. */
    uint8_t data[64];
    if (HAL_FDCAN_GetRxMessage(&controller, FDCAN_RX_FIFO0, &header, data) != HAL_OK || rx_fault() ||
        header.IdType != FDCAN_STANDARD_ID || header.RxFrameType != FDCAN_DATA_FRAME ||
        header.FDFormat != FDCAN_CLASSIC_CAN || header.DataLength > FDCAN_DLC_BYTES_8) {
        return RMEC_ERROR_HARDWARE;
    }
    frame->id = (uint16_t)header.Identifier;
    frame->length = (uint8_t)(header.DataLength >> 16);
    for (unsigned int i = 0; i < frame->length; ++i) { frame->data[i] = data[i]; }
    return RMEC_OK;
}

rmec_status_t stm32h7_fdcan1_send(const rmec_can_frame_t *frame)
{
    if (silent_mode) { return RMEC_ERROR_NOT_SUPPORTED; }
    if ((FDCAN1->PSR & FDCAN_PSR_BO) != 0U) { return RMEC_ERROR_HARDWARE; }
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

void stm32h7_fdcan1_cancel(void)
{
    (void)HAL_FDCAN_AbortTxRequest(&controller, FDCAN_TX_BUFFER0);
}
