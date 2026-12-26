#include "stm32h7_spi.h"
#include "stm32h7xx_hal.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "line %d: %s\n", __LINE__, #condition); exit(EXIT_FAILURE); \
} } while (0)

spi_regs_t spi;
stream_regs_t streams[2];
dma_regs_t dma;
control_reg_t mux[2], scb;
systick_regs_t systick;
rcc_regs_t rcc;
syscfg_regs_t syscfg;
GPIO_TypeDef gpio_c;
uint32_t SystemCoreClock = HSI_VALUE;
bool spi_clock;

static unsigned int resets, ticks, cleans, invalidations;
static bool irq_enabled[2];
static bool complete;
static uint32_t expected_cfg1, expected_cfg2;
static uint8_t *rx_line, *tx_line;

rmec_status_t stm32h7_spi2_dma_exchange(const uint8_t *tx, uint8_t *rx,
                                        size_t length, uint32_t timeout);
void DMA1_Stream0_IRQHandler(void);
void DMA1_Stream1_IRQHandler(void);

void mock_spi_reset(void)
{
    ++resets;
    spi = (spi_regs_t){0};
}

void HAL_GPIO_Init(GPIO_TypeDef *port, GPIO_InitTypeDef *config)
{
    (void)port;
    (void)config;
}

void HAL_GPIO_DeInit(GPIO_TypeDef *port, uint32_t mask)
{
    (void)port;
    (void)mask;
}

void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint32_t mask, uint32_t value)
{
    if (value) { port->ODR |= mask; }
    else { port->ODR &= ~mask; }
}

uint32_t HAL_GetTick(void)
{
    if ((spi.CR1 & SPI_CR1_SPE) && (streams[1].CR & DMA_SxCR_EN)) {
        if (!(spi.CR1 & SPI_CR1_CSTART)) {
            streams[1].NDTR = 0U;
        } else if (complete) {
            CHECK((spi.CFG1 & ~(SPI_CFG1_RXDMAEN | SPI_CFG1_TXDMAEN)) == expected_cfg1);
            CHECK(spi.CFG2 == expected_cfg2);
            CHECK(tx_line[0] == 0x12 && tx_line[1] == 0x34);
            CHECK(rx_line != NULL);
            rx_line[0] = 0xA5;
            rx_line[1] = 0x5A;
            spi.SR = SPI_SR_EOT | SPI_SR_TXC;
            dma.LISR = DMA_LISR_TCIF0 | DMA_LISR_TCIF1;
            CHECK(irq_enabled[0] && irq_enabled[1]);
            DMA1_Stream0_IRQHandler();
            DMA1_Stream1_IRQHandler();
            /* A pending second IRQ can arrive after the flags were cleared. */
            dma.LISR = 0U;
            DMA1_Stream0_IRQHandler();
            DMA1_Stream1_IRQHandler();
        }
    }
    return ticks++;
}

static void check_cache_line(uint32_t *address, int32_t size)
{
    CHECK(((uintptr_t)address % 32U) == 0U && size == 32);
    CHECK(((streams[0].CR | streams[1].CR) & DMA_SxCR_EN) == 0U);
}

void SCB_CleanDCache_by_Addr(uint32_t *address, int32_t size)
{
    check_cache_line(address, size);
    tx_line = (uint8_t *)address;
    ++cleans;
}

void SCB_InvalidateDCache_by_Addr(uint32_t *address, int32_t size)
{
    check_cache_line(address, size);
    rx_line = (uint8_t *)address;
    CHECK(rx_line != tx_line);
    ++invalidations;
}

void NVIC_ClearPendingIRQ(int irq) { (void)irq; }
void NVIC_EnableIRQ(int irq) { irq_enabled[irq - DMA1_Stream0_IRQn] = true; }
void NVIC_DisableIRQ(int irq) { irq_enabled[irq - DMA1_Stream0_IRQn] = false; }
void HAL_NVIC_SetPriority(int irq, uint32_t priority, uint32_t subpriority)
{
    (void)irq;
    (void)priority;
    (void)subpriority;
}

int main(void)
{
    stm32h7_spi2_binding_t binding = {0};
    const rmec_spi_config_t config = {.mode = RMEC_SPI_MODE_3, .max_sck_hz = 1000000U};
    const uint8_t tx[] = {0x12, 0x34};
    uint8_t rx[] = {0xCC, 0xCC};
    systick.CTRL = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk;
    rcc.CR = RCC_CR_HSIRDY;
    scb.CCR = SCB_CCR_DC_Msk;
    CHECK(stm32h7_spi2_backend.configure(&binding, &config) == RMEC_OK);
    expected_cfg1 = spi.CFG1;
    expected_cfg2 = spi.CFG2;
    CHECK((expected_cfg2 & SPI_CFG2_MASTER) != 0U);

    /* Only a lost peripheral clock should trigger the device restart path. */
    systick.CTRL = 0U;
    CHECK(stm32h7_spi2_dma_exchange(tx, rx, sizeof tx, 5U) == RMEC_ERROR_NOT_SUPPORTED);
    systick.CTRL = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk;
    spi_clock = false;
    CHECK(stm32h7_spi2_dma_exchange(tx, rx, sizeof tx, 5U) == RMEC_ERROR_HARDWARE);
    CHECK(!spi_clock && !irq_enabled[0] && !irq_enabled[1]);
    CHECK(cleans == 0U && invalidations == 0U && rx[0] == 0xCC && rx[1] == 0xCC);
    spi_clock = true;

    /* No SUSP/EOT arrives after CSTART, so abort must reset SPI2. */
    CHECK(stm32h7_spi2_dma_exchange(tx, rx, sizeof tx, 5U) == RMEC_ERROR_HARDWARE);
    CHECK(resets == 2U && rx[0] == 0xCC && rx[1] == 0xCC);
    CHECK(!irq_enabled[0] && !irq_enabled[1]);
    CHECK(((streams[0].CR | streams[1].CR) & DMA_SxCR_EN) == 0U);
    CHECK(cleans == 1U && invalidations == 1U);
    CHECK(spi.CFG1 == expected_cfg1 && spi.CFG2 == expected_cfg2);

    /* A stream that still reports EN owns its buffer even after an error. */
    streams[0].CR = DMA_SxCR_EN;
    CHECK(stm32h7_spi2_backend.stop(&binding) == RMEC_ERROR_BUSY);
    CHECK(spi_clock && resets == 2U && streams[0].CR == DMA_SxCR_EN);
    CHECK(stm32h7_spi2_dma_exchange(tx, rx, sizeof tx, 5U) == RMEC_ERROR_BUSY);
    CHECK(cleans == 1U && invalidations == 1U);
    CHECK(rx[0] == 0xCC && rx[1] == 0xCC);
    streams[0].CR = 0U;

    complete = true;
    CHECK(stm32h7_spi2_dma_exchange(tx, rx, sizeof tx, 5U) == RMEC_OK);
    CHECK(rx[0] == 0xA5 && rx[1] == 0x5A);
    CHECK(cleans == 2U && invalidations == 3U);
    CHECK(spi.CFG1 == expected_cfg1 && spi.CFG2 == expected_cfg2);
    CHECK(!irq_enabled[0] && !irq_enabled[1]);
    CHECK(((streams[0].CR | streams[1].CR) & DMA_SxCR_EN) == 0U);
    CHECK(stm32h7_spi2_backend.stop(&binding) == RMEC_OK);
    CHECK(!spi_clock && resets == 3U);
    return EXIT_SUCCESS;
}
