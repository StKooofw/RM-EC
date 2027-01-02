#ifndef RMEC_TEST_STM32H7XX_HAL_H
#define RMEC_TEST_STM32H7XX_HAL_H

#include <stdint.h>

typedef struct {
    uint32_t CTRL;
} mock_systick_t;
typedef struct {
    uint32_t D2CFGR;
    uint32_t APB1LRSTR;
    uint32_t APB2RSTR;
    uint32_t CFGR;
} mock_rcc_t;
typedef struct {
    uint32_t CR1, DIER, PSC, ARR, EGR, SR;
} mock_tim_t;

extern mock_systick_t mock_systick;
extern mock_rcc_t mock_rcc;
extern mock_tim_t mock_tim23;
extern uint32_t mock_ipsr, mock_primask, mock_basepri, mock_faultmask;
extern uint32_t uwTickPrio, uwTickFreq;

#define SysTick (&mock_systick)
#define RCC (&mock_rcc)
#define TIM23 (&mock_tim23)
#define SysTick_CTRL_ENABLE_Msk 1U
#define SysTick_CTRL_TICKINT_Msk 2U
#define RCC_D2CFGR_D2PPRE1_Pos 4U
#define RCC_D2CFGR_D2PPRE1 (7U << RCC_D2CFGR_D2PPRE1_Pos)
#define RCC_CFGR_TIMPRE (1U << 15)
#define TIM_CR1_CEN 1U
#define TIM_CR1_URS 4U
#define TIM_DIER_UIE 1U
#define TIM_EGR_UG 1U
#define TIM_SR_UIF 1U
#define __NVIC_PRIO_BITS 4U
#define TIM23_IRQn 161
#define HAL_TICK_FREQ_1KHZ 1U
#define __HAL_RCC_TIM23_CLK_ENABLE() mock_tim23_enable_clock()

typedef enum { HAL_OK, HAL_ERROR } HAL_StatusTypeDef;
uint32_t __get_IPSR(void);
uint32_t __get_PRIMASK(void);
uint32_t __get_BASEPRI(void);
uint32_t __get_FAULTMASK(void);
void __disable_irq(void);
void __set_PRIMASK(uint32_t mask);
void HAL_Delay(uint32_t duration_ms);
void HAL_IncTick(void);
void HAL_NVIC_DisableIRQ(int irq);
void HAL_NVIC_EnableIRQ(int irq);
void HAL_NVIC_ClearPendingIRQ(int irq);
void HAL_NVIC_SetPriority(int irq, uint32_t priority, uint32_t subpriority);
uint32_t HAL_RCC_GetPCLK1Freq(void);
uint32_t HAL_RCC_GetHCLKFreq(void);
void mock_tim23_enable_clock(void);
HAL_StatusTypeDef HAL_InitTick(uint32_t priority);
void HAL_SuspendTick(void);
void HAL_ResumeTick(void);
void TIM23_IRQHandler(void);

#endif
