#include "stm32h7_i2c.h"

#ifdef RMEC_DMMC02_RTOS
#include "FreeRTOS.h"
#include "task.h"
#endif

#if defined(STM32H723xx)
_Static_assert(ATOMIC_INT_LOCK_FREE == 2, "H723 I2C requires lock-free instance state");
#endif

enum {
    PCLK1_HZ = 64000000U,
    SCL_STANDARD_HZ = 100000U,
    /* Standard-mode candidate: 125 ns prescaled tick, 5 us programmed
     * high and low phases. See the Phase 12 timing audit for margins. */
    STANDARD_TIMING = (7U << I2C_TIMINGR_PRESC_Pos) |
                      (9U << I2C_TIMINGR_SCLDEL_Pos) |
                      (2U << I2C_TIMINGR_SDADEL_Pos) |
                      (39U << I2C_TIMINGR_SCLH_Pos) |
                      (39U << I2C_TIMINGR_SCLL_Pos),
};

#define CLEAR_FLAGS (I2C_ICR_NACKCF | I2C_ICR_STOPCF | I2C_ICR_BERRCF | I2C_ICR_ARLOCF | \
                     I2C_ICR_OVRCF | I2C_ICR_PECCF | I2C_ICR_TIMOUTCF | I2C_ICR_ALERTCF)

static rmec_status_t context_status(bool transfer)
{
    if (__get_IPSR() != 0U || (__get_CONTROL() & 1U) != 0U ||
        __get_PRIMASK() != 0U || __get_BASEPRI() != 0U || __get_FAULTMASK() != 0U) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
#ifdef RMEC_DMMC02_RTOS
    const BaseType_t scheduler = xTaskGetSchedulerState();
    if (scheduler == taskSCHEDULER_SUSPENDED) {
        return RMEC_ERROR_BUSY;
    }
    if (transfer && scheduler != taskSCHEDULER_RUNNING) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    if (transfer && (!NVIC_GetEnableIRQ(TIM23_IRQn) || !__HAL_RCC_TIM23_IS_CLK_ENABLED() ||
                     (TIM23->CR1 & TIM_CR1_CEN) == 0U || (TIM23->DIER & TIM_DIER_UIE) == 0U)) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
#else
    const uint32_t tick = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk;
    if (transfer && (SysTick->CTRL & tick) != tick) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
#endif
    return RMEC_OK;
}

static bool lines_released(const stm32h7_i2c_binding_t *binding)
{
    return (binding->port->IDR & binding->pin_mask) == binding->pin_mask;
}

static rmec_status_t configure(const void *opaque, const rmec_i2c_config_t *config)
{
    const stm32h7_i2c_binding_t *binding = opaque;
    if (config->scl_hz != SCL_STANDARD_HZ || HAL_RCC_GetPCLK1Freq() != PCLK1_HZ ||
        (RCC->D2CCIP2R & RCC_D2CCIP2R_I2C1235SEL) != 0U) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }

    const uint32_t saved = __get_PRIMASK();
    __disable_irq();
    if ((RCC->APB1LENR & binding->clock_mask) != 0U) {
        __set_PRIMASK(saved);
        return RMEC_ERROR_BUSY;
    }
    const bool gpio_clock_on = __HAL_RCC_GPIOB_IS_CLK_ENABLED();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    const uint32_t modes = binding->port->MODER;
    /* Input (00) and analog (11) leave a pad available. */
    const uint32_t active_modes = (modes ^ (modes >> 1U)) & 0x55555555U;
    const uint32_t locks = binding->port->LCKR;
    if ((active_modes & binding->mode_mask) != 0U ||
        ((locks & GPIO_LCKR_LCKK) != 0U && (locks & binding->pin_mask) != 0U)) {
        if (!gpio_clock_on) {
            __HAL_RCC_GPIOB_CLK_DISABLE();
        }
        __set_PRIMASK(saved);
        return RMEC_ERROR_BUSY;
    }

    RCC->APB1LENR |= binding->clock_mask;
    (void)RCC->APB1LENR;
    RCC->APB1LRSTR |= binding->reset_mask;
    (void)RCC->APB1LRSTR;
    RCC->APB1LRSTR &= ~binding->reset_mask;
    I2C_TypeDef *i2c = binding->instance;
    i2c->CR1 = 0U;
    i2c->TIMINGR = STANDARD_TIMING;
    /* Reset defaults leave the analog filter enabled and DNF at zero. */
    GPIO_InitTypeDef pins = {
        .Pin = binding->pin_mask, .Mode = GPIO_MODE_AF_OD, .Pull = GPIO_NOPULL,
        .Speed = GPIO_SPEED_FREQ_LOW, .Alternate = binding->alternate,
    };
    HAL_GPIO_Init(binding->port, &pins);
    i2c->CR1 = I2C_CR1_PE;
    __set_PRIMASK(saved);
    return RMEC_OK;
}

