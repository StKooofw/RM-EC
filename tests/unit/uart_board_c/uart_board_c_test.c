#include "../../../bsp/board_c/rmec_uart_async.h"
#include "rmec_uart_async_backend.h"
#include "rmec_uart_inputs.h"
#include "stm32f4xx_hal.h"
#include "task.h"

#include <assert.h>
#include <stdlib.h>
#include <string.h>

USART_TypeDef usart3, usart6;
GPIO_TypeDef gpioc, gpiog;
RCC_TypeDef rcc;
TIM_TypeDef tim7;
static bool enabled[82], pending[82], sr_seen[2];
static uint32_t priority[82], ipsr, primask, basepri, faultmask;
uint32_t uart_board_c_mock_tick;
static unsigned sr_reads, dr_reads;
static uint32_t arrive_after_sr;
static uint32_t pclk1 = 42000000U, pclk2 = 84000000U;
static BaseType_t scheduler = taskSCHEDULER_RUNNING;

#ifndef RMEC_ROBOT_SERIAL_HOST
const rmec_time_source_t board_c_platform_time = {.now_ms = HAL_GetTick};
static const rmec_uart_async_profile_t dbus_profile = {
    .baud_rate = 100000U, .directions = RMEC_UART_ASYNC_RX,
    .data_bits = 8U, .stop_bits = 1U, .parity = RMEC_UART_PARITY_EVEN, .rx_idle = true,
};
static const rmec_uart_async_profile_t referee_profile = {
    .baud_rate = 115200U, .directions = RMEC_UART_ASYNC_RX,
    .data_bits = 8U, .stop_bits = 1U, .parity = RMEC_UART_PARITY_NONE,
};
#endif

uint32_t mock_read_sr(USART_TypeDef *usart)
{
    ++sr_reads;
    sr_seen[usart == USART6] = true;
    const uint32_t status = usart->SR;
    usart->SR |= arrive_after_sr;
    arrive_after_sr = 0U;
    return status;
}

uint32_t mock_read_dr(USART_TypeDef *usart)
{
    ++dr_reads;
    assert(sr_seen[usart == USART6]);
    assert(!(usart->CR1 & USART_CR1_RE) || !(usart->SR & USART_SR_PE) ||
           (usart->SR & USART_SR_RXNE));
    sr_seen[usart == USART6] = false;
    usart->SR &= ~(USART_SR_RXNE | USART_SR_IDLE | USART_SR_ORE |
                   USART_SR_FE | USART_SR_NE | USART_SR_PE);
    return usart->DR;
}

uint32_t HAL_RCC_GetPCLK1Freq(void) { return pclk1; }
uint32_t HAL_RCC_GetPCLK2Freq(void) { return pclk2; }
uint32_t HAL_GetTick(void) { return uart_board_c_mock_tick; }
uint32_t NVIC_GetEnableIRQ(IRQn_Type irq) { return enabled[irq]; }
void NVIC_EnableIRQ(IRQn_Type irq)
{
    if (irq == USART3_IRQn || irq == USART6_IRQn) {
        rmec_uart_async_t *uart = irq == USART3_IRQn ? &rmec_board_c_dbus_uart :
                                                       &rmec_board_c_referee_uart;
        assert(uart->status.state == RMEC_UART_ASYNC_RUNNING);
        assert(!pending[irq]);
    }
    enabled[irq] = true;
}
void NVIC_DisableIRQ(IRQn_Type irq) { enabled[irq] = false; }
void NVIC_ClearPendingIRQ(IRQn_Type irq) { pending[irq] = false; }
void HAL_NVIC_SetPriority(IRQn_Type irq, uint32_t preempt, uint32_t sub)
{
    assert(sub == 0U);
    assert(!enabled[irq]);
    priority[irq] = preempt;
}
uint32_t __get_IPSR(void) { return ipsr; }
uint32_t __get_PRIMASK(void) { return primask; }
uint32_t __get_BASEPRI(void) { return basepri; }
uint32_t __get_FAULTMASK(void) { return faultmask; }
void __disable_irq(void) { primask = 1U; }
void __DMB(void) {}
void __set_PRIMASK(uint32_t mask) { primask = mask; }
BaseType_t xTaskGetSchedulerState(void)
{
    assert(!ipsr && !primask && !basepri && !faultmask);
    return scheduler;
}

