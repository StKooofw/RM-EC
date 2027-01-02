#include "stm32h7_uart.h"

#include "stm32h7xx_hal.h"
#include "task.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                        \
            exit(EXIT_FAILURE);                                                                    \
        }                                                                                          \
    } while (0)

mock_systick_t mock_systick = {.CTRL = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk};
mock_rcc_t mock_rcc;
USART_TypeDef mock_usart1;
uint32_t SystemCoreClock = 64000000U;
uint32_t mock_mux = UINT32_MAX;
int mock_timer_enabled, mock_uart_enabled;
uint32_t mock_gpio_enabled;

static mock_tim5_t timer;
static int lose_prescaler, freeze_counter, switch_clock, lose_rx_mode;
static uint32_t ipsr, primask, basepri, faultmask;
static uint32_t hal_tick;
static int scheduler = taskSCHEDULER_RUNNING;
static unsigned sleeps;
static GPIO_TypeDef port;
static const stm32h7_uart_binding_t binding = {
    .instance = USART1,
    .port = &port,
    .tx_pin = 1U << 9,
    .rx_pin = 1U << 10,
    .alternate = 7U,
};

static int reserved_irq;
uint32_t NVIC_GetEnableIRQ(int irq)
{
    return irq == reserved_irq;
}

mock_tim5_t *mock_timer(void)
{
    if (lose_prescaler) { timer.PSC = 0U; }
    if ((timer.CR1 & TIM_CR1_CEN) != 0U && mock_timer_enabled != 0 && !freeze_counter) {
        timer.CNT += 50U;
    }
    return &timer;
}

uint32_t __get_IPSR(void)
{
    return ipsr;
}
uint32_t __get_PRIMASK(void)
{
    return primask;
}
uint32_t __get_BASEPRI(void)
{
    return basepri;
}
uint32_t __get_FAULTMASK(void)
{
    return faultmask;
}
uint32_t HAL_RCC_GetPCLK1Freq(void)
{
    return SystemCoreClock;
}
uint32_t HAL_RCC_GetPCLK2Freq(void)
{
    return SystemCoreClock;
}

unsigned int test_pin_index(uint32_t mask)
{
    unsigned int pin = 0U;
    while ((1U << pin) != mask) { ++pin; CHECK(pin < 16U); }
    return pin;
}

void HAL_GPIO_Init(GPIO_TypeDef *gpio, const GPIO_InitTypeDef *pins)
{
    CHECK(pins->Mode == GPIO_MODE_AF_PP && pins->Alternate == binding.alternate);
    if (switch_clock) { mock_mux = 1U << 3; }
    if (lose_rx_mode && pins->Pin == binding.rx_pin) { return; }
    const unsigned pin = test_pin_index(pins->Pin);
    const unsigned af = 4U * (pin % 8U);
    gpio->MODER = (gpio->MODER & ~(3U << (2U * pin))) | (pins->Mode << (2U * pin));
    gpio->AFR[pin / 8U] = (gpio->AFR[pin / 8U] & ~(15U << af)) | (pins->Alternate << af);
    gpio->OTYPER &= ~pins->Pin;
    gpio->configured |= pins->Pin;
    if (pins->Pull == GPIO_PULLUP) {
        gpio->pulled_up |= pins->Pin;
    }
}

void HAL_GPIO_DeInit(GPIO_TypeDef *gpio, uint32_t pins)
{
    CHECK(mock_gpio_enabled);
    for (unsigned pin = 0U; pin < 16U; ++pin) {
        if (pins & (1U << pin)) { gpio->MODER &= ~(3U << (2U * pin)); }
    }
    gpio->configured &= ~pins;
    gpio->pulled_up &= ~pins;
}

int xTaskGetSchedulerState(void)
{
    return scheduler;
}

void vTaskDelay(TickType_t ticks)
{
    CHECK(ticks == 1U);
    ++sleeps;
    if (!freeze_counter) { timer.CNT += 1000U; }
}