static void release(const void *opaque)
{
    const stm32h7_i2c_binding_t *binding = opaque;
    const uint32_t saved = __get_PRIMASK();
    __disable_irq();
    binding->instance->CR1 = 0U;
    HAL_GPIO_DeInit(binding->port, binding->pin_mask);
    RCC->APB1LRSTR |= binding->reset_mask;
    (void)RCC->APB1LRSTR;
    RCC->APB1LRSTR &= ~binding->reset_mask;
    RCC->APB1LENR &= ~binding->clock_mask;
    __set_PRIMASK(saved);
}

static rmec_status_t transfer_error(I2C_TypeDef *i2c, uint32_t flags, rmec_i2c_step_t step,
                                    const rmec_i2c_io_t *io, rmec_i2c_reason_t *reason)
{
    if ((flags & I2C_ISR_ARLO) != 0U) {
        *reason = RMEC_I2C_REASON_ARBITRATION_LOST;
    } else if ((flags & I2C_ISR_OVR) != 0U) {
        *reason = RMEC_I2C_REASON_OVERRUN;
    } else if ((flags & I2C_ISR_TIMEOUT) != 0U) {
        *reason = RMEC_I2C_REASON_TIMEOUT;
        return RMEC_ERROR_TIMEOUT;
    } else if ((flags & I2C_ISR_NACKF) != 0U) {
        *reason = step == RMEC_I2C_ADDRESS_WRITE || step == RMEC_I2C_ADDRESS_READ ?
                      RMEC_I2C_REASON_ADDRESS_NACK : RMEC_I2C_REASON_DATA_NACK;
    } else if ((flags & (I2C_ISR_ALERT | I2C_ISR_PECERR)) != 0U) {
        *reason = RMEC_I2C_REASON_OTHER_HARDWARE;
    } else {
        if ((flags & I2C_ISR_BERR) != 0U) {
            /* ES0491 2.18.2: the controller can raise BERR and continue. */
            i2c->ICR = I2C_ICR_BERRCF;
        }
        const bool expected_stop = step == RMEC_I2C_FINISH ||
            (step == RMEC_I2C_WRITE_DONE && !io->restart) ||
            ((step == RMEC_I2C_ADDRESS_READ || step == RMEC_I2C_READ) &&
             io->rx_remaining == 1U && (flags & I2C_ISR_RXNE) != 0U);
        if ((flags & I2C_ISR_STOPF) == 0U || expected_stop) {
            return RMEC_OK;
        }
        *reason = RMEC_I2C_REASON_BUS_ERROR;
    }
    return RMEC_ERROR_HARDWARE;
}

