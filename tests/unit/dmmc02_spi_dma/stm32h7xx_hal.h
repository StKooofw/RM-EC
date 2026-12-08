#ifndef RMEC_SPI_DMA_TEST_HAL_H
#define RMEC_SPI_DMA_TEST_HAL_H

#include <stdbool.h>
#include <stdint.h>

#define __IO volatile
typedef struct { uint32_t CR1, CR2, CFG1, CFG2, SR, IFCR, TXDR, RXDR; } spi_regs_t;
typedef struct { uint32_t CR, FCR, PAR, M0AR, NDTR; } stream_regs_t;
typedef struct { uint32_t LISR, LIFCR; } dma_regs_t;
typedef struct { uint32_t CCR; } control_reg_t;
typedef struct { uint32_t CTRL; } systick_regs_t;
typedef struct { uint32_t CR, CFGR; } rcc_regs_t;
typedef struct { uint32_t PMCR; } syscfg_regs_t;
typedef struct { uint32_t ODR; } GPIO_TypeDef;
typedef struct { uint32_t Pin, Mode, Pull, Speed, Alternate; } GPIO_InitTypeDef;

extern spi_regs_t spi;
extern stream_regs_t streams[2];
extern dma_regs_t dma;
extern control_reg_t mux[2], scb;
extern systick_regs_t systick;
extern rcc_regs_t rcc;
extern syscfg_regs_t syscfg;
extern GPIO_TypeDef gpio_c;
extern uint32_t SystemCoreClock;
extern bool spi_clock;

#define SPI2 (&spi)
#define DMA1 (&dma)
#define DMA1_Stream0 (&streams[0])
#define DMA1_Stream1 (&streams[1])
#define DMAMUX1_Channel0 (&mux[0])
#define DMAMUX1_Channel1 (&mux[1])
#define SCB (&scb)
#define SysTick (&systick)
#define RCC (&rcc)
#define SYSCFG (&syscfg)
#define GPIOC (&gpio_c)

#define SPI_CR1_SPE (1U << 0)
#define SPI_CR1_CSTART (1U << 9)
#define SPI_CR1_CSUSP (1U << 10)
#define SPI_CR1_SSI (1U << 12)
#define SPI_CR2_TSIZE_Pos 0U
#define SPI_CFG1_DSIZE_Pos 0U
#define SPI_CFG1_CRCSIZE_Pos 16U
#define SPI_CFG1_RXDMAEN (1U << 14)
#define SPI_CFG1_TXDMAEN (1U << 15)
#define SPI_CFG1_MBR_Pos 28U
#define SPI_CFG1_MBR (7U << SPI_CFG1_MBR_Pos)
#define SPI_CFG2_MASTER (1U << 22)
#define SPI_CFG2_CPHA (1U << 24)
#define SPI_CFG2_CPOL (1U << 25)
#define SPI_CFG2_SSM (1U << 26)
#define SPI_CFG2_AFCNTR (1U << 31)
#define SPI_SR_RXP (1U << 0)
#define SPI_SR_TXP (1U << 1)
#define SPI_SR_EOT (1U << 3)
#define SPI_SR_TXTF (1U << 4)
#define SPI_SR_UDR (1U << 5)
#define SPI_SR_OVR (1U << 6)
#define SPI_SR_CRCE (1U << 7)
#define SPI_SR_TIFRE (1U << 8)
#define SPI_SR_MODF (1U << 9)
#define SPI_SR_SUSP (1U << 11)
#define SPI_SR_TXC (1U << 12)
#define SPI_SR_RXPLVL (3U << 13)
#define SPI_SR_RXWNE (1U << 15)
#define SPI_IFCR_EOTC SPI_SR_EOT
#define SPI_IFCR_TXTFC SPI_SR_TXTF
#define SPI_IFCR_UDRC SPI_SR_UDR
#define SPI_IFCR_OVRC SPI_SR_OVR
#define SPI_IFCR_CRCEC SPI_SR_CRCE
#define SPI_IFCR_TIFREC SPI_SR_TIFRE
#define SPI_IFCR_MODFC SPI_SR_MODF
#define SPI_IFCR_SUSPC SPI_SR_SUSP
#define DMA_LISR_FEIF0 (1U << 0)
#define DMA_LISR_DMEIF0 (1U << 2)
#define DMA_LISR_TEIF0 (1U << 3)
#define DMA_LISR_HTIF0 (1U << 4)
#define DMA_LISR_TCIF0 (1U << 5)
#define DMA_LISR_FEIF1 (1U << 6)
#define DMA_LISR_DMEIF1 (1U << 8)
#define DMA_LISR_TEIF1 (1U << 9)
#define DMA_LISR_HTIF1 (1U << 10)
#define DMA_LISR_TCIF1 (1U << 11)
#define DMA_SxCR_EN 1U
#define DMA_SxCR_DMEIE (1U << 1)
#define DMA_SxCR_TEIE (1U << 2)
#define DMA_SxCR_TCIE (1U << 4)
#define DMA_SxCR_DIR_0 (1U << 6)
#define DMA_SxCR_MINC (1U << 10)
#define DMA_SxFCR_FEIE (1U << 7)
#define SCB_CCR_DC_Msk (1U << 16)
#define SysTick_CTRL_ENABLE_Msk 1U
#define SysTick_CTRL_TICKINT_Msk 2U
#define DMA1_Stream0_IRQn 11
#define DMA1_Stream1_IRQn 12
#define GPIO_PIN_SET 1U
#define GPIO_PIN_RESET 0U
#define GPIO_MODE_OUTPUT_PP 1U
#define GPIO_MODE_AF_PP 2U
#define GPIO_SPEED_FREQ_LOW 0U
#define GPIO_NOPULL 0U
#define SYSCFG_PMCR_PC2SO (1U << 26)
#define SYSCFG_PMCR_PC3SO (1U << 27)
#define HSI_VALUE 64000000U
#define RCC_CR_HSIRDY (1U << 2)
#define RCC_CR_HSIDIV (3U << 3)
#define RCC_CFGR_SWS (7U << 3)
#define RCC_CFGR_SWS_HSI 0U
#define RCC_CLKPSOURCE_HSI 0U
#define RCC_SPI123CLKSOURCE_CLKP 4U

