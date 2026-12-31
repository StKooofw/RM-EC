#include "stm32f407_i2c.h"

#define I2C_ERROR_FLAGS (I2C_SR1_BERR | I2C_SR1_ARLO | I2C_SR1_AF | I2C_SR1_OVR | \
                         I2C_SR1_PECERR | I2C_SR1_TIMEOUT | I2C_SR1_SMBALERT)

static rmec_status_t context_status(bool transfer)
{
    if (__get_IPSR() != 0U || (__get_CONTROL() & 1U) != 0U || __get_FAULTMASK() != 0U ||
        (transfer && (__get_PRIMASK() != 0U || __get_BASEPRI() != 0U))) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    return RMEC_OK;
}

static uint32_t lock_irqs(void)
{
    const uint32_t saved = __get_PRIMASK();
    __disable_irq();
    return saved;
}

static uint32_t pclk1_hz(void)
{
    const uint32_t code = (RCC->CFGR & RCC_CFGR_PPRE1) >> RCC_CFGR_PPRE1_Pos;
    return code < 4U ? SystemCoreClock : SystemCoreClock >> (code - 3U);
}

static void pin_set_af(stm32f407_i2c_pin_t pin, unsigned int alternate)
{
    const uint32_t mode_shift = 2U * pin.pin;
    const uint32_t af_shift = 4U * (pin.pin % 8U);
    pin.port->BSRR = 1U << pin.pin;
    pin.port->OTYPER |= 1U << pin.pin;
    pin.port->OSPEEDR |= 3U << mode_shift;
    pin.port->PUPDR &= ~(3U << mode_shift);
    pin.port->AFR[pin.pin / 8U] =
        (pin.port->AFR[pin.pin / 8U] & ~(15U << af_shift)) | (alternate << af_shift);
    pin.port->MODER = (pin.port->MODER & ~(3U << mode_shift)) | (2U << mode_shift);
}

static bool pin_available(stm32f407_i2c_pin_t pin)
{
    return (pin.port->MODER & (3U << (2U * pin.pin))) == 0U &&
           (pin.port->LCKR & (GPIO_LCKR_LCKK | (1U << pin.pin))) !=
               (GPIO_LCKR_LCKK | (1U << pin.pin));
}

static void reset_instance(const stm32f407_i2c_binding_t *binding)
{
    RCC->APB1RSTR |= binding->reset_mask;
    RCC->APB1RSTR &= ~binding->reset_mask;
}

static rmec_status_t configure(const void *opaque, const rmec_i2c_config_t *config)
{
    const stm32f407_i2c_binding_t *binding = opaque;
    if (config->scl_hz != binding->scl_hz || pclk1_hz() != binding->pclk_hz) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    /* Board C uses the audited 400 kHz Fast-mode duty 2 configuration. */
    const uint32_t divisor = 3U * binding->scl_hz;
    const uint32_t ccr = (binding->pclk_hz + divisor - 1U) / divisor;
    const uint32_t freq_mhz = binding->pclk_hz / 1000000U;
    const uint32_t saved = lock_irqs();
    if ((RCC->APB1ENR & binding->enable_mask) != 0U) {
        __set_PRIMASK(saved);
        return RMEC_ERROR_BUSY;
    }
    const uint32_t gpio_clocks = binding->scl.gpio_clock | binding->sda.gpio_clock;
    const uint32_t newly_enabled = gpio_clocks & ~RCC->AHB1ENR;
    RCC->AHB1ENR |= gpio_clocks;
    (void)RCC->AHB1ENR;
    if (!pin_available(binding->scl) || !pin_available(binding->sda)) {
        RCC->AHB1ENR &= ~newly_enabled;
        __set_PRIMASK(saved);
        return RMEC_ERROR_BUSY;
    }

    RCC->APB1ENR |= binding->enable_mask;
    (void)RCC->APB1ENR;
    reset_instance(binding);
    I2C_TypeDef *i2c = binding->instance;
    i2c->CR2 = freq_mhz;
    i2c->CCR = I2C_CCR_FS | ccr;
    i2c->TRISE = (freq_mhz * 300U) / 1000U + 1U;
    /* Keep the peripheral disabled while switching the released pads to AF. */
    pin_set_af(binding->scl, binding->alternate);
    pin_set_af(binding->sda, binding->alternate);
    i2c->CR1 = I2C_CR1_PE;
    __set_PRIMASK(saved);
    return RMEC_OK;
}

static void release(const void *opaque)
{
    const stm32f407_i2c_binding_t *binding = opaque;
    const uint32_t saved = lock_irqs();
    /* A previous idle timeout can leave START or STOP pending. Do not write CR1. */
    reset_instance(binding);
    binding->scl.port->MODER &= ~(3U << (2U * binding->scl.pin));
    binding->sda.port->MODER &= ~(3U << (2U * binding->sda.pin));
    RCC->APB1ENR &= ~binding->enable_mask;
    __set_PRIMASK(saved);
}

