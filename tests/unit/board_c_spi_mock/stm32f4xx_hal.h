#ifndef BOARD_C_SPI_HAL_MOCK_H
#define BOARD_C_SPI_HAL_MOCK_H
#include "stm32f4xx.h"
void mock_spi_reset(void);
#define __HAL_RCC_SPI1_FORCE_RESET() mock_spi_reset()
#define __HAL_RCC_SPI1_RELEASE_RESET() ((void)0)
#define __HAL_RCC_SPI1_CLK_ENABLE() (RCC->APB2ENR |= RCC_APB2ENR_SPI1EN)
#define __HAL_RCC_SPI1_CLK_DISABLE() (RCC->APB2ENR &= ~RCC_APB2ENR_SPI1EN)
#define HAL_RCC_GetPCLK2Freq() 84000000U
#endif