uint32_t uart_board_c_irq_priority(IRQn_Type irq) { return priority[irq]; }
void uart_board_c_set_irq_pending(IRQn_Type irq) { pending[irq] = true; }

void uart_board_c_enable_timebase(void)
{
    rcc.APB1ENR |= RCC_APB1ENR_TIM7EN;
    tim7.CR1 = TIM_CR1_CEN;
    tim7.DIER = TIM_DIER_UIE;
    NVIC_EnableIRQ(TIM7_IRQn);
}

#ifndef RMEC_ROBOT_SERIAL_HOST
static void inject(USART_TypeDef *usart, uint32_t status, uint32_t data, uint32_t time)
{
    usart->SR |= status;
    usart->DR = data;
    uart_board_c_mock_tick = time;
    ipsr = (usart == USART3 ? USART3_IRQn : USART6_IRQn) + 16U;
    if (usart == USART3) {
        rmec_board_c_dbus_uart_irq();
    } else {
        rmec_board_c_referee_uart_irq();
    }
    ipsr = 0U;
    assert(primask == 0U);
}

static size_t drain(rmec_uart_async_t *uart, rmec_uart_async_event_t *events, size_t capacity)
{
    size_t count = 0;
    assert(rmec_uart_async_rx_drain(uart, events, capacity, &count) == RMEC_OK);
    return count;
}