static rmec_status_t poll(const void *opaque, rmec_i2c_step_t step, rmec_i2c_io_t *io,
                          rmec_i2c_reason_t *reason)
{
    const stm32h7_i2c_binding_t *binding = opaque;
    I2C_TypeDef *i2c = binding->instance;
    const uint32_t flags = i2c->ISR;
    const bool pending = (i2c->CR2 & (I2C_CR2_START | I2C_CR2_STOP)) != 0U;
    if (step == RMEC_I2C_IDLE) {
        return !pending && (flags & I2C_ISR_BUSY) == 0U && lines_released(binding) ?
                   RMEC_OK : RMEC_ERROR_BUSY;
    }
    const rmec_status_t status = transfer_error(i2c, flags, step, io, reason);
    if (status != RMEC_OK) {
        return status;
    }
    /* Preserve commands still pending even if BUSY has already cleared. */
    if (pending && (step == RMEC_I2C_START_WRITE || step == RMEC_I2C_START_READ ||
                    step == RMEC_I2C_FINISH)) {
        return RMEC_ERROR_BUSY;
    }
    switch (step) {
    case RMEC_I2C_START_WRITE:
    case RMEC_I2C_START_READ: {
        const bool read = step == RMEC_I2C_START_READ;
        const size_t length = read ? io->rx_remaining : io->tx_length;
        const uint32_t end = read || !io->restart ? I2C_CR2_AUTOEND : 0U;
        /* Each V1 phase fits one NBYTES field. A combined write uses SOFTEND. */
        i2c->CR2 = ((uint32_t)io->address_7bit << 1U) |
                   ((uint32_t)length << I2C_CR2_NBYTES_Pos) |
                   (read ? I2C_CR2_RD_WRN : 0U) | end | I2C_CR2_START;
        io->started = true;
        return RMEC_OK;
    }
    case RMEC_I2C_ADDRESS_WRITE:
        return (flags & I2C_ISR_TXIS) != 0U ? RMEC_OK : RMEC_ERROR_BUSY;
    case RMEC_I2C_ADDRESS_READ:
        return (flags & I2C_ISR_RXNE) != 0U ? RMEC_OK : RMEC_ERROR_BUSY;
    case RMEC_I2C_WRITE:
        if ((flags & I2C_ISR_TXIS) == 0U) {
            return RMEC_ERROR_BUSY;
        }
        i2c->TXDR = io->tx_byte;
        return RMEC_OK;
    case RMEC_I2C_WRITE_DONE:
        return (flags & (io->restart ? I2C_ISR_TC : I2C_ISR_STOPF)) != 0U ?
                   RMEC_OK : RMEC_ERROR_BUSY;
    case RMEC_I2C_READ:
        if ((flags & I2C_ISR_RXNE) == 0U) {
            return RMEC_ERROR_BUSY;
        }
        io->rx[0] = (uint8_t)i2c->RXDR;
        io->received = 1U;
        return RMEC_OK;
    case RMEC_I2C_FINISH:
        if ((flags & (I2C_ISR_STOPF | I2C_ISR_BUSY)) != I2C_ISR_STOPF || !lines_released(binding)) {
            return RMEC_ERROR_BUSY;
        }
        i2c->ICR = I2C_ICR_STOPCF;
        i2c->CR2 = 0U;
        return RMEC_OK;
    default:
        return RMEC_ERROR_INTERNAL;
    }
}

static rmec_status_t abort_transfer(const void *opaque, rmec_i2c_reason_t reason, bool force)
{
    const stm32h7_i2c_binding_t *binding = opaque;
    I2C_TypeDef *i2c = binding->instance;
    const uint32_t flags = i2c->ISR;
    const bool nack = reason == RMEC_I2C_REASON_ADDRESS_NACK || reason == RMEC_I2C_REASON_DATA_NACK;
    if ((flags & I2C_ISR_NACKF) != 0U) {
        i2c->ICR = I2C_ICR_NACKCF;
    }
    if ((flags & I2C_ISR_RXNE) != 0U) {
        (void)i2c->RXDR;
    }
    /* The peripheral generates STOP after a NACK. For other faults, request
     * STOP only while this controller still owns the transaction. */
    if (!nack && (flags & I2C_ISR_BUSY) != 0U &&
        (flags & (I2C_ISR_STOPF | I2C_ISR_ARLO)) == 0U &&
        (i2c->CR2 & (I2C_CR2_START | I2C_CR2_STOP)) == 0U &&
        reason != RMEC_I2C_REASON_ARBITRATION_LOST) {
        i2c->CR2 |= I2C_CR2_STOP;
    }
    if ((flags & I2C_ISR_BUSY) == 0U && (i2c->CR2 & (I2C_CR2_START | I2C_CR2_STOP)) == 0U &&
        lines_released(binding)) {
        if ((flags & I2C_ISR_TXE) == 0U) {
            i2c->ISR = I2C_ISR_TXE;
        }
        i2c->ICR = CLEAR_FLAGS;
        i2c->CR2 = 0U;
        if (nack || reason == RMEC_I2C_REASON_ARBITRATION_LOST) {
            return RMEC_OK;
        }
    } else if (!force) {
        return RMEC_ERROR_BUSY;
    }
    i2c->CR1 = 0U;
    i2c->ICR = CLEAR_FLAGS;
    return RMEC_ERROR_HARDWARE;
}

const rmec_i2c_backend_t stm32h7_i2c_backend = {
    .context_status = context_status,
    .configure = configure,
    .release = release,
    .poll = poll,
    .abort = abort_transfer,
};
