#include "stm32h7_spi.h"

#include "stm32h7xx_hal.h"

_Static_assert(ATOMIC_INT_LOCK_FREE == 2, "H723 SPI requires a lock-free instance state");

#ifdef RMEC_DMMC02_RTOS
#include "FreeRTOS.h"
#include "task.h"
#endif

#define TRANSFER_FAULTS (SPI_SR_OVR | SPI_SR_UDR | SPI_SR_MODF | SPI_SR_CRCE | SPI_SR_TIFRE)
#define RX_PENDING (SPI_SR_RXP | SPI_SR_RXWNE | SPI_SR_RXPLVL)
#define CLEAR_FLAGS (SPI_IFCR_EOTC | SPI_IFCR_TXTFC | SPI_IFCR_SUSPC | SPI_IFCR_OVRC | \
                     SPI_IFCR_UDRC | SPI_IFCR_MODFC | SPI_IFCR_CRCEC | SPI_IFCR_TIFREC)

static rmec_status_t context_status(bool transfer)
{
    if (__get_IPSR() != 0U || __get_PRIMASK() != 0U || __get_BASEPRI() != 0U ||
        __get_FAULTMASK() != 0U) {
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
    const bool tick_irq = NVIC_GetEnableIRQ(TIM23_IRQn) != 0U;
    const bool tick_timer = __HAL_RCC_TIM23_IS_CLK_ENABLED() &&
                            (TIM23->CR1 & TIM_CR1_CEN) != 0U && (TIM23->DIER & TIM_DIER_UIE) != 0U;
    if (transfer && (!tick_irq || !tick_timer)) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
#else
    const uint32_t tick_bits = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk;
    if (transfer && (SysTick->CTRL & tick_bits) != tick_bits) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
#endif
    return RMEC_OK;
}

static void configure_pin(stm32h7_spi_pin_t pin, uint32_t mode, uint32_t alternate)
{
    GPIO_InitTypeDef gpio = {
        .Pin = pin.mask, .Mode = mode, .Pull = GPIO_NOPULL,
        .Speed = GPIO_SPEED_FREQ_LOW, .Alternate = alternate,
    };
    HAL_GPIO_Init(pin.port, &gpio);
}

rmec_status_t stm32h7_spi2_prepare_selects(stm32h7_spi_pin_t acc, stm32h7_spi_pin_t gyro)
{
    const rmec_status_t status = context_status(false);
    if (status != RMEC_OK) {
        return status;
    }
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_SYSCFG_CLK_ENABLE();
    HAL_GPIO_WritePin(acc.port, acc.mask, GPIO_PIN_SET);
    HAL_GPIO_WritePin(gyro.port, gyro.mask, GPIO_PIN_SET);
    configure_pin(acc, GPIO_MODE_OUTPUT_PP, 0U);
    configure_pin(gyro, GPIO_MODE_OUTPUT_PP, 0U);
    CLEAR_BIT(SYSCFG->PMCR, SYSCFG_PMCR_PC3SO);
    const uint32_t select_mask = acc.mask | gyro.mask;
    return (SYSCFG->PMCR & SYSCFG_PMCR_PC3SO) == 0U &&
           (GPIOC->ODR & select_mask) == select_mask ? RMEC_OK : RMEC_ERROR_HARDWARE;
}

void stm32h7_spi2_write_select(stm32h7_spi_pin_t pin, bool high)
{
    HAL_GPIO_WritePin(pin.port, pin.mask, high ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static void release(const stm32h7_spi2_binding_t *binding)
{
    __HAL_RCC_SPI2_CLK_DISABLE();
    HAL_GPIO_DeInit(binding->sck.port, binding->sck.mask);
    HAL_GPIO_DeInit(binding->mosi.port, binding->mosi.mask | binding->miso.mask);
    MODIFY_REG(SYSCFG->PMCR, SYSCFG_PMCR_PC2SO, binding->previous_switch);
    /* SPI1 and SPI3 must stay unused while this binding owns the shared mux. */
    __HAL_RCC_SPI123_CONFIG(binding->previous_clock);
}

static void reset_spi2(void)
{
    __HAL_RCC_SPI2_FORCE_RESET();
    __HAL_RCC_SPI2_RELEASE_RESET();
    /* Complete a peripheral read after releasing RCC reset before writing
     * configuration. The first CFG1 write can otherwise lose MBR at -O2. */
    (void)SPI2->CFG1;
}

static rmec_status_t configure(void *context, const rmec_spi_config_t *config)
{
    stm32h7_spi2_binding_t *binding = context;
    if (__HAL_RCC_SPI1_IS_CLK_ENABLED() || __HAL_RCC_SPI2_IS_CLK_ENABLED() ||
        __HAL_RCC_SPI3_IS_CLK_ENABLED()) {
        return RMEC_ERROR_BUSY;
    }
    if (__HAL_RCC_GET_CLKP_SOURCE() != RCC_CLKPSOURCE_HSI ||
        (RCC->CR & (RCC_CR_HSIRDY | RCC_CR_HSIDIV)) != RCC_CR_HSIRDY ||
        (RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_HSI || SystemCoreClock != HSI_VALUE) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    uint32_t mbr = 0U;
    while (mbr < 7U && (HSI_VALUE >> (mbr + 1U)) > config->max_sck_hz) {
        ++mbr;
    }
    if ((HSI_VALUE >> (mbr + 1U)) > config->max_sck_hz) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    uint32_t cfg2 = SPI_CFG2_MASTER | SPI_CFG2_SSM | SPI_CFG2_AFCNTR;
    if ((config->mode & 1U) != 0U) {
        cfg2 |= SPI_CFG2_CPHA;
    }
    if ((config->mode & 2U) != 0U) {
        cfg2 |= SPI_CFG2_CPOL;
    }
    __HAL_RCC_SYSCFG_CLK_ENABLE();
    binding->previous_switch = SYSCFG->PMCR & SYSCFG_PMCR_PC2SO;
    binding->previous_clock = __HAL_RCC_GET_SPI123_SOURCE();
    __HAL_RCC_SPI123_CONFIG(RCC_SPI123CLKSOURCE_CLKP);
    __HAL_RCC_SPI2_CLK_ENABLE();
    reset_spi2();
    /* Keep the CRC width encoding equal to DSIZE while CRCEN is clear. */
    const uint32_t cfg1 = (7U << SPI_CFG1_DSIZE_Pos) | (7U << SPI_CFG1_CRCSIZE_Pos) |
                          (mbr << SPI_CFG1_MBR_Pos);
    SPI2->CFG1 = cfg1;
    /* Internal NSS must be high before enabling software NSS in master mode. */
    SPI2->CR1 = SPI_CR1_SSI;
    SPI2->CFG2 = cfg2;
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    configure_pin(binding->sck, GPIO_MODE_AF_PP, binding->alternate);
    configure_pin(binding->mosi, GPIO_MODE_AF_PP, binding->alternate);
    configure_pin(binding->miso, GPIO_MODE_AF_PP, binding->alternate);
    CLEAR_BIT(SYSCFG->PMCR, SYSCFG_PMCR_PC2SO);
    if (__HAL_RCC_GET_SPI123_SOURCE() != RCC_SPI123CLKSOURCE_CLKP ||
        (SYSCFG->PMCR & SYSCFG_PMCR_PC2SO) != 0U ||
        SPI2->CFG1 != cfg1 || SPI2->CFG2 != cfg2) {
        release(binding);
        return RMEC_ERROR_HARDWARE;
    }
    return RMEC_OK;
}

static rmec_status_t stop(void *context)
{
#ifdef RMEC_SPI2_DMA_BENCH
    /* This image reserves streams 0/1. Keep the SPI claim while a stream
     * still has access to the peripheral or the static transfer buffers. */
    if (__HAL_RCC_DMA1_IS_CLK_ENABLED() &&
        ((DMA1_Stream0->CR | DMA1_Stream1->CR) & DMA_SxCR_EN) != 0U) {
        return RMEC_ERROR_BUSY;
    }
#endif
    __HAL_RCC_SPI2_CLK_ENABLE();
    reset_spi2();
    release(context);
    return RMEC_OK;
}

static rmec_status_t begin(void *context, size_t len)
{
    stm32h7_spi2_binding_t *binding = context;
    if (!__HAL_RCC_SPI2_IS_CLK_ENABLED() ||
        (SPI2->CR1 & (SPI_CR1_SPE | SPI_CR1_CSTART)) != 0U) {
        return RMEC_ERROR_HARDWARE;
    }
    SPI2->IFCR = CLEAR_FLAGS;
    SPI2->CR2 = (uint32_t)len << SPI_CR2_TSIZE_Pos;
    SPI2->CR1 = SPI_CR1_SSI | SPI_CR1_SPE;
    binding->started = false;
    return RMEC_OK;
}

static void disable_after_transfer(void)
{
    /* Keep outputs active beyond EOT. CPU and kernel use the same HSI.
     * Execute at least two SCK periods of NOPs before clearing SPE. */
    const uint32_t mbr = (SPI2->CFG1 & SPI_CFG1_MBR) >> SPI_CFG1_MBR_Pos;
    for (uint32_t cycles = 1UL << (mbr + 2U); cycles != 0U; --cycles) {
        __NOP();
    }
    SPI2->CR1 = SPI_CR1_SSI;
    SPI2->IFCR = CLEAR_FLAGS;
}

static rmec_status_t poll(void *context, rmec_spi_step_t step, uint8_t *byte)
{
    stm32h7_spi2_binding_t *binding = context;
    if (!__HAL_RCC_SPI2_IS_CLK_ENABLED() || (SPI2->CR1 & SPI_CR1_SPE) == 0U) {
        return RMEC_ERROR_HARDWARE;
    }
    const uint32_t flags = SPI2->SR;
    if ((flags & TRANSFER_FAULTS) != 0U) {
        return RMEC_ERROR_HARDWARE;
    }
    switch (step) {
    case RMEC_SPI_TX:
        if ((flags & (SPI_SR_EOT | SPI_SR_SUSP)) != 0U ||
            (binding->started && (SPI2->CR1 & SPI_CR1_CSTART) == 0U)) {
            return RMEC_ERROR_HARDWARE;
        }
        if ((flags & SPI_SR_TXP) == 0U) {
            return RMEC_ERROR_BUSY;
        }
        *(__IO uint8_t *)&SPI2->TXDR = *byte;
        /* Preload the first frame before starting SCK. CSTART remains set
         * until the hardware completes or suspends the finite transfer. */
        if (!binding->started) {
            SET_BIT(SPI2->CR1, SPI_CR1_CSTART);
            binding->started = true;
        }
        break;
    case RMEC_SPI_RX:
        if ((flags & RX_PENDING) == 0U) {
            return RMEC_ERROR_BUSY;
        }
        *byte = *(__IO uint8_t *)&SPI2->RXDR;
        break;
    case RMEC_SPI_FINISH:
        if ((flags & RX_PENDING) != 0U) {
            return RMEC_ERROR_HARDWARE;
        }
        if ((flags & (SPI_SR_EOT | SPI_SR_TXC)) != (SPI_SR_EOT | SPI_SR_TXC)) {
            return RMEC_ERROR_BUSY;
        }
        disable_after_transfer();
        break;
    }
    return RMEC_OK;
}

static rmec_status_t abort_transfer(void *context)
{
    (void)context;
    if (!__HAL_RCC_SPI2_IS_CLK_ENABLED()) {
        return RMEC_ERROR_HARDWARE;
    }
    if ((SPI2->CR1 & SPI_CR1_SPE) == 0U) {
        SPI2->IFCR = CLEAR_FLAGS;
        return (SPI2->SR & RX_PENDING) == 0U ? RMEC_OK : RMEC_ERROR_HARDWARE;
    }
    if ((SPI2->CR1 & SPI_CR1_CSTART) != 0U) {
        SET_BIT(SPI2->CR1, SPI_CR1_CSUSP);
    }
    /* Fixed cleanup cap independent of the caller's timebase. */
    for (uint32_t poll_count = 0U; poll_count < 4096U; ++poll_count) {
        if ((SPI2->SR & (SPI_SR_SUSP | SPI_SR_EOT)) != 0U ||
            (SPI2->CR1 & SPI_CR1_CSTART) == 0U) {
            disable_after_transfer();
            return RMEC_OK;
        }
    }
    reset_spi2();
    return RMEC_ERROR_HARDWARE;
}

const rmec_spi_backend_t stm32h7_spi2_backend = {
    .context_status = context_status,
    .configure = configure,
    .stop = stop,
    .begin = begin,
    .poll = poll,
    .abort = abort_transfer,
};
#ifdef RMEC_SPI2_DMA_BENCH
/* Dedicated single-owner BMI088 candidate. DMA1 streams 0/1 follow the board example. */
#define DMA_RX_ERRORS (DMA_LISR_TEIF0 | DMA_LISR_DMEIF0 | DMA_LISR_FEIF0)
#define DMA_TX_ERRORS (DMA_LISR_TEIF1 | DMA_LISR_DMEIF1 | DMA_LISR_FEIF1)
#define DMA_RX_FLAGS (DMA_RX_ERRORS | DMA_LISR_TCIF0 | DMA_LISR_HTIF0)
#define DMA_TX_FLAGS (DMA_TX_ERRORS | DMA_LISR_TCIF1 | DMA_LISR_HTIF1)

_Alignas(32) static uint8_t dma_tx[32] __attribute__((section(".spi_dma")));
_Alignas(32) static uint8_t dma_rx[32] __attribute__((section(".spi_dma")));
static volatile uint32_t rx_result, tx_result;

/* Latch observations until the next exchange. An empty IRQ must not erase completion. */
void DMA1_Stream0_IRQHandler(void)
{
    const uint32_t flags = DMA1->LISR & DMA_RX_FLAGS;
    rx_result |= flags;
    DMA1->LIFCR = flags;
}

void DMA1_Stream1_IRQHandler(void)
{
    const uint32_t flags = DMA1->LISR & DMA_TX_FLAGS;
    tx_result |= flags;
    DMA1->LIFCR = flags;
}

rmec_status_t stm32h7_spi2_dma_exchange(const uint8_t *tx, uint8_t *rx, size_t length, uint32_t timeout)
{
    if (tx == NULL || length == 0U || length > sizeof dma_tx || timeout == 0U) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (context_status(true) != RMEC_OK) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    if (!__HAL_RCC_SPI2_IS_CLK_ENABLED()) {
        return RMEC_ERROR_HARDWARE;
    }
    __HAL_RCC_DMA1_CLK_ENABLE();
    if (((DMA1_Stream0->CR | DMA1_Stream1->CR) & DMA_SxCR_EN) != 0U ||
        (SPI2->CR1 & SPI_CR1_SPE) != 0U) {
        return RMEC_ERROR_BUSY;
    }
    const uint32_t cfg1 = SPI2->CFG1 & ~(SPI_CFG1_RXDMAEN | SPI_CFG1_TXDMAEN);
    const uint32_t cfg2 = SPI2->CFG2;
    for (size_t i = 0; i < length; ++i) { dma_tx[i] = tx[i]; }
    if ((SCB->CCR & SCB_CCR_DC_Msk) != 0U) {
        SCB_CleanDCache_by_Addr((uint32_t *)dma_tx, sizeof dma_tx);
        SCB_InvalidateDCache_by_Addr((uint32_t *)dma_rx, sizeof dma_rx);
    }
    __DSB();
    DMA1->LIFCR = DMA_RX_FLAGS | DMA_TX_FLAGS;
    rx_result = tx_result = 0U;
    DMAMUX1_Channel0->CCR = 39U;
    DMAMUX1_Channel1->CCR = 40U;
    DMA1_Stream0->PAR = (uint32_t)&SPI2->RXDR;
    DMA1_Stream1->PAR = (uint32_t)&SPI2->TXDR;
    DMA1_Stream0->M0AR = (uint32_t)dma_rx;
    DMA1_Stream1->M0AR = (uint32_t)dma_tx;
    DMA1_Stream0->NDTR = length;
    DMA1_Stream1->NDTR = length;
    const uint32_t control = DMA_SxCR_MINC | DMA_SxCR_TCIE | DMA_SxCR_TEIE | DMA_SxCR_DMEIE;
    DMA1_Stream0->FCR = DMA_SxFCR_FEIE;
    DMA1_Stream1->FCR = DMA_SxFCR_FEIE;
    NVIC_ClearPendingIRQ(DMA1_Stream0_IRQn);
    NVIC_ClearPendingIRQ(DMA1_Stream1_IRQn);
    HAL_NVIC_SetPriority(DMA1_Stream0_IRQn, 6U, 0U);
    HAL_NVIC_SetPriority(DMA1_Stream1_IRQn, 6U, 0U);
    NVIC_EnableIRQ(DMA1_Stream0_IRQn);
    NVIC_EnableIRQ(DMA1_Stream1_IRQn);
    SPI2->IFCR = CLEAR_FLAGS;
    SPI2->CR2 = (uint32_t)length << SPI_CR2_TSIZE_Pos;
    SPI2->CFG1 = cfg1 | SPI_CFG1_RXDMAEN | SPI_CFG1_TXDMAEN;
    DMA1_Stream0->CR = control | DMA_SxCR_EN;
    DMA1_Stream1->CR = control | DMA_SxCR_DIR_0 | DMA_SxCR_EN;
    SPI2->CR1 = SPI_CR1_SSI | SPI_CR1_SPE;
    const uint32_t start = HAL_GetTick();
    bool started = false;
    rmec_status_t result = RMEC_ERROR_TIMEOUT;
    for (uint32_t i = 0; i < 100000U && HAL_GetTick() - start < timeout; ++i) {
        if ((rx_result & DMA_RX_ERRORS) || (tx_result & DMA_TX_ERRORS) || (SPI2->SR & TRANSFER_FAULTS)) {
            result = RMEC_ERROR_HARDWARE;
            break;
        }
        if (!started && DMA1_Stream1->NDTR < length) {
            started = true;
            SPI2->CR1 |= SPI_CR1_CSTART;
        }
        if ((rx_result & DMA_LISR_TCIF0) && (tx_result & DMA_LISR_TCIF1) &&
            (SPI2->SR & (SPI_SR_EOT | SPI_SR_TXC)) == (SPI_SR_EOT | SPI_SR_TXC)) {
            result = RMEC_OK;
            break;
        }
    }
    DMA1_Stream0->CR &= ~DMA_SxCR_EN;
    DMA1_Stream1->CR &= ~DMA_SxCR_EN;
    NVIC_DisableIRQ(DMA1_Stream0_IRQn);
    NVIC_DisableIRQ(DMA1_Stream1_IRQn);
    bool restore_config = false;
    if (result == RMEC_OK) { disable_after_transfer(); }
    else if (abort_transfer(NULL) != RMEC_OK) {
        result = RMEC_ERROR_HARDWARE;
        restore_config = true;
    }
    if (!__HAL_RCC_SPI2_IS_CLK_ENABLED()) {
        return RMEC_ERROR_HARDWARE;
    }
    SPI2->CFG1 = cfg1;
    if (restore_config) {
        /* Abort may reset SPI2. Restore internal NSS before master mode. */
        SPI2->CR1 = SPI_CR1_SSI;
        SPI2->CFG2 = cfg2;
    }
    for (uint32_t i = 0; i < 4096U; ++i) {
        if (((DMA1_Stream0->CR | DMA1_Stream1->CR) & DMA_SxCR_EN) == 0U) {
            if (result == RMEC_OK && rx != NULL) {
                if ((SCB->CCR & SCB_CCR_DC_Msk) != 0U) {
                    SCB_InvalidateDCache_by_Addr((uint32_t *)dma_rx, sizeof dma_rx);
                }
                __DSB();
                for (size_t j = 0; j < length; ++j) { rx[j] = dma_rx[j]; }
            }
            return result;
        }
    }
    return RMEC_ERROR_HARDWARE;
}
#endif
