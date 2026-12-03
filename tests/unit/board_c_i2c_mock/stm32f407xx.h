#ifndef RMEC_TEST_F407_I2C_DEVICE_H
#define RMEC_TEST_F407_I2C_DEVICE_H

#include <stdint.h>

typedef struct {
    uint32_t MODER, OTYPER, OSPEEDR, PUPDR, IDR, BSRR, LCKR, AFR[2];
} GPIO_TypeDef;
typedef struct {
    volatile uint32_t CR1, CR2, DR, SR1, SR2, CCR, TRISE;
} I2C_TypeDef;
typedef struct {
    volatile uint32_t CFGR, APB1RSTR, AHB1ENR, APB1ENR;
} RCC_TypeDef;

RCC_TypeDef *mock_rcc_access(void);
extern uint32_t SystemCoreClock;
extern uint32_t mock_primask;

#define RCC (mock_rcc_access())
#define RCC_CFGR_PPRE1_Pos 10U
#define RCC_CFGR_PPRE1 (7U << RCC_CFGR_PPRE1_Pos)
#define GPIO_LCKR_LCKK (1U << 16U)
#define I2C_CCR_FS (1U << 15U)
#define I2C_CR1_PE (1U << 0U)
#define I2C_CR1_START (1U << 8U)
#define I2C_CR1_STOP (1U << 9U)
#define I2C_CR1_ACK (1U << 10U)
#define I2C_CR1_POS (1U << 11U)
#define I2C_SR1_SB (1U << 0U)
#define I2C_SR1_ADDR (1U << 1U)
#define I2C_SR1_BTF (1U << 2U)
#define I2C_SR1_RXNE (1U << 6U)
#define I2C_SR1_TXE (1U << 7U)
#define I2C_SR1_BERR (1U << 8U)
#define I2C_SR1_ARLO (1U << 9U)
#define I2C_SR1_AF (1U << 10U)
#define I2C_SR1_OVR (1U << 11U)
#define I2C_SR1_PECERR (1U << 12U)
#define I2C_SR1_TIMEOUT (1U << 14U)
#define I2C_SR1_SMBALERT (1U << 15U)
#define I2C_SR2_MSL (1U << 0U)
#define I2C_SR2_BUSY (1U << 1U)
#define __get_IPSR() 0U
#define __get_CONTROL() 0U
#define __get_FAULTMASK() 0U
#define __get_BASEPRI() 0U
#define __get_PRIMASK() mock_primask
#define __disable_irq() (mock_primask = 1U)
#define __set_PRIMASK(value) (mock_primask = (value))

#endif
