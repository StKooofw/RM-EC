#include "can_hal_mock.h"
typedef struct {
    uint32_t FrameFormat, Mode, NominalPrescaler, NominalSyncJumpWidth, NominalTimeSeg1, NominalTimeSeg2,
             DataPrescaler, DataSyncJumpWidth, DataTimeSeg1, DataTimeSeg2, StdFiltersNbr, RxFifo0ElmtsNbr,
             RxFifo0ElmtSize, TxFifoQueueElmtsNbr, TxFifoQueueMode, TxElmtSize, AutoRetransmission, MessageRAMOffset;
} FDCAN_InitTypeDef;
typedef struct {
    mock_can_regs_t *Instance;
    FDCAN_InitTypeDef Init;
    struct { uintptr_t RxFIFO0SA; } msgRam;
} FDCAN_HandleTypeDef;
typedef struct { uint32_t IdType, FilterType, FilterConfig, FilterID1, FilterID2; } FDCAN_FilterTypeDef;
typedef struct { uint32_t Identifier, IdType, RxFrameType, FDFormat, DataLength; } FDCAN_RxHeaderTypeDef;
typedef struct {
    uint32_t Identifier, IdType, TxFrameType, DataLength, ErrorStateIndicator, BitRateSwitch, FDFormat, TxEventFifoControl;
} FDCAN_TxHeaderTypeDef;
#define FDCAN_CCCR_CSA 8U
#define FDCAN_CCCR_CSR 16U
#define RCC_CR_HSEON 1U
#define RCC_CR_HSERDY 2U
#define RCC_D2CCIP1R_FDCANSEL 3U
#define FDCAN_FRAME_CLASSIC 0U
#define FDCAN_MODE_NORMAL 0U
#define FDCAN_MODE_BUS_MONITORING 1U
#define FDCAN_MODE_INTERNAL_LOOPBACK 2U
#define FDCAN_CCCR_INIT 1U
#define FDCAN_RXF0S_F0FL 0x7fU
#define FDCAN_RXF0S_F0GI_Pos 8U
#define FDCAN_RXF0S_F0GI (0x3fU << FDCAN_RXF0S_F0GI_Pos)
#define FDCAN_DATA_BYTES_8 8U
#define FDCAN_TX_FIFO_OPERATION 0U
#define FDCAN_STANDARD_ID 0U
#define FDCAN_FILTER_MASK 2U
#define FDCAN_FILTER_TO_RXFIFO0 1U
#define FDCAN_REJECT 2U
#define FDCAN_REJECT_REMOTE 1U
#define FDCAN_PSR_BO (1U << 7)
#define FDCAN_IR_RF0L (1U << 3)
#define FDCAN_IR_BO (1U << 25)
#define FDCAN_RX_FIFO0 0U
#define FDCAN_RX_FIFO_BLOCKING 0U
#define FDCAN_DATA_FRAME 0U
#define FDCAN_CLASSIC_CAN 0U
#define FDCAN_DLC_BYTES_8 (8U << 16)
#define FDCAN_ESI_ACTIVE 0U
#define FDCAN_BRS_OFF 0U
#define FDCAN_NO_TX_EVENTS 0U
#define FDCAN_TX_BUFFER0 1U
int HAL_FDCAN_Init(FDCAN_HandleTypeDef *can);
int HAL_FDCAN_ConfigFilter(FDCAN_HandleTypeDef *can, FDCAN_FilterTypeDef *filter);
int HAL_FDCAN_ConfigGlobalFilter(FDCAN_HandleTypeDef *can, uint32_t std, uint32_t ext, uint32_t rr_std, uint32_t rr_ext);
int HAL_FDCAN_ConfigRxFifoOverwrite(FDCAN_HandleTypeDef *can, uint32_t fifo, uint32_t operation);
int HAL_FDCAN_Start(FDCAN_HandleTypeDef *can);
uint32_t HAL_FDCAN_GetRxFifoFillLevel(FDCAN_HandleTypeDef *can, uint32_t fifo);
int HAL_FDCAN_GetRxMessage(FDCAN_HandleTypeDef *can, uint32_t fifo, FDCAN_RxHeaderTypeDef *header, uint8_t *data);
uint32_t HAL_FDCAN_GetTxFifoFreeLevel(FDCAN_HandleTypeDef *can);
int HAL_FDCAN_AddMessageToTxFifoQ(FDCAN_HandleTypeDef *can, FDCAN_TxHeaderTypeDef *header, uint8_t *data);
int HAL_FDCAN_AbortTxRequest(FDCAN_HandleTypeDef *can, uint32_t mask);
