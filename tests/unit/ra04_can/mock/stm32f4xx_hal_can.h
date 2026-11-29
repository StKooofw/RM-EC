#include "can_hal_mock.h"
typedef struct { uint32_t Prescaler, Mode, SyncJumpWidth, TimeSeg1, TimeSeg2, AutoRetransmission, AutoBusOff; } CAN_InitTypeDef;
typedef struct { mock_can_regs_t *Instance; CAN_InitTypeDef Init; } CAN_HandleTypeDef;
typedef struct {
    uint32_t FilterIdHigh, FilterMaskIdHigh, FilterMaskIdLow, FilterFIFOAssignment,
             FilterMode, FilterScale, FilterActivation, SlaveStartFilterBank;
} CAN_FilterTypeDef;
typedef struct { uint32_t StdId, IDE, RTR, DLC; } CAN_RxHeaderTypeDef, CAN_TxHeaderTypeDef;
#define CAN_MODE_NORMAL 0U
#define CAN_MODE_SILENT 1U
#define CAN_MODE_SILENT_LOOPBACK 3U
#define CAN_MSR_INAK 1U
#define CAN_TSR_RQCP0 (1U << 0)
#define CAN_TSR_TXOK0 (1U << 1)
#define CAN_TSR_ALST0 (1U << 2)
#define CAN_TSR_TERR0 (1U << 3)
#define CAN_TSR_ABRQ0 (1U << 7)
#define CAN_TSR_RQCP1 (CAN_TSR_RQCP0 << 8)
#define CAN_TSR_RQCP2 (CAN_TSR_RQCP0 << 16)
#define CAN_TSR_ABRQ1 (CAN_TSR_ABRQ0 << 8)
#define CAN_TSR_ABRQ2 (CAN_TSR_ABRQ0 << 16)
#define CAN_TSR_TME0 (1U << 26)
#define CAN_TSR_TME1 (1U << 27)
#define CAN_TSR_TME2 (1U << 28)
#define CAN_SJW_1TQ 1U
#define CAN_BS1_10TQ 10U
#define CAN_BS2_3TQ 3U
#define CAN_FILTER_FIFO0 0U
#define CAN_FILTERMODE_IDMASK 0U
#define CAN_FILTERSCALE_32BIT 1U
#define ENABLE 1U
#define CAN_MCR_SLEEP 2U
#define CAN_MCR_INRQ 1U
#define CAN_ESR_BOFF 4U
#define CAN_RF0R_FMP0 3U
#define CAN_RF0R_FOVR0 (1U << 4)
#define CAN_RF0R_RFOM0 (1U << 5)
#define CAN_RI0R_IDE (1U << 2)
#define CAN_RI0R_RTR (1U << 1)
#define CAN_RI0R_STID_Pos 21U
#define CAN_RDT0R_DLC 15U
#define CAN_RX_FIFO0 0U
#define CAN_ID_STD 0U
#define CAN_RTR_DATA 0U
#define CAN_TX_MAILBOX0 1U
#define CAN_TX_MAILBOX1 2U
#define CAN_TX_MAILBOX2 4U
int HAL_CAN_Init(CAN_HandleTypeDef *can);
int HAL_CAN_ConfigFilter(CAN_HandleTypeDef *can, CAN_FilterTypeDef *filter);
int HAL_CAN_Start(CAN_HandleTypeDef *can);
uint32_t HAL_CAN_GetTxMailboxesFreeLevel(CAN_HandleTypeDef *can);
int HAL_CAN_AddTxMessage(CAN_HandleTypeDef *can, CAN_TxHeaderTypeDef *header, uint8_t *data, uint32_t *mailbox);
int HAL_CAN_AbortTxRequest(CAN_HandleTypeDef *can, uint32_t mask);
