#ifndef RMEC_TEST_H723_I2C_HAL_H
#define RMEC_TEST_H723_I2C_HAL_H

#include "../dmmc02_mock/stm32h7xx_hal.h"
#include <stdbool.h>

typedef struct {
    uint32_t CR1, CR2, TIMINGR, ISR, ICR, RXDR, TXDR;
} I2C_TypeDef;
typedef struct {
    uint32_t MODER, LCKR, IDR;
} GPIO_TypeDef;
typedef struct {
    uint32_t Pin, Mode, Pull, Speed, Alternate;
} GPIO_InitTypeDef;
typedef struct {
    uint32_t D2CCIP2R, APB1LENR, APB1LRSTR;
} mock_i2c_rcc_t;
extern mock_i2c_rcc_t mock_i2c_rcc;
extern I2C_TypeDef mock_i2c, mock_i2c2;
extern GPIO_TypeDef mock_gpio;
extern bool gpio_clock, timer_clock;
extern uint32_t mock_control;
#undef RCC
#define RCC (&mock_i2c_rcc)
#define I2C1 (&mock_i2c)
#define I2C2 (&mock_i2c2)
#define RCC_APB1LENR_I2C1EN (1U << 21)
#define RCC_APB1LENR_I2C2EN (1U << 22)
#define RCC_APB1LRSTR_I2C1RST RCC_APB1LENR_I2C1EN
#define RCC_APB1LRSTR_I2C2RST RCC_APB1LENR_I2C2EN
#define GPIOB (&mock_gpio)
#define GPIO_PIN_8 (1U << 8)
#define GPIO_PIN_9 (1U << 9)
#define GPIO_LCKR_LCKK (1U << 16)
#define GPIO_MODE_AF_OD 0x12U
#define GPIO_NOPULL 0U
#define GPIO_SPEED_FREQ_LOW 0U
#define GPIO_AF4_I2C1 4U
#define GPIO_AF4_I2C2 4U
#define GPIO_PIN_10 (1U << 10)
#define GPIO_PIN_11 (1U << 11)
#define RCC_D2CCIP2R_I2C1235SEL (3U << 12)
#define I2C_CR1_PE 1U
#define I2C_CR2_RD_WRN (1U << 10)
#define I2C_CR2_START (1U << 13)
#define I2C_CR2_STOP (1U << 14)
#define I2C_CR2_NBYTES_Pos 16U
#define I2C_CR2_RELOAD (1U << 24)
#define I2C_CR2_AUTOEND (1U << 25)
#define I2C_TIMINGR_SCLL_Pos 0U
#define I2C_TIMINGR_SCLH_Pos 8U
#define I2C_TIMINGR_SDADEL_Pos 16U
#define I2C_TIMINGR_SCLDEL_Pos 20U
#define I2C_TIMINGR_PRESC_Pos 28U
#define I2C_ISR_TXE (1U << 0)
#define I2C_ISR_TXIS (1U << 1)
#define I2C_ISR_RXNE (1U << 2)
#define I2C_ISR_NACKF (1U << 4)
#define I2C_ISR_STOPF (1U << 5)
#define I2C_ISR_TC (1U << 6)
#define I2C_ISR_TCR (1U << 7)
#define I2C_ISR_BERR (1U << 8)
#define I2C_ISR_ARLO (1U << 9)
#define I2C_ISR_OVR (1U << 10)
#define I2C_ISR_PECERR (1U << 11)
#define I2C_ISR_TIMEOUT (1U << 12)
#define I2C_ISR_ALERT (1U << 13)
#define I2C_ISR_BUSY (1U << 15)
#define I2C_ICR_NACKCF I2C_ISR_NACKF
#define I2C_ICR_STOPCF I2C_ISR_STOPF
#define I2C_ICR_BERRCF I2C_ISR_BERR
#define I2C_ICR_ARLOCF I2C_ISR_ARLO
#define I2C_ICR_OVRCF I2C_ISR_OVR
#define I2C_ICR_PECCF I2C_ISR_PECERR
#define I2C_ICR_TIMOUTCF I2C_ISR_TIMEOUT
#define I2C_ICR_ALERTCF I2C_ISR_ALERT
#define __HAL_RCC_GPIOB_IS_CLK_ENABLED() (gpio_clock)
#define __HAL_RCC_GPIOB_CLK_ENABLE() (gpio_clock = true)
#define __HAL_RCC_GPIOB_CLK_DISABLE() (gpio_clock = false)
#define __HAL_RCC_TIM23_IS_CLK_ENABLED() (timer_clock)

uint32_t __get_CONTROL(void);
uint32_t NVIC_GetEnableIRQ(int irq);
void HAL_GPIO_Init(GPIO_TypeDef *port, GPIO_InitTypeDef *config);
void HAL_GPIO_DeInit(GPIO_TypeDef *port, uint32_t pin_mask);

#endif
