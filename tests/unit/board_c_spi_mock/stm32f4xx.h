#ifndef BOARD_C_SPI_CMSIS_MOCK_H
#define BOARD_C_SPI_CMSIS_MOCK_H
#include <stdint.h>
typedef struct { uint32_t MODER, OTYPER, OSPEEDR, PUPDR, BSRR, AFR[2]; } GPIO_TypeDef;
typedef struct { uint32_t CR1, SR, DR; } SPI_TypeDef;
typedef struct { uint32_t AHB1ENR, APB2ENR, APB1ENR; } RCC_TypeDef;
extern GPIO_TypeDef gpio_a, gpio_b;
extern SPI_TypeDef spi1_registers;
extern RCC_TypeDef rcc;
extern uint32_t mock_ipsr;
#define GPIOA (&gpio_a)
#define GPIOB (&gpio_b)
#define SPI1 (&spi1_registers)
#define RCC (&rcc)
#define RCC_AHB1ENR_GPIOAEN 1U
#define RCC_AHB1ENR_GPIOBEN 2U
#define RCC_APB2ENR_SPI1EN (1U << 12U)
#define SPI_CR1_CPHA 1U
#define SPI_CR1_CPOL 2U
#define SPI_CR1_MSTR 4U
#define SPI_CR1_BR_Pos 3U
#define SPI_CR1_SPE (1U << 6U)
#define SPI_CR1_SSI (1U << 8U)
#define SPI_CR1_SSM (1U << 9U)
#define SPI_SR_RXNE 1U
#define SPI_SR_TXE 2U
#define SPI_SR_CRCERR (1U << 4U)
#define SPI_SR_MODF (1U << 5U)
#define SPI_SR_OVR (1U << 6U)
#define SPI_SR_BSY (1U << 7U)
#define __get_IPSR() mock_ipsr
#define __get_PRIMASK() 0U
#define __get_BASEPRI() 0U
#define __get_FAULTMASK() 0U
#endif
