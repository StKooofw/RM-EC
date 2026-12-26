#include "stm32f407_spi.h"
#include "stm32f4xx_hal.h"

static void pin_mode(stm32f407_spi_pin_t pin, unsigned int mode)
{
    unsigned int shift = pin.number * 2U;
    pin.port->MODER = (pin.port->MODER & ~(3U << shift)) | (mode << shift);
}

static void pin_configure(stm32f407_spi_pin_t pin, unsigned int mode, unsigned int af)
{
    unsigned int shift = pin.number * 2U;
    unsigned int af_shift = (pin.number % 8U) * 4U;
    unsigned int af_reg = pin.number / 8U;
    pin.port->OTYPER &= ~(1U << pin.number);
    pin.port->PUPDR &= ~(3U << shift);
    pin.port->OSPEEDR = (pin.port->OSPEEDR & ~(3U << shift)) | (3U << shift);
    pin.port->AFR[af_reg] = (pin.port->AFR[af_reg] & ~(15U << af_shift)) | (af << af_shift);
    pin_mode(pin, mode);
}

void stm32f407_spi_select(stm32f407_spi_pin_t pin, bool selected)
{
    pin.port->BSRR = 1U << (pin.number + (selected ? 16U : 0U));
}

static rmec_status_t context_status(bool transfer)
{
    if (__get_IPSR() != 0U || (transfer && (__get_PRIMASK() != 0U ||
        __get_BASEPRI() != 0U || __get_FAULTMASK() != 0U))) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    return RMEC_OK;
}

static void reset_spi1(void)
{
    __HAL_RCC_SPI1_FORCE_RESET();
    __HAL_RCC_SPI1_RELEASE_RESET();
}

static rmec_status_t configure(void *binding, const rmec_spi_config_t *config)
{
    const stm32f407_spi1_binding_t *pins = binding;
    if ((RCC->APB2ENR & RCC_APB2ENR_SPI1EN) != 0U) {
        return RMEC_ERROR_BUSY;
    }
    uint32_t clock = HAL_RCC_GetPCLK2Freq();
    unsigned int br = 0;
    while (br < 7U && clock > ((uint64_t)config->max_sck_hz << (br + 1U))) {
        ++br;
    }
    if (clock == 0U || clock > ((uint64_t)config->max_sck_hz << (br + 1U))) {
        return RMEC_ERROR_INVALID_PARAM;
    }

    RCC->AHB1ENR |= pins->gpio_clock_mask;
    (void)RCC->AHB1ENR;
    stm32f407_spi_select(pins->accel_cs, false);
    stm32f407_spi_select(pins->gyro_cs, false);
    pin_configure(pins->accel_cs, 1U, 0U);
    pin_configure(pins->gyro_cs, 1U, 0U);
    __HAL_RCC_SPI1_CLK_ENABLE();
    reset_spi1();
    SPI1->CR1 = SPI_CR1_MSTR | SPI_CR1_SSM | SPI_CR1_SSI | (br << SPI_CR1_BR_Pos) |
                ((config->mode & 2U) ? SPI_CR1_CPOL : 0U) |
                ((config->mode & 1U) ? SPI_CR1_CPHA : 0U);
    SPI1->CR1 |= SPI_CR1_SPE;
    pin_configure(pins->miso, 2U, pins->alternate);
    pin_configure(pins->mosi, 2U, pins->alternate);
    pin_configure(pins->sck, 2U, pins->alternate);
    return RMEC_OK;
}

static rmec_status_t stop(void *binding)
{
    const stm32f407_spi1_binding_t *pins = binding;
    stm32f407_spi_select(pins->accel_cs, false);
    stm32f407_spi_select(pins->gyro_cs, false);
    pin_configure(pins->sck, 0U, 0U);
    pin_configure(pins->mosi, 0U, 0U);
    pin_configure(pins->miso, 0U, 0U);
    reset_spi1();
    __HAL_RCC_SPI1_CLK_DISABLE();
    return RMEC_OK;
}

static rmec_status_t begin(void *binding, size_t len)
{
    (void)binding;
    (void)len;
    if ((RCC->APB2ENR & RCC_APB2ENR_SPI1EN) == 0U) {
        return RMEC_ERROR_HARDWARE;
    }
    uint32_t sr = SPI1->SR;
    if ((sr & (SPI_SR_MODF | SPI_SR_OVR | SPI_SR_CRCERR | SPI_SR_RXNE)) != 0U) {
        return RMEC_ERROR_HARDWARE;
    }
    return (sr & SPI_SR_BSY) != 0U ? RMEC_ERROR_BUSY : RMEC_OK;
}

static rmec_status_t poll(void *binding, rmec_spi_step_t step, uint8_t *byte)
{
    (void)binding;
    if ((RCC->APB2ENR & RCC_APB2ENR_SPI1EN) == 0U) {
        return RMEC_ERROR_HARDWARE;
    }
    uint32_t sr = SPI1->SR;
    if ((sr & (SPI_SR_MODF | SPI_SR_OVR | SPI_SR_CRCERR)) != 0U) {
        return RMEC_ERROR_HARDWARE;
    }
    volatile uint8_t *dr = (volatile uint8_t *)&SPI1->DR;
    if (step == RMEC_SPI_TX && (sr & SPI_SR_TXE) != 0U) {
        *dr = *byte;
    } else if (step == RMEC_SPI_RX && (sr & SPI_SR_RXNE) != 0U) {
        *byte = *dr;
    } else if (step != RMEC_SPI_FINISH || (sr & (SPI_SR_TXE | SPI_SR_BSY)) != SPI_SR_TXE) {
        return RMEC_ERROR_BUSY;
    }
    return RMEC_OK;
}

static rmec_status_t abort_transfer(void *binding)
{
    (void)binding;
    if ((RCC->APB2ENR & RCC_APB2ENR_SPI1EN) == 0U) {
        return RMEC_ERROR_HARDWARE;
    }
    uint32_t cr1 = SPI1->CR1;
    reset_spi1();
    SPI1->CR1 = cr1 | SPI_CR1_MSTR | SPI_CR1_SPE;
    return RMEC_OK;
}

const rmec_spi_backend_t stm32f407_spi1_backend = {
    .context_status = context_status, .configure = configure, .stop = stop,
    .begin = begin, .poll = poll, .abort = abort_transfer,
};
