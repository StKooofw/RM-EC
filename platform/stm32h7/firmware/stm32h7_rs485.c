#include "stm32h7_rs485.h"
#include "stm32h7xx_hal.h"

#define ACK_POLL_LIMIT 100000U

static const stm32h7_rs485_pins_t *v1_pins;
static const stm32h7_rs485_pins_t *v1_pending_stop;
static bool tx_enabled;
static bool usart2_claimed;
static uint32_t expected_brr;
static uint32_t expected_pclk1;

static uint32_t lock_resources(void)
{
#if defined(STM32H723xx)
    const uint32_t mask = __get_PRIMASK();
    __disable_irq();
    return mask;
#else
    /* The legacy Host register fixture executes serially. */
    return 0U;
#endif
}

static void unlock_resources(uint32_t mask)
{
#if defined(STM32H723xx)
    __set_PRIMASK(mask);
#else
    (void)mask;
#endif
}

rmec_status_t stm32h7_rs485_usart2_claim(void)
{
    const uint32_t mask = lock_resources();
    rmec_status_t status = RMEC_ERROR_BUSY;
    if (!usart2_claimed && !(RCC->APB1LENR & RCC_APB1LENR_USART2EN)) {
        usart2_claimed = true;
        status = RMEC_OK;
    }
    unlock_resources(mask);
    return status;
}

void stm32h7_rs485_usart2_release(void)
{
    const uint32_t mask = lock_resources();
    usart2_claimed = false;
    unlock_resources(mask);
}

rmec_status_t stm32h7_rs485_usart2_preflight(uint32_t *brr)
{
    if (RCC->APB1LENR & RCC_APB1LENR_USART2EN) { return RMEC_ERROR_BUSY; }
    if ((RCC->D2CCIP2R & RCC_D2CCIP2R_USART28SEL) != 0U) { return RMEC_ERROR_NOT_SUPPORTED; }
    const uint32_t clock = HAL_RCC_GetPCLK1Freq();
    const uint32_t baud = 115200U;
    *brr = clock / baud + ((clock % baud) >= baud / 2U);
    if (*brr < 16U || *brr > 0xffffU) { return RMEC_ERROR_NOT_SUPPORTED; }
    /* Bind the divider to the input frequency used to compute it. */
    expected_pclk1 = clock;
    return RMEC_OK;
}

void stm32h7_rs485_usart2_clock_start(uint32_t brr)
{
    const uint32_t mask = lock_resources();
    __HAL_RCC_USART2_CLK_ENABLE();
    __HAL_RCC_USART2_FORCE_RESET();
    __HAL_RCC_USART2_RELEASE_RESET();
    expected_brr = brr;
    USART2->BRR = brr;
    unlock_resources(mask);
}

void stm32h7_rs485_usart2_clock_stop(void)
{
    const uint32_t mask = lock_resources();
    __HAL_RCC_USART2_CLK_DISABLE();
    unlock_resources(mask);
}

bool stm32h7_rs485_line_valid(bool sending)
{
    /* USART2 is exclusively owned, reset to 8N1 and used without IRQ or DMA. */
    const uint32_t cr1 = USART_CR1_UE | USART_CR1_RE | (sending ? USART_CR1_TE : 0U);
    return USART2->CR1 == cr1 && USART2->CR2 == 0U &&
           USART2->CR3 == (sending ? USART_CR3_DEM : 0U) &&
           USART2->PRESC == 0U && USART2->BRR == expected_brr &&
           (RCC->D2CCIP2R & RCC_D2CCIP2R_USART28SEL) == 0U &&
           HAL_RCC_GetPCLK1Freq() == expected_pclk1;
}

bool stm32h7_rs485_wait_ack(uint32_t expected)
{
    for (unsigned int poll = 0; poll < ACK_POLL_LIMIT; ++poll) {
        if ((USART2->ISR & (USART_ISR_REACK | USART_ISR_TEACK)) == expected) { return true; }
    }
    return false;
}

rmec_status_t stm32h7_rs485_quiesce(const void *hardware, rmec_rs485_link_t *link)
{
    const stm32h7_rs485_pins_t *pins = hardware;
    pins->pins(false, false); /* Disconnect the alternate function and drive DE low first. */
    *link = (rmec_rs485_link_t){.de = pins->sample_de()};
    bool uart_quiet = true;
    if (RCC->APB1LENR & RCC_APB1LENR_USART2EN) {
        USART2->CR1 = 0U;
        USART2->CR3 = 0U;
        uart_quiet = stm32h7_rs485_wait_ack(0U) && USART2->CR1 == 0U && USART2->CR3 == 0U;
        link->usart_rx_enabled = (USART2->ISR & USART_ISR_REACK) != 0U;
        if (uart_quiet) { stm32h7_rs485_usart2_clock_stop(); }
    }
    const bool gated = (RCC->APB1LENR & RCC_APB1LENR_USART2EN) == 0U;
    return uart_quiet && gated && pins->pins_isolated() ? RMEC_OK : RMEC_ERROR_HARDWARE;
}