static bool lines_released(const stm32f407_i2c_binding_t *binding)
{
    return (binding->scl.port->IDR & (1U << binding->scl.pin)) != 0U &&
           (binding->sda.port->IDR & (1U << binding->sda.pin)) != 0U;
}

static rmec_status_t hardware_error(uint32_t sr1, rmec_i2c_step_t step, rmec_i2c_reason_t *reason)
{
    if ((sr1 & I2C_SR1_ARLO) != 0U) {
        *reason = RMEC_I2C_REASON_ARBITRATION_LOST;
    } else if ((sr1 & I2C_SR1_BERR) != 0U) {
        *reason = RMEC_I2C_REASON_BUS_ERROR;
    } else if ((sr1 & I2C_SR1_OVR) != 0U) {
        *reason = RMEC_I2C_REASON_OVERRUN;
    } else if ((sr1 & I2C_SR1_TIMEOUT) != 0U) {
        *reason = RMEC_I2C_REASON_TIMEOUT;
        return RMEC_ERROR_TIMEOUT;
    } else if ((sr1 & I2C_SR1_AF) != 0U) {
        *reason = (step == RMEC_I2C_ADDRESS_WRITE || step == RMEC_I2C_ADDRESS_READ) ?
                      RMEC_I2C_REASON_ADDRESS_NACK : RMEC_I2C_REASON_DATA_NACK;
    } else {
        *reason = RMEC_I2C_REASON_OTHER_HARDWARE;
    }
    return RMEC_ERROR_HARDWARE;
}

static void finish_address(I2C_TypeDef *i2c, size_t read_count)
{
    /* Read SR1 then SR2 to clear ADDR after setting ACK/POS. For one byte,
     * request STOP before an interrupt can delay the receive tail. */
    const uint32_t saved = lock_irqs();
    if (read_count == 1U || read_count == 2U) {
        i2c->CR1 &= ~I2C_CR1_ACK;
    }
    if (read_count == 2U) {
        i2c->CR1 |= I2C_CR1_POS;
    }
    (void)i2c->SR1;
    (void)i2c->SR2;
    if (read_count == 1U) {
        i2c->CR1 |= I2C_CR1_STOP;
    }
    __set_PRIMASK(saved);
}

static rmec_status_t read_bytes(I2C_TypeDef *i2c, uint32_t sr1, rmec_i2c_io_t *io)
{
    const size_t remaining = io->rx_remaining;
    const uint32_t ready = remaining == 2U || remaining == 3U ? I2C_SR1_BTF : I2C_SR1_RXNE;
    if ((sr1 & ready) == 0U) {
        return RMEC_ERROR_BUSY;
    }
    if (remaining == 2U || remaining == 3U) {
        const uint32_t saved = lock_irqs();
        /* BTF holds SCL while arranging the final NACK and STOP. */
        if (remaining == 3U) {
            i2c->CR1 &= ~I2C_CR1_ACK;
            io->rx[0] = (uint8_t)i2c->DR;
            io->received = 1U;
        } else {
            i2c->CR1 |= I2C_CR1_STOP;
            io->rx[0] = (uint8_t)i2c->DR;
            io->rx[1] = (uint8_t)i2c->DR;
            io->received = 2U;
        }
        __set_PRIMASK(saved);
    } else {
        io->rx[0] = (uint8_t)i2c->DR;
        io->received = 1U;
    }
    return RMEC_OK;
}

