#ifndef RMEC_TEST_CAN_HAL_H
#define RMEC_TEST_CAN_HAL_H
#include <stdint.h>

typedef struct { uint32_t value; } GPIO_TypeDef;
typedef struct { uint32_t Pin, Mode, Pull, Speed, Alternate; } GPIO_InitTypeDef;
typedef struct {
    uint32_t CR, D2CCIP1R, MCR, ESR, PSR, RF0R, IR, MSR, TSR, IER;
    uint32_t can_clock, CCCR, IE, ILE, TXBCR, TXBRP, TXBTO, TXBCF, RXF0S, RXF0A;
    struct { uint32_t RIR, RDTR, RDLR, RDHR; } sFIFOMailBox[1];
} mock_can_regs_t;
extern mock_can_regs_t mock_regs;
extern GPIO_TypeDef mock_gpio;
#define CAN1 (&mock_regs)
#define FDCAN1 (&mock_regs)
#define RCC (&mock_regs)
#define GPIOD (&mock_gpio)
#define GPIO_PIN_0 1U
#define GPIO_PIN_1 2U
#define GPIO_MODE_AF_PP 2U
#define GPIO_MODE_INPUT 0U
#define GPIO_PULLUP 1U
#define GPIO_SPEED_FREQ_VERY_HIGH 3U
#define __HAL_RCC_CAN1_CLK_ENABLE() (mock_regs.can_clock = 1U)
#define __HAL_RCC_CAN1_IS_CLK_ENABLED() (mock_regs.can_clock != 0U)
void mock_enable_fdcan(void);
#define __HAL_RCC_FDCAN_CLK_ENABLE() mock_enable_fdcan()
#define __HAL_RCC_FDCAN_IS_CLK_ENABLED() (mock_regs.can_clock != 0U)
#define __HAL_RCC_GPIOD_CLK_ENABLE() ((void)0)
#define HAL_OK 0
#define HAL_ERROR 1
void HAL_GPIO_Init(GPIO_TypeDef *port, const GPIO_InitTypeDef *config);
uint32_t HAL_RCC_GetPCLK1Freq(void);
uint32_t HAL_GetTick(void);
void mock_write(volatile uint32_t *reg, uint32_t value);
#define WRITE_REG(reg, value) mock_write(&(reg), (value))
#define SET_BIT(reg, value) ((reg) |= (value))
void HAL_GPIO_DeInit(GPIO_TypeDef *port, uint32_t pins);
#endif