rmec_status_t stm32h7_rs485_v1_start(const stm32h7_rs485_pins_t *pins, bool enable_tx)
{
    if (!pins || !pins->pins || !pins->sample_de || !pins->pins_active || !pins->pins_isolated) { return RMEC_ERROR_INVALID_PARAM; }
    if (v1_pending_stop) {
        stm32h7_rs485_v1_stop();
        if (v1_pending_stop) { return RMEC_ERROR_HARDWARE; }
    }
    rmec_status_t status = stm32h7_rs485_usart2_claim();
    if (status != RMEC_OK) { return status; }
    uint32_t brr;
    status = stm32h7_rs485_usart2_preflight(&brr);
    if (status != RMEC_OK) {
        stm32h7_rs485_usart2_release();
        return status;
    }
    pins->pins(false, false);
    if (!pins->pins_isolated()) {
        v1_pending_stop = pins;
        return RMEC_ERROR_HARDWARE;
    }
    stm32h7_rs485_usart2_clock_start(brr);
    USART2->CR3 = enable_tx ? USART_CR3_DEM : 0U;
    /* Route RX before enabling the receiver. Keep TX and DE isolated until ACK. */
    pins->pins(true, false);
    USART2->CR1 = USART_CR1_UE | USART_CR1_RE | (enable_tx ? USART_CR1_TE : 0U);
    v1_pins = pins;
    if (!stm32h7_rs485_wait_ack(USART_ISR_REACK | (enable_tx ? USART_ISR_TEACK : 0U)) ||
        !stm32h7_rs485_line_valid(enable_tx)) {
        stm32h7_rs485_v1_stop();
        return RMEC_ERROR_HARDWARE;
    }
    if (enable_tx) { pins->pins(true, true); }
    if (!pins->pins_active(enable_tx) || pins->sample_de() != RMEC_RS485_DE_LOW) {
        stm32h7_rs485_v1_stop();
        return RMEC_ERROR_HARDWARE;
    }
    tx_enabled = enable_tx;
    return RMEC_OK;
}

void stm32h7_rs485_v1_stop(void)
{
    /* Disable V1 I/O immediately. A failed stop still owns the physical port. */
    if (v1_pins) {
        v1_pending_stop = v1_pins;
        v1_pins = NULL;
    }
    if (!v1_pending_stop) { return; }
    rmec_rs485_link_t link;
    if (stm32h7_rs485_quiesce(v1_pending_stop, &link) == RMEC_OK) {
        v1_pending_stop = NULL;
        stm32h7_rs485_usart2_release();
    }
}

bool stm32h7_rs485_link_valid(uint32_t isr, bool sending)
{
    const uint32_t ack = USART_ISR_REACK | (sending ? USART_ISR_TEACK : 0U);
    return (isr & (USART_ISR_REACK | USART_ISR_TEACK)) == ack &&
           stm32h7_rs485_line_valid(sending);
}

static rmec_status_t v1_status(uint32_t *status, bool sending)
{
    if (RCC->APB1LENR & RCC_APB1LENR_USART2EN) {
        *status = USART2->ISR;
        if (v1_pins->pins_active(sending) && stm32h7_rs485_link_valid(*status, sending)) {
            return RMEC_OK;
        }
    }
    stm32h7_rs485_v1_stop();
    return RMEC_ERROR_HARDWARE;
}

rmec_status_t stm32h7_rs485_v1_receive(uint8_t *byte)
{
    if (!byte) { return RMEC_ERROR_INVALID_PARAM; }
    if (!v1_pins) { return RMEC_ERROR_NOT_INITIALIZED; }
    uint32_t status;
    if (v1_status(&status, tx_enabled) != RMEC_OK) { return RMEC_ERROR_HARDWARE; }
    /* PD4 also drives /RE. RXNE alone cannot establish a receive window. */
    if (v1_pins->sample_de() != RMEC_RS485_DE_LOW) {
        stm32h7_rs485_v1_stop();
        return RMEC_ERROR_HARDWARE;
    }
    if (status & (USART_ISR_ORE | USART_ISR_FE | USART_ISR_NE | USART_ISR_PE)) {
        (void)USART2->RDR;
        USART2->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NECF | USART_ICR_PECF;
        return RMEC_ERROR_HARDWARE;
    }
    if (!(status & USART_ISR_RXNE_RXFNE)) { return RMEC_ERROR_BUSY; }
    *byte = (uint8_t)USART2->RDR;
    return RMEC_OK;
}

static rmec_status_t wait_flag(uint32_t mask, uint32_t begin, bool before_first_write)
{
    for (unsigned int i = 0; i < 100000U && HAL_GetTick() - begin < 30U; ++i) {
        uint32_t status;
        if (v1_status(&status, true) != RMEC_OK) { return RMEC_ERROR_HARDWARE; }
        if (before_first_write && v1_pins->sample_de() != RMEC_RS485_DE_LOW) {
            stm32h7_rs485_v1_stop();
            return RMEC_ERROR_HARDWARE;
        }
        if ((status & mask) && (mask != USART_ISR_TC || v1_pins->sample_de() == RMEC_RS485_DE_LOW)) {
            return RMEC_OK;
        }
    }
    stm32h7_rs485_v1_stop();
    return RMEC_ERROR_TIMEOUT;
}

rmec_status_t stm32h7_rs485_v1_send(const uint8_t *data, size_t size)
{
    if (!data || size == 0U || size > 256U) { return RMEC_ERROR_INVALID_PARAM; }
    if (!v1_pins) { return RMEC_ERROR_NOT_INITIALIZED; }
    if (!tx_enabled) { return RMEC_ERROR_NOT_SUPPORTED; }
    const uint32_t begin = HAL_GetTick();
    for (size_t i = 0; i < size; ++i) {
        const rmec_status_t status = wait_flag(USART_ISR_TXE_TXFNF, begin, i == 0U);
        if (status != RMEC_OK) { return status; }
        USART2->TDR = data[i];
    }
    return wait_flag(USART_ISR_TC, begin, false);
}