int main(void)
{
    rmec_uart_t uart = {.backend = &stm32h7_uart_backend, .binding = &binding};
    rmec_uart_config_t config = {
        .baud_rate = 115200U,
        .data_bits = 8U,
        .stop_bits = 1U,
        .parity = RMEC_UART_PARITY_NONE,
        .tx_enabled = true,
        .rx_enabled = true,
    };
    size_t done;
    uint8_t byte = 0xaa;
    ipsr = 22U;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(rmec_uart_write(&uart, &byte, 1U, 0U, &done) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(port.configured == 0U);
    ipsr = 0;
    basepri = 0x50U;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_ERROR_NOT_SUPPORTED);
    basepri = 0;

    rmec_uart_config_t invalid = config;
    invalid.baud_rate = 1U;
    CHECK(rmec_uart_init(&uart, &invalid) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(mock_mux == UINT32_MAX);
    mock_rcc.D2CFGR = RCC_D2CFGR_D2PPRE1_DIV4;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(mock_mux == UINT32_MAX && mock_timer_enabled == 0 && mock_uart_enabled == 0);
    mock_rcc.D2CFGR = 0U;
    scheduler = taskSCHEDULER_NOT_STARTED;
    mock_usart1.ISR = USART_ISR_TEACK | USART_ISR_REACK | USART_ISR_TC;
    mock_timer_enabled = 1;
    timer.PSC = 19U;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_ERROR_BUSY);
    CHECK(mock_timer_enabled && timer.PSC == 19U && !mock_uart_enabled);
    mock_timer_enabled = 0;
    mock_uart_enabled = 1;
    mock_usart1.BRR = 123U;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_ERROR_BUSY);
    CHECK(mock_uart_enabled && mock_usart1.BRR == 123U && !mock_timer_enabled);
    CHECK(uart.status.state == RMEC_UART_UNINITIALIZED && mock_mux == UINT32_MAX);
    mock_uart_enabled = 0;
    mock_mux = RCC_USART16910CLKSOURCE_D2PCLK2;
    reserved_irq = USART1_IRQn;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_ERROR_BUSY);
    reserved_irq = TIM5_IRQn;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_ERROR_BUSY);
    reserved_irq = 0;
    mock_rcc.APB2RSTR = RCC_APB2RSTR_USART1RST;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_ERROR_BUSY);
    CHECK(mock_rcc.APB2RSTR == RCC_APB2RSTR_USART1RST);
    mock_rcc.APB2RSTR = 0U;
    mock_rcc.APB1LRSTR = RCC_APB1LRSTR_TIM5RST;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_ERROR_BUSY);
    CHECK(mock_rcc.APB1LRSTR == RCC_APB1LRSTR_TIM5RST);
    mock_rcc.APB1LRSTR = 0U;
    CHECK(uart.status.state == RMEC_UART_UNINITIALIZED && !mock_timer_enabled && !mock_uart_enabled);
    CHECK(timer.PSC == 19U && mock_usart1.BRR == 123U && !port.configured && !mock_gpio_enabled);
    /* USART1 shares the source selector with USART6/9/10. */
    mock_mux = 1U << 3;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(mock_mux == (1U << 3) && !mock_timer_enabled && !mock_uart_enabled);
    CHECK(timer.PSC == 19U && mock_usart1.BRR == 123U && !port.configured);
    mock_mux = RCC_USART16910CLKSOURCE_D2PCLK2;
    switch_clock = 1;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_ERROR_HARDWARE);
    CHECK(mock_mux == (1U << 3) && !mock_timer_enabled && !mock_uart_enabled && !port.configured);
    CHECK(rmec_uart_deinit(&uart) == RMEC_OK);
    switch_clock = 0;
    mock_mux = RCC_USART16910CLKSOURCE_D2PCLK2;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_OK);
    CHECK(mock_mux == 0U && timer.PSC == 63U && timer.ARR == UINT32_MAX);
    CHECK(mock_usart1.BRR == 556U && mock_usart1.CR2 == 0U);
    CHECK(mock_usart1.CR1 == (USART_CR1_UE | USART_CR1_TE | USART_CR1_RE | USART_CR1_FIFOEN));
    CHECK(port.configured == (binding.tx_pin | binding.rx_pin) && port.pulled_up == binding.rx_pin);