static void test_lifecycle(void)
{
    rmec_uart_async_t *dbus = &rmec_board_c_dbus_uart;
    rmec_uart_async_t *referee = &rmec_board_c_referee_uart;
    rmec_uart_async_status_t status;
    assert(rmec_uart_async_get_status(dbus, &status) == RMEC_OK);
    assert(status.state == RMEC_UART_ASYNC_UNINITIALIZED && status.capabilities.rx_idle);
    assert(dbus->rx_capacity == 63U && referee->rx_capacity == 511U);
    assert(rmec_board_uart_inputs.dbus == dbus && rmec_board_uart_inputs.referee == referee);
    assert(rmec_board_uart_inputs.time == &board_c_platform_time);
    uart_board_c_mock_tick = 1234U;
    assert(rmec_time_now_ms(rmec_board_uart_inputs.time) == uart_board_c_mock_tick);
    assert(rmec_board_uart_inputs.dbus_profile.stop_bits == 1U && rmec_board_uart_inputs.dbus_profile.rx_idle);
    assert(rmec_board_uart_inputs.referee_profile.baud_rate == 115200U);

    /* An existing V1 TX lease has only USART6's clock enabled. */
    rcc.APB2ENR = RCC_APB2ENR_USART6EN;
    usart6.BRR = 123U;
    assert(rmec_uart_async_init(referee, &referee_profile) == RMEC_ERROR_BUSY);
    assert(usart6.BRR == 123U && rcc.AHB1ENR == 0U);
    rcc.APB2ENR = 0U;
    enabled[USART6_IRQn] = true;
    assert(rmec_uart_async_init(referee, &referee_profile) == RMEC_ERROR_BUSY);
    assert(enabled[USART6_IRQn] && rcc.APB2ENR == 0U);
    enabled[USART6_IRQn] = false;

    rmec_uart_async_profile_t invalid = dbus_profile;
    invalid.directions = RMEC_UART_ASYNC_TX;
    invalid.rx_idle = false;
    assert(rmec_uart_async_init(dbus, &invalid) == RMEC_ERROR_NOT_SUPPORTED);
    invalid = dbus_profile;
    invalid.rx_idle = false;
    assert(rmec_uart_async_init(dbus, &invalid) == RMEC_ERROR_NOT_SUPPORTED);
    pclk1 /= 2U;
    assert(rmec_uart_async_init(dbus, &dbus_profile) == RMEC_ERROR_NOT_SUPPORTED);
    pclk1 *= 2U;

    const uint32_t unrelated = 1U << 29;
    rcc.AHB1ENR = unrelated;
    rcc.APB1RSTR = unrelated;
    gpiog.MODER = 1U << 28;
    gpiog.PUPDR = (1U << 28) | (3U << 18);
    gpiog.AFR[1] = 8U << 24;
    pending[USART3_IRQn] = pending[USART6_IRQn] = true;
    assert(rmec_uart_async_init(dbus, &rmec_board_uart_inputs.dbus_profile) == RMEC_OK);
    assert(rmec_uart_async_init(dbus, &dbus_profile) == RMEC_ERROR_BUSY);
    assert(rmec_uart_async_init(referee, &rmec_board_uart_inputs.referee_profile) == RMEC_OK);
    assert(rcc.AHB1ENR == (unrelated | RCC_AHB1ENR_GPIOCEN | RCC_AHB1ENR_GPIOGEN));
    assert(rcc.APB1RSTR == unrelated && rcc.APB2RSTR == 0U);
    assert(gpioc.MODER == (2U << 22) && gpioc.PUPDR == 0U && gpioc.AFR[1] == (7U << 12));
    assert(gpiog.MODER == ((1U << 28) | (2U << 18)) && gpiog.PUPDR == (1U << 28));
    assert(gpiog.AFR[1] == ((8U << 24) | (8U << 4)));
    assert(usart3.BRR == 420U && usart6.BRR == 729U);
    assert(usart3.CR1 == (USART_CR1_M | USART_CR1_PCE) && usart6.CR1 == 0U);
    assert(usart3.CR2 == 0U && usart3.CR3 == 0U && usart6.CR2 == 0U && usart6.CR3 == 0U);
    assert(priority[39] == 5U && priority[71] == 5U);
    assert(!pending[39] && !pending[71] && !enabled[39] && !enabled[71]);
    assert(rmec_uart_async_start(dbus) == RMEC_ERROR_NOT_INITIALIZED);
    uart_board_c_enable_timebase();
    pclk2 /= 2U;
    assert(rmec_uart_async_start(referee) == RMEC_ERROR_NOT_SUPPORTED);
    pclk2 *= 2U;
    usart3.SR = USART_SR_IDLE | USART_SR_RXNE;
    pending[39] = true;
    assert(rmec_uart_async_start(dbus) == RMEC_OK);
    assert(rmec_uart_async_start(referee) == RMEC_OK);
    assert(usart3.SR == 0U);
    assert(usart3.CR1 == (USART_CR1_M | USART_CR1_PCE | USART_CR1_UE | USART_CR1_RE |
                         USART_CR1_RXNEIE | USART_CR1_PEIE | USART_CR1_IDLEIE));
    assert(usart6.CR1 == (USART_CR1_UE | USART_CR1_RE | USART_CR1_RXNEIE));
    assert(usart3.CR3 == USART_CR3_EIE && usart6.CR3 == USART_CR3_EIE);
    assert(rmec_uart_async_stop(dbus) == RMEC_OK);
    assert(!enabled[39] && enabled[71]);
    const unsigned reads = sr_reads;
    inject(USART3, USART_SR_RXNE, 42U, 1U);
    assert(sr_reads == reads);
    assert(rmec_uart_async_start(dbus) == RMEC_OK && usart3.SR == 0U);
    assert(rmec_uart_async_deinit(dbus) == RMEC_ERROR_BUSY);
    assert(rmec_uart_async_stop(dbus) == RMEC_OK);
    assert(rmec_uart_async_deinit(dbus) == RMEC_OK);
    assert(!(rcc.APB1ENR & RCC_APB1ENR_USART3EN) && (rcc.APB1ENR & RCC_APB1ENR_TIM7EN));
    assert((rcc.AHB1ENR & RCC_AHB1ENR_GPIOCEN) && gpioc.MODER == 0U && gpioc.AFR[1] == 0U);
    assert(enabled[71] && (rcc.APB2ENR & RCC_APB2ENR_USART6EN));
    assert(rmec_uart_async_stop(referee) == RMEC_OK);
    assert(rmec_uart_async_deinit(referee) == RMEC_OK);
    assert(gpiog.MODER == (1U << 28) && gpiog.PUPDR == (1U << 28) &&
           gpiog.AFR[1] == (8U << 24));
}

