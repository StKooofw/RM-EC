#include "stm32h7_rs485.h"
#include "stm32h7xx_hal.h"

#define RX_ERRORS (USART_ISR_ORE | USART_ISR_FE | USART_ISR_NE | USART_ISR_PE)
#define CLEAR_RX_ERRORS (USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NECF | USART_ICR_PECF)

static rmec_status_t claim(const void *hardware)
{
    (void)hardware;
    return stm32h7_rs485_usart2_claim();
}

static void release(const void *hardware)
{
    (void)hardware;
    stm32h7_rs485_usart2_release();
}

static rmec_status_t quiesce(const void *hardware, rmec_rs485_link_t *link)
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

static rmec_status_t start(const void *hardware, bool enable_tx, bool *rolled_back)
{
    const stm32h7_rs485_pins_t *pins = hardware;
    uint32_t brr;
    const rmec_status_t status = stm32h7_rs485_usart2_preflight(&brr);
    if (status != RMEC_OK) {
        *rolled_back = true;
        return status;
    }

    pins->pins(false, false);
    if (pins->pins_isolated()) {
        stm32h7_rs485_usart2_clock_start();
        USART2->BRR = brr;
        USART2->CR3 = enable_tx ? USART_CR3_DEM : 0U;
        /* Route RX before enabling the receiver. Keep TX and DE isolated until ACK. */
        pins->pins(true, false);
        USART2->CR1 = USART_CR1_UE | USART_CR1_RE | (enable_tx ? USART_CR1_TE : 0U);
        const uint32_t expected = USART_ISR_REACK | (enable_tx ? USART_ISR_TEACK : 0U);
        if (stm32h7_rs485_wait_ack(expected) && (!enable_tx || stm32h7_rs485_de_valid())) {
            if (enable_tx) { pins->pins(true, true); }
            if (pins->sample_de() == RMEC_RS485_DE_LOW) { return RMEC_OK; }
        }
    }

    rmec_rs485_link_t link;
    *rolled_back = quiesce(hardware, &link) == RMEC_OK;
    return RMEC_ERROR_HARDWARE;
}

static rmec_rs485_sample_t sample(const void *hardware)
{
    const stm32h7_rs485_pins_t *pins = hardware;
    if (!(RCC->APB1LENR & RCC_APB1LENR_USART2EN)) {
        return (rmec_rs485_sample_t){.hardware_fault = true};
    }
    const uint32_t isr = USART2->ISR;
    const uint32_t cr1 = USART2->CR1;
    const bool rx_enabled = stm32h7_rs485_rx_enabled(isr, cr1);
    return (rmec_rs485_sample_t){
        .hardware_fault = !rx_enabled || !stm32h7_rs485_tx_enabled(isr, cr1),
        .link = {
            .de = pins->sample_de(),
            .usart_rx_enabled = rx_enabled,
        },
        .tx_ready = (isr & USART_ISR_TXE_TXFNF) != 0U,
        .tc = (isr & USART_ISR_TC) != 0U,
    };
}

static uint32_t clear_rx_errors(uint32_t isr)
{
    uint32_t gap = 0U;
    if (isr & USART_ISR_ORE) { gap |= RMEC_RS485_GAP_OVERRUN; }
    if (isr & USART_ISR_FE) { gap |= RMEC_RS485_GAP_FRAMING; }
    if (isr & USART_ISR_NE) { gap |= RMEC_RS485_GAP_NOISE; }
    if (isr & USART_ISR_PE) { gap |= RMEC_RS485_GAP_PARITY; }
    USART2->RQR = USART_RQR_RXFRQ;
    USART2->ICR = isr & CLEAR_RX_ERRORS;
    return gap;
}

static uint32_t write_byte(const void *hardware, uint8_t byte, bool flush_rx)
{
    (void)hardware;
    const uint32_t gap = flush_rx ? clear_rx_errors(USART2->ISR) : 0U;
    /* TDR writes clear TC in USART mode. The next sample observes the new tail. */
    USART2->TDR = byte;
    return gap;
}

static rmec_status_t receive(const void *hardware, bool tx_enabled, rmec_rs485_rx_event_t *event)
{
    const stm32h7_rs485_pins_t *pins = hardware;
    if (!(RCC->APB1LENR & RCC_APB1LENR_USART2EN)) { return RMEC_ERROR_HARDWARE; }
    const uint32_t isr = USART2->ISR;
    const uint32_t cr1 = USART2->CR1;
    if (pins->sample_de() != RMEC_RS485_DE_LOW || !stm32h7_rs485_rx_enabled(isr, cr1) ||
        (tx_enabled && !stm32h7_rs485_tx_enabled(isr, cr1))) {
        return RMEC_ERROR_HARDWARE;
    }
    if (isr & RX_ERRORS) {
        event->gap = clear_rx_errors(isr);
        return RMEC_OK;
    }
    if (!(isr & USART_ISR_RXNE_RXFNE)) { return RMEC_ERROR_BUSY; }
    event->byte = (uint8_t)USART2->RDR;
    return RMEC_OK;
}

const rmec_rs485_backend_t stm32h7_rs485_usart2_backend = {
    .claim = claim,
    .release = release,
    .start = start,
    .quiesce = quiesce,
    .sample = sample,
    .write = write_byte,
    .receive = receive,
};