#ifdef RMEC_DMMC02_RTOS
    CHECK(rmec_uart_read(&uart, &byte, 1U, 1U, &done) == RMEC_ERROR_NOT_INITIALIZED);
    scheduler = taskSCHEDULER_SUSPENDED;
    CHECK(rmec_uart_read(&uart, &byte, 1U, 1U, &done) == RMEC_ERROR_BUSY);
    scheduler = taskSCHEDULER_RUNNING;
    mock_systick.CTRL = 0;
    CHECK(rmec_uart_read(&uart, &byte, 1U, 1U, &done) == RMEC_ERROR_NOT_SUPPORTED);
    mock_systick.CTRL = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk;
#endif
    mock_usart1.ISR |= USART_ISR_RXNE_RXFNE | USART_ISR_TXE_TXFNF;
    mock_usart1.RDR = 0x12U;
    port.AFR[1] ^= 1U << 8; /* PA10 RX lost, PA9 TX still connected. */
    CHECK(rmec_uart_read(&uart, &byte, 1U, 0U, &done) == RMEC_ERROR_HARDWARE);
    CHECK(!done && byte == 0xaaU);
    port.AFR[1] ^= 1U << 8;
    CHECK(rmec_uart_read(&uart, &byte, 1U, 0U, &done) == RMEC_ERROR_HARDWARE);
    CHECK(!done && byte == 0xaaU);
    CHECK(rmec_uart_write(&uart, &byte, 1U, 0U, &done) == RMEC_OK && done == 1U);
    mock_usart1.ISR &= ~USART_ISR_TC;
    CHECK(rmec_uart_deinit(&uart) == RMEC_ERROR_BUSY);
    mock_usart1.ISR |= USART_ISR_TC;
    CHECK(rmec_uart_deinit(&uart) == RMEC_OK);
    config.rx_enabled = false;
    uint32_t *route[] = {&port.AFR[1], &port.MODER, &port.OTYPER, &mock_gpio_enabled};
    const uint32_t change[] = {1U << 4, 1U << 18, binding.tx_pin, 1U};
    for (unsigned i = 0; i < sizeof change / sizeof change[0]; ++i) {
        CHECK(rmec_uart_init(&uart, &config) == RMEC_OK);
        CHECK(port.configured == binding.tx_pin);
        CHECK(rmec_uart_write(&uart, &byte, 1U, 0U, &done) == RMEC_OK && done == 1U);
        mock_usart1.TDR = 0x55U;
        *route[i] ^= change[i];
        CHECK(rmec_uart_write(&uart, &byte, 1U, 0U, &done) == RMEC_ERROR_HARDWARE);
        CHECK(!done && mock_usart1.TDR == 0x55U);
        if (route[i] != &mock_gpio_enabled) {
            *route[i] ^= change[i];
            CHECK(rmec_uart_write(&uart, &byte, 1U, 0U, &done) == RMEC_ERROR_HARDWARE);
            CHECK(!done && mock_usart1.TDR == 0x55U);
        }
        CHECK(rmec_uart_deinit(&uart) == RMEC_ERROR_HARDWARE);
        CHECK(!mock_uart_enabled && !mock_timer_enabled && !port.configured);
    }
    config.rx_enabled = true;
    config.tx_enabled = false;
    lose_rx_mode = 1;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_ERROR_HARDWARE);
    CHECK(!mock_uart_enabled && !mock_timer_enabled && !port.configured);
    CHECK(rmec_uart_deinit(&uart) == RMEC_OK);
    lose_rx_mode = 0;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_OK);
    mock_usart1.RDR = 0x2aU;
    CHECK(rmec_uart_read(&uart, &byte, 1U, 0U, &done) == RMEC_OK && byte == 0x2aU);
    port.MODER &= ~(3U << 20);
    mock_usart1.RDR = 0x33U;
    CHECK(rmec_uart_read(&uart, &byte, 1U, 0U, &done) == RMEC_ERROR_HARDWARE);
    CHECK(!done && byte == 0x2aU);
    CHECK(rmec_uart_deinit(&uart) == RMEC_OK);
    byte = 0xaaU;
    config.tx_enabled = true;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_OK);
    CHECK(rmec_uart_write(&uart, &byte, 1U, 0U, &done) == RMEC_OK);
    port.AFR[1] ^= 1U << 4;
    CHECK(rmec_uart_deinit(&uart) == RMEC_ERROR_HARDWARE);
    CHECK(!mock_uart_enabled && !mock_timer_enabled && !port.configured);
    CHECK(rmec_uart_init(&uart, &config) == RMEC_OK);
    uint32_t *settings[] = {&mock_usart1.BRR, &mock_usart1.CR1, &mock_usart1.CR2,
                            &mock_usart1.PRESC, &SystemCoreClock, &mock_usart1.CR3};
    const uint32_t changes[] = {1U, USART_CR1_PCE, USART_CR2_STOP_1, 1U, 0x1000000U, USART_CR3_OVRDIS};
    for (unsigned i = 0; i < sizeof changes / sizeof changes[0]; ++i) {
        mock_usart1.ISR |= USART_ISR_RXNE_RXFNE | USART_ISR_TXE_TXFNF;
        CHECK(rmec_uart_write(&uart, &byte, 1U, 0U, &done) == RMEC_OK);
        mock_usart1.TDR = 0x55U;
        *settings[i] ^= changes[i];
        CHECK(rmec_uart_read(&uart, &byte, 1U, 0U, &done) == RMEC_ERROR_HARDWARE);
        CHECK(!done && byte == 0xaaU);
        *settings[i] ^= changes[i];
        CHECK(rmec_uart_write(&uart, &byte, 1U, 0U, &done) == RMEC_ERROR_HARDWARE);
        CHECK(!done && mock_usart1.TDR == 0x55U);
        CHECK(rmec_uart_deinit(&uart) == RMEC_ERROR_HARDWARE);
        CHECK(rmec_uart_init(&uart, &config) == RMEC_OK);
    }
    mock_mux = 1U << 3;
    mock_usart1.ISR |= USART_ISR_RXNE_RXFNE | USART_ISR_TXE_TXFNF;
    mock_usart1.TDR = 0x55U;
    CHECK(rmec_uart_write(&uart, &byte, 1U, 0U, &done) == RMEC_ERROR_HARDWARE);
    CHECK(done == 0U && mock_usart1.TDR == 0x55U);
    CHECK(rmec_uart_read(&uart, &byte, 1U, 0U, &done) == RMEC_ERROR_HARDWARE);
    CHECK(done == 0U && byte == 0xaaU);
    CHECK(rmec_uart_configure(&uart, &config) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(mock_mux == (1U << 3) && mock_uart_enabled && mock_timer_enabled);
    mock_mux = RCC_USART16910CLKSOURCE_D2PCLK2;
    CHECK(rmec_uart_read(&uart, &byte, 1U, 0U, &done) == RMEC_ERROR_HARDWARE);
    CHECK(done == 0U && byte == 0xaaU);
    CHECK(rmec_uart_configure(&uart, &config) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(rmec_uart_deinit(&uart) == RMEC_OK);
    mock_usart1.ISR = USART_ISR_TEACK | USART_ISR_REACK | USART_ISR_TC;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_OK);
    /* HAL Tick deliberately stays frozen through both polling modes. */
    CHECK(rmec_uart_read(&uart, &byte, 1U, 0U, &done) == RMEC_ERROR_TIMEOUT);
    CHECK(sleeps == 0U);
    CHECK(rmec_uart_read(&uart, &byte, 1U, 10U, &done) == RMEC_ERROR_TIMEOUT);
    CHECK(hal_tick == 0U && done == 0U && byte == 0xaa);
#ifdef RMEC_DMMC02_RTOS
    CHECK(sleeps > 0U);
#else
    CHECK(sleeps == 0U);
#endif
    mock_usart1.ISR = USART_ISR_REACK | USART_ISR_ORE | USART_ISR_NE | USART_ISR_RXNE_RXFNE;
    CHECK(rmec_uart_read(&uart, &byte, 1U, 0U, &done) == RMEC_ERROR_HARDWARE);
    CHECK(mock_usart1.ICR == (USART_ICR_ORECF | USART_ICR_NECF));
    CHECK(mock_usart1.RQR == USART_RQR_RXFRQ && byte == 0xaa && done == 0U);
    mock_usart1.ISR = USART_ISR_TEACK | USART_ISR_REACK;
    freeze_counter = 1;
#ifdef RMEC_DMMC02_RTOS
    sleeps = 0U;
#endif
    CHECK(rmec_uart_read(&uart, &byte, 1U, 10U, &done) == RMEC_ERROR_HARDWARE);
    CHECK(done == 0U && byte == 0xaaU);
#ifdef RMEC_DMMC02_RTOS
    CHECK(sleeps == 2U);
#endif
    freeze_counter = 0;
    mock_usart1.ISR |= USART_ISR_RXNE_RXFNE;
    mock_usart1.RDR = 0xaaU;
    CHECK(rmec_uart_read(&uart, &byte, 1U, 10U, &done) == RMEC_OK && done == 1U && byte == 0xaaU);
    mock_usart1.ISR = USART_ISR_RXNE_RXFNE | USART_ISR_TXE_TXFNF;
    mock_usart1.TDR = 0x55U;
    mock_usart1.ISR |= USART_ISR_REACK;
    CHECK(rmec_uart_write(&uart, &byte, 1U, 0U, &done) == RMEC_ERROR_HARDWARE);
    CHECK(done == 0U && mock_usart1.TDR == 0x55U);
    mock_usart1.ISR = USART_ISR_RXNE_RXFNE | USART_ISR_TXE_TXFNF | USART_ISR_TEACK;
    CHECK(rmec_uart_read(&uart, &byte, 1U, 0U, &done) == RMEC_ERROR_HARDWARE);
    CHECK(done == 0U && byte == 0xaaU);
    mock_usart1.ISR |= USART_ISR_REACK;
    mock_usart1.CR1 &= ~USART_CR1_TE;
    CHECK(rmec_uart_write(&uart, &byte, 1U, 0U, &done) == RMEC_ERROR_HARDWARE);
    CHECK(done == 0U && mock_usart1.TDR == 0x55U);
    mock_usart1.CR1 |= USART_CR1_TE;
    mock_usart1.CR1 &= ~USART_CR1_RE;
    CHECK(rmec_uart_read(&uart, &byte, 1U, 0U, &done) == RMEC_ERROR_HARDWARE);
    CHECK(done == 0U && byte == 0xaaU);
    mock_usart1.CR1 |= USART_CR1_RE;
    mock_usart1.RDR = 0xffU;
    CHECK(rmec_uart_read(&uart, &byte, 1U, 0U, &done) == RMEC_OK && byte == 0xffU);
    CHECK(rmec_uart_write(&uart, &byte, 1U, 0U, &done) == RMEC_OK && mock_usart1.TDR == byte);
    CHECK(rmec_uart_deinit(&uart) == RMEC_ERROR_BUSY);
    CHECK(rmec_uart_configure(&uart, &config) == RMEC_ERROR_BUSY);
    mock_usart1.ISR &= ~USART_ISR_TEACK;
    CHECK(rmec_uart_deinit(&uart) == RMEC_ERROR_HARDWARE);
    CHECK(!mock_uart_enabled && !mock_timer_enabled && !port.configured);
    mock_usart1.ISR |= USART_ISR_TEACK;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_OK);
    CHECK(rmec_uart_write(&uart, &byte, 1U, 0U, &done) == RMEC_OK);
    /* A submitted byte cannot reach TC if its kernel clock disappears. */
    mock_mux = 1U << 3;
    CHECK(rmec_uart_deinit(&uart) == RMEC_ERROR_HARDWARE);
    CHECK(uart.status.state == RMEC_UART_UNINITIALIZED);
    CHECK(mock_mux == (1U << 3) && !mock_timer_enabled && !mock_uart_enabled && !port.configured);
    mock_mux = RCC_USART16910CLKSOURCE_D2PCLK2;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_OK);
    CHECK(rmec_uart_write(&uart, &byte, 1U, 0U, &done) == RMEC_OK);
    mock_usart1.CR1 &= ~USART_CR1_UE;
    CHECK(rmec_uart_configure(&uart, &config) == RMEC_ERROR_HARDWARE);
    CHECK(!mock_uart_enabled && !mock_timer_enabled);
    CHECK(rmec_uart_deinit(&uart) == RMEC_OK);
    mock_usart1.ISR = USART_ISR_TEACK | USART_ISR_REACK;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_OK);
    mock_usart1.CR1 &= ~USART_CR1_UE;
    CHECK(rmec_uart_configure(&uart, &config) == RMEC_OK);
    CHECK((mock_usart1.CR1 & USART_CR1_UE) != 0U);
    mock_usart1.ISR = USART_ISR_TC | USART_ISR_TEACK | USART_ISR_REACK;
    config.data_bits = 8U;
    config.parity = RMEC_UART_PARITY_ODD;
    config.stop_bits = 2U;
    CHECK(rmec_uart_configure(&uart, &config) == RMEC_OK);
    CHECK((mock_usart1.CR1 & (USART_CR1_M0 | USART_CR1_M1 | USART_CR1_PCE | USART_CR1_PS)) ==
          (USART_CR1_M0 | USART_CR1_PCE | USART_CR1_PS));
    CHECK(mock_usart1.CR2 == USART_CR2_STOP_1);
    CHECK(rmec_uart_deinit(&uart) == RMEC_OK && !mock_uart_enabled && !mock_timer_enabled);
    lose_prescaler = 1;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_ERROR_HARDWARE);
    CHECK(port.configured == 0U && !mock_uart_enabled && !mock_timer_enabled);
    CHECK(rmec_uart_deinit(&uart) == RMEC_OK);
    lose_prescaler = 0;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_OK);
    lose_prescaler = 1;
    CHECK(rmec_uart_configure(&uart, &config) == RMEC_ERROR_HARDWARE);
    CHECK(port.configured == 0U && !mock_uart_enabled && !mock_timer_enabled);
    CHECK(rmec_uart_deinit(&uart) == RMEC_OK);
    lose_prescaler = 0;
    mock_usart1.ISR = 0U;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_ERROR_HARDWARE);
    CHECK(port.configured == 0U && !mock_uart_enabled && !mock_timer_enabled);
    /* A different owner acquires both peripherals after rollback. */
    mock_timer_enabled = mock_uart_enabled = 1;
    port.configured = binding.rx_pin;
    CHECK(rmec_uart_deinit(&uart) == RMEC_OK);
    CHECK(port.configured == binding.rx_pin && mock_uart_enabled && mock_timer_enabled);
    puts("PASS: STM32H723 UART adapter");
    return EXIT_SUCCESS;
}