static void test_context(void)
{
    rmec_uart_async_t *dbus = &rmec_board_c_dbus_uart;
    scheduler = taskSCHEDULER_NOT_STARTED;
    assert(rmec_uart_async_init(dbus, &dbus_profile) == RMEC_OK);
    assert(rmec_uart_async_start(dbus) == RMEC_ERROR_NOT_SUPPORTED);
    scheduler = taskSCHEDULER_SUSPENDED;
    assert(rmec_uart_async_deinit(dbus) == RMEC_ERROR_NOT_SUPPORTED);
    scheduler = taskSCHEDULER_RUNNING;
    uint32_t *masks[] = {&ipsr, &primask, &basepri, &faultmask};
    for (unsigned i = 0; i < sizeof masks / sizeof masks[0]; ++i) {
        *masks[i] = 1U;
        assert(rmec_uart_async_start(dbus) == RMEC_ERROR_NOT_SUPPORTED);
        assert(*masks[i] == 1U && !enabled[39]);
        *masks[i] = 0U;
    }
    primask = 1U;
    uintptr_t saved = dbus->binding->backend->enter_critical();
    dbus->binding->backend->exit_critical(saved);
    assert(saved == 1U && primask == 1U);
    primask = 0U;
    uart_board_c_enable_timebase();
    assert(rmec_uart_async_start(dbus) == RMEC_OK);
}

static void test_irq(void)
{
    rmec_uart_async_t *dbus = &rmec_board_c_dbus_uart;
    rmec_uart_async_t *referee = &rmec_board_c_referee_uart;
    rmec_uart_async_event_t events[3];
    uart_board_c_enable_timebase();
    assert(rmec_uart_async_init(dbus, &dbus_profile) == RMEC_OK);
    assert(rmec_uart_async_init(referee, &referee_profile) == RMEC_OK);
    assert(rmec_uart_async_start(dbus) == RMEC_OK);
    assert(rmec_uart_async_start(referee) == RMEC_OK);
    const unsigned initial_dr = dr_reads;
    inject(USART3, USART_SR_TXE | USART_SR_TC, 0xFFU, 0U);
    assert(dr_reads == initial_dr);
    inject(USART3, USART_SR_RXNE, 0x1A5U, UINT32_MAX);
    inject(USART3, USART_SR_IDLE, 0x1A5U, 0U);
    assert(dr_reads == initial_dr + 2U);
    assert(drain(dbus, events, 3U) == 2U && drain(referee, NULL, 0U) == 0U);
    assert(events[0].type == RMEC_UART_ASYNC_DATA && events[0].byte == 0xA5U &&
           events[0].timestamp_ms == UINT32_MAX);
    assert(events[1].type == RMEC_UART_ASYNC_IDLE && events[1].timestamp_ms == 0U);

    inject(USART3, USART_SR_RXNE | USART_SR_IDLE, 0x18U, 1U);
    assert(drain(dbus, events, 3U) == 1U && events[0].type == RMEC_UART_ASYNC_GAP);
    assert(events[0].gap_reasons == RMEC_UART_ASYNC_GAP_AMBIGUOUS &&
           events[0].known_dropped == 1U && !events[0].unknown_loss);
    arrive_after_sr = USART_SR_RXNE;
    inject(USART3, USART_SR_IDLE, 0x27U, 2U);
    assert(drain(dbus, events, 3U) == 1U && events[0].type == RMEC_UART_ASYNC_GAP);
    assert(events[0].gap_reasons == RMEC_UART_ASYNC_GAP_AMBIGUOUS);

    const unsigned before_pe = dr_reads;
    inject(USART3, USART_SR_PE, 0x42U, 3U);
    assert(dr_reads == before_pe && (usart3.SR & USART_SR_PE));
    assert(!(usart3.CR1 & (USART_CR1_PEIE | USART_CR1_IDLEIE)));
    assert(usart3.CR1 & USART_CR1_RXNEIE);
    assert(drain(dbus, events, 3U) == 0U);
    inject(USART3, USART_SR_RXNE, 0x42U, 4U);
    assert(dr_reads == before_pe + 1U && !(usart3.SR & (USART_SR_PE | USART_SR_RXNE)));
    assert((usart3.CR1 & (USART_CR1_PEIE | USART_CR1_IDLEIE)) ==
           (USART_CR1_PEIE | USART_CR1_IDLEIE));
    assert(drain(dbus, events, 3U) == 1U && events[0].type == RMEC_UART_ASYNC_GAP);
    assert(events[0].gap_reasons == RMEC_UART_ASYNC_GAP_PARITY &&
           events[0].known_dropped == 1U && !events[0].unknown_loss);

    inject(USART6, USART_SR_IDLE, 0xFFU, 5U);
    inject(USART6, USART_SR_RXNE, 0x65U, 6U);
    assert(drain(referee, events, 3U) == 1U && events[0].type == RMEC_UART_ASYNC_DATA);
    assert(events[0].byte == 0x65U && events[0].timestamp_ms == 6U);
    inject(USART6, USART_SR_RXNE, 0x66U, 7U);
    inject(USART6, USART_SR_ORE | USART_SR_FE | USART_SR_NE | USART_SR_RXNE, 0x67U, 8U);
    inject(USART6, USART_SR_RXNE, 0x68U, 9U);
    assert(drain(referee, events, 3U) == 2U && events[0].type == RMEC_UART_ASYNC_GAP);
    assert(events[0].gap_reasons == (RMEC_UART_ASYNC_GAP_OVERRUN |
           RMEC_UART_ASYNC_GAP_FRAMING | RMEC_UART_ASYNC_GAP_NOISE));
    assert(events[0].known_dropped == 2U && events[0].unknown_loss);
    assert(events[1].type == RMEC_UART_ASYNC_DATA && events[1].byte == 0x68U &&
           events[0].rx_generation == events[1].rx_generation);
    inject(USART6, USART_SR_FE, 0xFFU, 10U);
    assert(drain(referee, events, 3U) == 1U && events[0].type == RMEC_UART_ASYNC_GAP);
    assert(events[0].gap_reasons == RMEC_UART_ASYNC_GAP_FRAMING &&
           events[0].known_dropped == 0U && events[0].unknown_loss);
    assert(drain(dbus, events, 3U) == 0U);
}

