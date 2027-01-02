#include "board_c_spi.h"
#include "stm32f407_spi.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
GPIO_TypeDef gpio_a, gpio_b;
SPI_TypeDef spi1_registers;
RCC_TypeDef rcc;
uint32_t mock_ipsr;

void mock_spi_reset(void) { spi1_registers = (SPI_TypeDef){ .SR = SPI_SR_TXE }; }
static uint32_t now(void) { return 0; }
const rmec_time_source_t board_c_platform_time = { .now_ms = now };

int main(void)
{
    const rmec_spi_config_t mode3 = {RMEC_SPI_MODE_3, 1000000U};
    const rmec_spi_config_t unsupported_speed = {RMEC_SPI_MODE_3, 100000U};
    CHECK(rmec_board_gyro_spi.bus == &board_c_spi1 && rmec_board_gyro_spi.prepare == NULL);
    CHECK(rmec_board_gyro_spi.select == board_c_spi1_select_gyro);
    mock_ipsr = 1;
    CHECK(rmec_spi_init(&board_c_spi1, &mode3) == RMEC_ERROR_NOT_SUPPORTED);
    mock_ipsr = 0;
    RCC->APB2ENR = RCC_APB2ENR_SPI1EN;
    CHECK(rmec_spi_init(&board_c_spi1, &mode3) == RMEC_ERROR_BUSY && RCC->AHB1ENR == 0);
    RCC->APB2ENR = 0;
    CHECK(rmec_spi_init(&board_c_spi1, &unsupported_speed) == RMEC_ERROR_INVALID_PARAM);
    RCC->APB1ENR = (1U << 23U) | (1U << 5U); /* I2C3 and TIM7 clock gates. */
    GPIOA->MODER = 2U << 16U; /* PA8 belongs to I2C3. */
    CHECK(rmec_spi_init(&board_c_spi1, &mode3) == RMEC_OK);
    CHECK(SPI1->CR1 == (SPI_CR1_SPE | SPI_CR1_SSI | SPI_CR1_SSM | SPI_CR1_MSTR |
                         SPI_CR1_CPOL | SPI_CR1_CPHA | (6U << SPI_CR1_BR_Pos)));
    CHECK(GPIOA->BSRR == (1U << 4U) && GPIOB->BSRR == 1U);
    CHECK(GPIOA->MODER == ((2U << 16U) | (2U << 14U) | (1U << 8U)));
    CHECK(GPIOB->MODER == ((2U << 8U) | (2U << 6U) | 1U));
    CHECK(GPIOA->AFR[0] == (5U << 28U) && GPIOB->AFR[0] == ((5U << 16U) | (5U << 12U)));
    board_c_spi1_select_acc(true);
    CHECK(GPIOA->BSRR == (1U << 20U) && GPIOB->BSRR == 1U);
    board_c_spi1_select_acc(false);
    board_c_spi1_select_gyro(true);
    CHECK(GPIOA->BSRR == (1U << 4U) && GPIOB->BSRR == (1U << 16U));
    board_c_spi1_select_gyro(false);

    const rmec_spi_backend_t *ops = board_c_spi1.backend;
    void *binding = board_c_spi1.binding;
    SPI1->SR = SPI_SR_BSY;
    CHECK(ops->begin(binding, 1) == RMEC_ERROR_BUSY);
    SPI1->SR = SPI_SR_TXE;
    uint8_t byte = 0x39;
    CHECK(ops->begin(binding, 1) == RMEC_OK && ops->poll(binding, RMEC_SPI_TX, &byte) == RMEC_OK && SPI1->DR == 0x39);
    SPI1->SR = SPI_SR_RXNE;
    SPI1->DR = 0xab;
    CHECK(ops->poll(binding, RMEC_SPI_RX, &byte) == RMEC_OK && byte == 0xab);
    SPI1->SR = SPI_SR_TXE | SPI_SR_BSY;
    CHECK(ops->poll(binding, RMEC_SPI_FINISH, NULL) == RMEC_ERROR_BUSY);
    SPI1->SR = SPI_SR_OVR;
    CHECK(ops->poll(binding, RMEC_SPI_FINISH, NULL) == RMEC_ERROR_HARDWARE);
    CHECK(ops->abort(binding) == RMEC_OK && SPI1->SR == SPI_SR_TXE);
    CHECK(ops->poll(binding, RMEC_SPI_FINISH, NULL) == RMEC_OK);
    CHECK(rmec_spi_deinit(&board_c_spi1) == RMEC_OK && RCC->APB2ENR == 0);
    CHECK(GPIOA->MODER == ((2U << 16U) | (1U << 8U)) && GPIOB->MODER == 1U);
    CHECK(GPIOA->BSRR == (1U << 4U) && GPIOB->BSRR == 1U);
    CHECK(RCC->APB1ENR == ((1U << 23U) | (1U << 5U)));
    CHECK(rmec_spi_init(&board_c_spi1, &mode3) == RMEC_OK);

    RCC->APB2ENR &= ~RCC_APB2ENR_SPI1EN;
    CHECK(ops->abort(binding) == RMEC_ERROR_HARDWARE);
    CHECK(ops->poll(binding, RMEC_SPI_TX, &byte) == RMEC_ERROR_HARDWARE);
    size_t completed = 1U;
    CHECK(rmec_spi_transfer(&board_c_spi1, &byte, NULL, 1U, 5U, &completed) == RMEC_ERROR_HARDWARE);
    CHECK(completed == 0U && board_c_spi1.state == RMEC_SPI_FAULTED);
    RCC->APB2ENR |= RCC_APB2ENR_SPI1EN;
    CHECK(rmec_spi_transfer(&board_c_spi1, &byte, NULL, 1U, 5U, &completed) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_spi_deinit(&board_c_spi1) == RMEC_OK);
    CHECK(rmec_spi_init(&board_c_spi1, &mode3) == RMEC_OK);
    CHECK(ops->begin(binding, 1U) == RMEC_OK);
    return 0;
}
