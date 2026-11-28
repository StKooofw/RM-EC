#include "rmec_rs485.h"
#include "stm32h7xx_hal.h"

static bool ready, tx_enabled;
void dmmc02_rs485_pins(bool active, bool tx);

static rmec_status_t start(bool enable_tx)
{
    if (ready || (RCC->APB1LENR & RCC_APB1LENR_USART2EN)) { return RMEC_ERROR_BUSY; }
    if ((RCC->D2CCIP2R & RCC_D2CCIP2R_USART28SEL) != 0U) { return RMEC_ERROR_NOT_SUPPORTED; }
    __HAL_RCC_USART2_CLK_ENABLE();
    __HAL_RCC_USART2_FORCE_RESET();
    __HAL_RCC_USART2_RELEASE_RESET();
    USART2->BRR = (HAL_RCC_GetPCLK1Freq() + 57600U) / 115200U;
    USART2->CR3 = enable_tx ? USART_CR3_DEM : 0U;
    USART2->CR1 = USART_CR1_UE | USART_CR1_RE | (enable_tx ? USART_CR1_TE : 0U);
    dmmc02_rs485_pins(true, enable_tx);
    tx_enabled = enable_tx;
    ready = true;
    return RMEC_OK;
}

static void stop(void)
{
    if (!ready) { return; }
    dmmc02_rs485_pins(false, false);
    USART2->CR1 = 0;
    __HAL_RCC_USART2_CLK_DISABLE();
    ready = false;
}

static rmec_status_t receive(uint8_t *byte)
{
    if (!byte) { return RMEC_ERROR_INVALID_PARAM; }
    if (!ready) { return RMEC_ERROR_NOT_INITIALIZED; }
    const uint32_t status = USART2->ISR;
    if (status & (USART_ISR_ORE | USART_ISR_FE | USART_ISR_NE | USART_ISR_PE)) {
        (void)USART2->RDR;
        USART2->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NECF | USART_ICR_PECF;
        return RMEC_ERROR_HARDWARE;
    }
    if (!(status & USART_ISR_RXNE_RXFNE)) { return RMEC_ERROR_BUSY; }
    *byte = (uint8_t)USART2->RDR;
    return RMEC_OK;
}

static bool wait_flag(uint32_t mask, uint32_t begin)
{
    for (unsigned int i = 0; i < 100000U && HAL_GetTick() - begin < 30U; ++i) {
        if (USART2->ISR & mask) { return true; }
    }
    return false;
}

static rmec_status_t send(const uint8_t *data, size_t size)
{
    if (!data || size == 0U || size > 256U) { return RMEC_ERROR_INVALID_PARAM; }
    if (!ready) { return RMEC_ERROR_NOT_INITIALIZED; }
    if (!tx_enabled) { return RMEC_ERROR_NOT_SUPPORTED; }
    const uint32_t begin = HAL_GetTick();
    for (size_t i = 0; i < size; ++i) {
        if (!wait_flag(USART_ISR_TXE_TXFNF, begin)) { stop(); return RMEC_ERROR_TIMEOUT; }
        USART2->TDR = data[i];
    }
    if (!wait_flag(USART_ISR_TC, begin)) { stop(); return RMEC_ERROR_TIMEOUT; }
    return RMEC_OK;
}
const rmec_rs485_port_t dmmc02_rs485 = {start, receive, send, stop};