static void test_unexpected_sources(void)
{
    rmec_uart_async_t *uart = &rmec_board_c_referee_uart;
    const struct {
        uint32_t cr1, cr2, cr3, flags;
    } extra[] = {
        {USART_CR1_TXEIE, 0U, 0U, USART_SR_TXE},
        {USART_CR1_TCIE, 0U, 0U, USART_SR_TC},
        {USART_CR1_IDLEIE, 0U, 0U, USART_SR_IDLE},
        {USART_CR1_PEIE, 0U, 0U, USART_SR_RXNE},
        {USART_CR1_TE, 0U, 0U, USART_SR_RXNE},
        {0U, USART_CR2_LBDIE, 0U, USART_SR_RXNE},
        {0U, 0U, USART_CR3_DMAR, USART_SR_RXNE},
        {0U, 0U, USART_CR3_DMAT, USART_SR_RXNE},
        {0U, 0U, USART_CR3_CTSIE, USART_SR_RXNE},
    };
    for (size_t i = 0U; i < sizeof extra / sizeof extra[0]; ++i) {
        assert(rmec_uart_async_init(uart, &referee_profile) == RMEC_OK);
        assert(rmec_uart_async_start(uart) == RMEC_OK);
        inject(USART6, USART_SR_RXNE, 0x11U, 42U);
        usart6.CR1 |= extra[i].cr1;
        usart6.CR2 |= extra[i].cr2;
        usart6.CR3 |= extra[i].cr3;
        const unsigned before = dr_reads;
        /* A DMA read may consume the byte without an RX interrupt. */
        if (!(extra[i].cr3 & USART_CR3_DMAR)) {
            inject(USART6, extra[i].flags, 0x22U, 43U);
            assert(!enabled[USART6_IRQn] && dr_reads == before);
        }
        rmec_uart_async_event_t event;
        size_t count = 0U;
        assert(rmec_uart_async_rx_drain(uart, &event, 1U, &count) == RMEC_ERROR_HARDWARE);
        assert(!enabled[USART6_IRQn] && dr_reads == before);
        assert(count == 1U && event.type == RMEC_UART_ASYNC_GAP && event.unknown_loss &&
               event.gap_reasons == RMEC_UART_ASYNC_GAP_HARDWARE && event.known_dropped == 1U);
        assert(rmec_uart_async_stop(uart) == RMEC_OK);
        assert(rmec_uart_async_deinit(uart) == RMEC_OK);

        assert(rmec_uart_async_init(uart, &referee_profile) == RMEC_OK);
        const uint32_t generation = uart->status.run_generation;
        usart6.CR1 |= extra[i].cr1;
        usart6.CR2 |= extra[i].cr2;
        usart6.CR3 |= extra[i].cr3;
        assert(rmec_uart_async_start(uart) == RMEC_ERROR_HARDWARE);
        assert(!enabled[USART6_IRQn] && uart->status.run_generation == generation);
        assert(rmec_uart_async_deinit(uart) == RMEC_OK);
    }
}