static rmec_status_t poll(const void *opaque, rmec_i2c_step_t step,
                          rmec_i2c_io_t *io, rmec_i2c_reason_t *reason)
{
    const stm32f407_i2c_binding_t *binding = opaque;
    I2C_TypeDef *i2c = binding->instance;
    const bool pending = (i2c->CR1 & (I2C_CR1_START | I2C_CR1_STOP)) != 0U;
    if (step == RMEC_I2C_IDLE) {
        return !pending && (i2c->SR2 & I2C_SR2_BUSY) == 0U && lines_released(binding) ?
                   RMEC_OK : RMEC_ERROR_BUSY;
    }
    const uint32_t sr1 = i2c->SR1;
    if ((sr1 & I2C_ERROR_FLAGS) != 0U) {
        return hardware_error(sr1, step, reason);
    }
    /* Preserve commands still pending even if BUSY has already cleared. */
    if (pending && (step == RMEC_I2C_START_WRITE || step == RMEC_I2C_START_READ ||
                    step == RMEC_I2C_FINISH)) {
        return RMEC_ERROR_BUSY;
    }
    switch (step) {
    case RMEC_I2C_START_WRITE:
    case RMEC_I2C_START_READ:
        i2c->CR1 &= ~I2C_CR1_POS;
        if (step == RMEC_I2C_START_READ) {
            i2c->CR1 |= I2C_CR1_ACK;
        }
        i2c->CR1 |= I2C_CR1_START;
        io->started = true;
        return RMEC_OK;
    case RMEC_I2C_ADDRESS_WRITE:
    case RMEC_I2C_ADDRESS_READ: {
        const bool read = step == RMEC_I2C_ADDRESS_READ;
        if ((sr1 & I2C_SR1_SB) != 0U) {
            i2c->DR = ((uint32_t)io->address_7bit << 1U) | (read ? 1U : 0U);
            return RMEC_ERROR_BUSY;
        }
        if ((sr1 & I2C_SR1_ADDR) == 0U) {
            return RMEC_ERROR_BUSY;
        }
        finish_address(i2c, read ? io->rx_remaining : 0U);
        return RMEC_OK;
    }
    case RMEC_I2C_WRITE:
        if ((sr1 & I2C_SR1_TXE) == 0U) {
            return RMEC_ERROR_BUSY;
        }
        i2c->DR = io->tx_byte;
        return RMEC_OK;
    case RMEC_I2C_WRITE_DONE:
        if ((sr1 & I2C_SR1_BTF) == 0U) {
            return RMEC_ERROR_BUSY;
        }
        if (!io->restart) {
            i2c->CR1 |= I2C_CR1_STOP;
        }
        return RMEC_OK;
    case RMEC_I2C_READ:
        return read_bytes(i2c, sr1, io);
    case RMEC_I2C_FINISH:
        if ((i2c->SR2 & I2C_SR2_BUSY) != 0U || !lines_released(binding)) {
            return RMEC_ERROR_BUSY;
        }
        i2c->CR1 &= ~(I2C_CR1_ACK | I2C_CR1_POS);
        return RMEC_OK;
    default:
        return RMEC_ERROR_INTERNAL;
    }
}

static rmec_status_t abort_transfer(const void *opaque, rmec_i2c_reason_t reason, bool force)
{
    const stm32f407_i2c_binding_t *binding = opaque;
    I2C_TypeDef *i2c = binding->instance;
    const uint32_t saved = lock_irqs();
    const uint32_t cr1 = i2c->CR1;
    const uint32_t pending = I2C_CR1_START | I2C_CR1_STOP;
    /* RM0090 forbids writing CR1 while START or STOP is pending. */
    if ((cr1 & pending) != 0U) {
        if (force) {
            reset_instance(binding);
        }
        __set_PRIMASK(saved);
        return force ? RMEC_ERROR_HARDWARE : RMEC_ERROR_BUSY;
    }
    const uint32_t sr1 = i2c->SR1;
    const uint32_t sr2 = i2c->SR2;
    const bool lost = reason == RMEC_I2C_REASON_ARBITRATION_LOST || (sr1 & I2C_SR1_ARLO) != 0U;
    const uint32_t cleanup = cr1 & ~(I2C_CR1_ACK | I2C_CR1_POS);
    if (!lost && (sr2 & I2C_SR2_MSL) != 0U) {
        i2c->CR1 = cleanup | I2C_CR1_STOP;
    } else {
        i2c->CR1 = cleanup;
    }
    /* SR1 error bits are cleared by writing zero. Preserve unobserved errors. */
    i2c->SR1 = (uint32_t)I2C_ERROR_FLAGS & ~sr1;
    const bool idle = (i2c->CR1 & pending) == 0U &&
                      (i2c->SR2 & (I2C_SR2_BUSY | I2C_SR2_MSL)) == 0U &&
                      lines_released(binding);
    if (idle && (reason == RMEC_I2C_REASON_ADDRESS_NACK || reason == RMEC_I2C_REASON_DATA_NACK ||
                 reason == RMEC_I2C_REASON_ARBITRATION_LOST) &&
        (i2c->SR1 & (I2C_SR1_RXNE | I2C_ERROR_FLAGS)) == 0U) {
        __set_PRIMASK(saved);
        return RMEC_OK;
    }
    if (idle || force) {
        reset_instance(binding);
        __set_PRIMASK(saved);
        return RMEC_ERROR_HARDWARE;
    }
    __set_PRIMASK(saved);
    return RMEC_ERROR_BUSY;
}

const rmec_i2c_backend_t stm32f407_i2c_backend = {
    .context_status = context_status,
    .configure = configure,
    .release = release,
    .poll = poll,
    .abort = abort_transfer,
};