#define SET_BIT(reg, mask) ((reg) |= (mask))
#define CLEAR_BIT(reg, mask) ((reg) &= ~(mask))
#define MODIFY_REG(reg, mask, val) ((reg) = ((reg) & ~(mask)) | (val))
#define __HAL_RCC_SPI1_IS_CLK_ENABLED() false
#define __HAL_RCC_SPI2_IS_CLK_ENABLED() spi_clock
#define __HAL_RCC_SPI3_IS_CLK_ENABLED() false
#define __HAL_RCC_GET_CLKP_SOURCE() RCC_CLKPSOURCE_HSI
#define __HAL_RCC_GET_SPI123_SOURCE() RCC_SPI123CLKSOURCE_CLKP
#define __HAL_RCC_SPI123_CONFIG(value) ((void)(value))
#define __HAL_RCC_SPI2_CLK_ENABLE() (spi_clock = true)
#define __HAL_RCC_SPI2_CLK_DISABLE() (spi_clock = false)
#define __HAL_RCC_SPI2_FORCE_RESET() mock_spi_reset()
#define __HAL_RCC_SPI2_RELEASE_RESET() ((void)0)
#define __HAL_RCC_GPIOB_CLK_ENABLE() ((void)0)
#define __HAL_RCC_GPIOC_CLK_ENABLE() ((void)0)
#define __HAL_RCC_SYSCFG_CLK_ENABLE() ((void)0)
#define __HAL_RCC_DMA1_CLK_ENABLE() ((void)0)
#define __HAL_RCC_DMA1_IS_CLK_ENABLED() (1U)
#define __get_IPSR() 0U
#define __get_PRIMASK() 0U
#define __get_BASEPRI() 0U
#define __get_FAULTMASK() 0U
#define __NOP() ((void)0)
#define __DSB() ((void)0)

void mock_spi_reset(void);
void HAL_GPIO_Init(GPIO_TypeDef *port, GPIO_InitTypeDef *config);
void HAL_GPIO_DeInit(GPIO_TypeDef *port, uint32_t mask);
void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint32_t mask, uint32_t value);
uint32_t HAL_GetTick(void);
void SCB_CleanDCache_by_Addr(uint32_t *address, int32_t size);
void SCB_InvalidateDCache_by_Addr(uint32_t *address, int32_t size);
void NVIC_ClearPendingIRQ(int irq);
void NVIC_EnableIRQ(int irq);
void NVIC_DisableIRQ(int irq);
void HAL_NVIC_SetPriority(int irq, uint32_t priority, uint32_t subpriority);

#endif