static void test_fault(void)
{
    rmec_uart_async_t *dbus = &rmec_board_c_dbus_uart;
    rmec_uart_async_event_t event;
    size_t count = 0;
    uart_board_c_enable_timebase();
    test_unexpected_sources();
    assert(rmec_uart_async_init(dbus, &dbus_profile) == RMEC_OK);
    assert(rmec_uart_async_start(dbus) == RMEC_OK);
    inject(USART3, USART_SR_RXNE, 1U, 40U);
    tim7.DIER = 0U;
    const unsigned reads = sr_reads;
    inject(USART3, USART_SR_RXNE, 2U, 41U);
    assert(!enabled[39] && sr_reads == reads);
    assert(rmec_uart_async_rx_drain(dbus, &event, 1U, &count) == RMEC_ERROR_HARDWARE);
    assert(count == 1U && event.type == RMEC_UART_ASYNC_GAP &&
           event.gap_reasons == RMEC_UART_ASYNC_GAP_HARDWARE && event.unknown_loss &&
           event.known_dropped == 1U && event.timestamp_ms == 41U);
    assert(rmec_uart_async_stop(dbus) == RMEC_OK);
    assert(rmec_uart_async_deinit(dbus) == RMEC_OK);
    uart_board_c_enable_timebase();
    assert(rmec_uart_async_init(dbus, &dbus_profile) == RMEC_OK);
    assert(rmec_uart_async_start(dbus) == RMEC_OK);
    rcc.APB1ENR &= ~RCC_APB1ENR_USART3EN;
    inject(USART3, USART_SR_IDLE, 0U, 42U);
    assert(!enabled[39]);
    assert(rmec_uart_async_stop(dbus) == RMEC_ERROR_HARDWARE);
    assert(rmec_uart_async_deinit(dbus) == RMEC_OK);
    assert(rmec_uart_async_init(dbus, &dbus_profile) == RMEC_OK);
    const uint32_t generation = dbus->status.run_generation;
    usart3.CR2 |= USART_CR2_STOP;
    assert(rmec_uart_async_start(dbus) == RMEC_ERROR_HARDWARE);
    assert(!enabled[39] && !(usart3.CR1 & (USART_CR1_UE | USART_CR1_RE)));
    assert(dbus->status.state == RMEC_UART_ASYNC_FAULTED &&
           dbus->status.run_generation == generation);
    assert(rmec_uart_async_deinit(dbus) == RMEC_OK);

    assert(rmec_uart_async_init(dbus, &dbus_profile) == RMEC_OK);
    gpioc.MODER &= ~(3U << 22U);
    assert(rmec_uart_async_start(dbus) == RMEC_ERROR_HARDWARE);
    assert(!enabled[39] && dbus->status.run_generation == generation);
    assert(rmec_uart_async_deinit(dbus) == RMEC_OK);

    for (unsigned trial = 0; trial < 4U; ++trial) {
        assert(rmec_uart_async_init(dbus, &dbus_profile) == RMEC_OK);
        assert(rmec_uart_async_start(dbus) == RMEC_OK);
        inject(USART3, USART_SR_RXNE, 0x11U, 42U);
        if (trial == 0U) { pclk1 /= 2U; }
        else if (trial == 3U) { rcc.AHB1ENR &= ~RCC_AHB1ENR_GPIOCEN; }
        else { usart3.BRR ^= 1U; }
        if (trial >= 2U) {
            const unsigned before = dr_reads;
            inject(USART3, USART_SR_RXNE, 0x22U, 43U);
            assert(!enabled[39] && dr_reads == before);
        }
        assert(rmec_uart_async_rx_drain(dbus, &event, 1U, &count) == RMEC_ERROR_HARDWARE);
        assert(count == 1U && event.type == RMEC_UART_ASYNC_GAP &&
               event.gap_reasons == RMEC_UART_ASYNC_GAP_HARDWARE && event.known_dropped == 1U);
        pclk1 = 42000000U;
        assert(rmec_uart_async_stop(dbus) == RMEC_OK);
        assert(rmec_uart_async_deinit(dbus) == RMEC_OK);
    }

    const struct {
        uint32_t cr1, cr3;
    } lost[] = {
        {USART_CR1_PCE, 0U}, {USART_CR1_M, 0U}, {USART_CR1_OVER8, 0U},
        {USART_CR1_RE, 0U}, {USART_CR1_RXNEIE, 0U}, {USART_CR1_IDLEIE, 0U},
        {USART_CR1_PEIE, 0U}, {USART_CR1_IDLEIE | USART_CR1_PEIE, 0U},
        {0U, USART_CR3_EIE}, {0U, 0U}, /* Last case disables the NVIC line. */
    };
    for (size_t i = 0U; i < sizeof lost / sizeof lost[0]; ++i) {
        const bool nvic = !lost[i].cr1 && !lost[i].cr3;
        for (unsigned via_irq = 0; via_irq <= (nvic ? 0U : 1U); ++via_irq) {
            assert(rmec_uart_async_init(dbus, &dbus_profile) == RMEC_OK);
            assert(rmec_uart_async_start(dbus) == RMEC_OK);
            inject(USART3, USART_SR_RXNE, 0x11U, 42U);
            usart3.CR1 ^= lost[i].cr1;
            usart3.CR3 &= ~lost[i].cr3;
            if (nvic) { NVIC_DisableIRQ(USART3_IRQn); }
            const unsigned before_loss = dr_reads;
            if (via_irq) {
                inject(USART3, USART_SR_RXNE, 0x22U, 43U);
                assert(!enabled[39]);
            }
            assert(rmec_uart_async_rx_drain(dbus, &event, 1U, &count) == RMEC_ERROR_HARDWARE);
            assert(!enabled[39] && dr_reads == before_loss);
            assert(count == 1U && event.type == RMEC_UART_ASYNC_GAP &&
                   event.gap_reasons == RMEC_UART_ASYNC_GAP_HARDWARE && event.unknown_loss &&
                   event.known_dropped == 1U);
            assert(rmec_uart_async_stop(dbus) == RMEC_OK);
            assert(rmec_uart_async_deinit(dbus) == RMEC_OK);
        }
    }

    assert(rmec_uart_async_init(dbus, &dbus_profile) == RMEC_OK);
    assert(rmec_uart_async_start(dbus) == RMEC_OK);
    const unsigned before_dr = dr_reads;
    inject(USART3, USART_SR_PE, 0U, 42U);
    usart3.CR1 |= USART_CR1_TXEIE;
    inject(USART3, USART_SR_TXE, 0U, 43U);
    assert(!enabled[USART3_IRQn] && dr_reads == before_dr);
    assert(rmec_uart_async_rx_drain(dbus, &event, 1U, &count) == RMEC_ERROR_HARDWARE);
    assert(count == 1U && event.gap_reasons == RMEC_UART_ASYNC_GAP_HARDWARE);
    assert(rmec_uart_async_deinit(dbus) == RMEC_OK);

    assert(rmec_uart_async_init(dbus, &dbus_profile) == RMEC_OK);
    assert(rmec_uart_async_start(dbus) == RMEC_OK);
    const unsigned before_noise = dr_reads;
    inject(USART3, USART_SR_PE | USART_SR_NE, 0U, 43U);
    assert(!enabled[39] && dr_reads == before_noise);
    assert(rmec_uart_async_rx_drain(dbus, &event, 1U, &count) == RMEC_ERROR_HARDWARE);
    assert(count == 1U && event.type == RMEC_UART_ASYNC_GAP &&
           event.gap_reasons == (RMEC_UART_ASYNC_GAP_HARDWARE | RMEC_UART_ASYNC_GAP_PARITY |
                                 RMEC_UART_ASYNC_GAP_NOISE));
}

int main(int argc, char **argv)
{
#ifdef _MSC_VER
    _set_error_mode(_OUT_TO_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
    assert(argc == 2);
    if (strcmp(argv[1], "lifecycle") == 0) {
        test_lifecycle();
    } else if (strcmp(argv[1], "context") == 0) {
        test_context();
    } else if (strcmp(argv[1], "irq") == 0) {
        test_irq();
    } else if (strcmp(argv[1], "fault") == 0) {
        test_fault();
    } else {
        return 1;
    }
    return 0;
}
#endif
