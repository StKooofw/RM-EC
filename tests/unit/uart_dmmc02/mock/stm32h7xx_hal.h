#ifndef RMEC_UART_DMMC02_MOCK_STM32H7XX_HAL_H
#define RMEC_UART_DMMC02_MOCK_STM32H7XX_HAL_H

#include <stdint.h>
#include "stm32h723xx.h"

#define GPIO_PIN_2 (1U << 2)
#define GPIO_PIN_10 (1U << 10)

typedef enum { GPIO_MODE_AF_PP } GPIO_MODE_t;
typedef enum { GPIO_NOPULL, GPIO_PULLUP } GPIO_PULL_t;
typedef enum { GPIO_SPEED_FREQ_LOW } GPIO_SPEED_t;

typedef struct {
    uint32_t Pin;
    GPIO_MODE_t Mode;
    GPIO_PULL_t Pull;
    GPIO_SPEED_t Speed;
    uint32_t Alternate;
} GPIO_InitTypeDef;

void HAL_GPIO_Init(void *port, const GPIO_InitTypeDef *config);
void HAL_GPIO_DeInit(void *port, uint32_t pins);
uint32_t HAL_RCC_GetPCLK1Freq(void);
uint32_t HAL_RCC_GetPCLK2Freq(void);
uint32_t HAL_GetTick(void);
uint32_t HAL_GetTickPrio(void);

typedef struct {
    volatile uint32_t CTRL;
} SysTick_Type;
extern SysTick_Type mock_systick;
#define SysTick (&mock_systick)
#define SysTick_CTRL_ENABLE_Msk (1U << 0)
#define SysTick_CTRL_TICKINT_Msk (1U << 1)
#define __NVIC_PRIO_BITS 4U

uint32_t __get_IPSR(void);
uint32_t __get_PRIMASK(void);
uint32_t __get_BASEPRI(void);
uint32_t __get_FAULTMASK(void);
void __disable_irq(void);
void __set_PRIMASK(uint32_t value);
void NVIC_SetPriority(IRQn_Type irq, uint32_t priority);
void NVIC_SetPendingIRQ(IRQn_Type irq);
void NVIC_ClearPendingIRQ(IRQn_Type irq);
void NVIC_EnableIRQ(IRQn_Type irq);
void NVIC_DisableIRQ(IRQn_Type irq);
uint32_t NVIC_GetEnableIRQ(IRQn_Type irq);

#endif
