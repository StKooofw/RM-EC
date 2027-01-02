#include "check.h"
#include "dmmc02_rs485_validation.h"
#include "rmec_rs485.h"
#include "stm32h7xx_hal.h"

#include <string.h>

#define NO_TDR UINT32_MAX
#define UART5_RX_MODE (2U << (2U * 2U))
#define UART5_RX_AF (8U << (2U * 4U))
#define OTHER_MUX (2U << 3U)
#define OTHER_GATE (1U << 19U)
#define OTHER_RESET (1U << 23U)
#define ERRORS (USART_ISR_PE | USART_ISR_FE | USART_ISR_NE | USART_ISR_ORE)

RCC_TypeDef mock_rcc;
GPIO_TypeDef mock_gpiod;
static USART_TypeDef usart2;
static const USART_TypeDef uart5_config = {.BRR = 640U, .CR1 = 0x1725U, .CR3 = 0x81U};
static USART_TypeDef uart5;
static uint32_t pclk1;
static uint32_t tick;
static bool freeze_tick;
static uint32_t frozen_tick_reads, frozen_usart_accesses;
static unsigned int v1_complete_after;
static bool v1_supply_second;
static bool stuck_auto_de;
static unsigned int delayed_de_reads;
static unsigned int resets, pin_edits, flushes;
static bool block_teack, block_ack_off, hold_auto_de, stuck_gpio_de;
static bool invert_on_enable, corrupt_brr, block_rx_af;
static uint8_t transmitted[16];
static size_t loaded;

static uint32_t mode(unsigned int pin)
{
    return (GPIOD->MODER >> (pin * 2U)) & 3U;
}

USART_TypeDef *mock_usart2(void)
{
    if (freeze_tick) { CHECK(++frozen_usart_accesses <= 600014U); }
    CHECK((RCC->APB1LENR & RCC_APB1LENR_USART2EN) != 0U);
    if (usart2.CR1 & USART_CR1_UE) {
        if (corrupt_brr) { usart2.BRR = 123U; }
        if (invert_on_enable) { usart2.CR3 |= USART_CR3_DEP; }
        if ((usart2.CR1 & USART_CR1_RE) && !(usart2.ISR & USART_ISR_REACK)) {
            CHECK(mode(6U) == GPIO_MODE_AF_PP);
            CHECK(mode(4U) == GPIO_MODE_OUTPUT_PP && mode(5U) == GPIO_MODE_INPUT);
            usart2.ISR |= USART_ISR_REACK;
        }
        if ((usart2.CR1 & USART_CR1_TE) && !block_teack) { usart2.ISR |= USART_ISR_TEACK; }
    } else if (!block_ack_off) {
        usart2.ISR &= ~(USART_ISR_REACK | USART_ISR_TEACK);
    }
    if (usart2.ICR != 0U) {
        usart2.ISR &= ~usart2.ICR;
        usart2.ICR = 0U;
    }
    if (usart2.RQR & USART_RQR_RXFRQ) {
        ++flushes;
        usart2.ISR &= ~USART_ISR_RXNE_RXFNE;
        usart2.RQR = 0U;
    }
    if (usart2.TDR != NO_TDR) {
        CHECK(loaded < sizeof(transmitted));
        transmitted[loaded++] = (uint8_t)usart2.TDR;
        usart2.ISR &= ~(USART_ISR_TC | USART_ISR_TXE_TXFNF);
        usart2.TDR = NO_TDR;
        hold_auto_de = true;
    }
    return &usart2;
}

void mock_usart2_reset(void)
{
    ++resets;
    RCC->APB1LRSTR |= RCC_APB1LRSTR_USART2RST;
    usart2 = (USART_TypeDef){.ISR = USART_ISR_TC | USART_ISR_TXE_TXFNF, .TDR = NO_TDR};
    hold_auto_de = false;
}

uint32_t HAL_GetTick(void)
{
    if (freeze_tick) {
        CHECK(++frozen_tick_reads <= 100002U);
        return tick;
    }
    if (v1_complete_after && loaded >= v1_complete_after) {
        usart2.ISR |= USART_ISR_TC;
        hold_auto_de = false;
    }
    if (v1_supply_second && loaded == 1U) {
        usart2.ISR |= USART_ISR_TXE_TXFNF;
    }
    return tick++;
}
uint32_t HAL_RCC_GetPCLK1Freq(void) { return pclk1; }

void HAL_GPIO_WritePin(GPIO_TypeDef *gpio, uint16_t pin, GPIO_PinState level)
{
    CHECK(gpio == GPIOD && pin == GPIO_PIN_4 && level == GPIO_PIN_RESET);
    gpio->ODR &= ~(uint32_t)pin;
}

GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *gpio, uint16_t pin)
{
    CHECK(gpio == GPIOD && pin == GPIO_PIN_4);
    if (loaded && delayed_de_reads && mode(4U) == GPIO_MODE_AF_PP && (usart2.ISR & USART_ISR_TC)) {
        --delayed_de_reads;
        return GPIO_PIN_SET;
    }
    const bool high = mode(4U) == GPIO_MODE_AF_PP ? (hold_auto_de || stuck_auto_de) : stuck_gpio_de;
    return high ? GPIO_PIN_SET : GPIO_PIN_RESET;
}

void HAL_GPIO_Init(GPIO_TypeDef *gpio, const GPIO_InitTypeDef *init)
{
    CHECK(gpio == GPIOD && (RCC->AHB4ENR & RCC_AHB4ENR_GPIODEN));
    unsigned int pin = 4U;
    if (init->Pin == GPIO_PIN_5) { pin = 5U; }
    if (init->Pin == GPIO_PIN_6) { pin = 6U; }
    CHECK(init->Pin == (1U << pin));
    ++pin_edits;
    if (pin == 4U && init->Mode == GPIO_MODE_AF_PP) {
        CHECK(mode(5U) == GPIO_MODE_AF_PP && mode(6U) == GPIO_MODE_AF_PP);
        CHECK(usart2.CR3 == USART_CR3_DEM && !hold_auto_de);
    }
    gpio->MODER = (gpio->MODER & ~(3U << (pin * 2U))) | (init->Mode << (pin * 2U));
    if (init->Mode != GPIO_MODE_INPUT) { gpio->OTYPER &= ~init->Pin; }
    if (pin == 6U && block_rx_af) { return; }
    if (init->Mode == GPIO_MODE_AF_PP) {
        CHECK(init->Alternate == GPIO_AF7_USART2);
        gpio->AFR[0] = (gpio->AFR[0] & ~(15U << (pin * 4U))) | (init->Alternate << (pin * 4U));
    }
}

static void uart5_unchanged(uint32_t mux)
{
    CHECK((RCC->APB1LENR & ~RCC_APB1LENR_USART2EN) == (RCC_APB1LENR_UART5EN | OTHER_GATE));
    CHECK(RCC->D2CCIP2R == mux && RCC->APB1LRSTR == OTHER_RESET);
    CHECK(RCC->AHB4ENR == RCC_AHB4ENR_GPIODEN && mode(2U) == GPIO_MODE_AF_PP);
    CHECK((GPIOD->AFR[0] & (15U << 8U)) == UART5_RX_AF);
    CHECK(uart5.BRR == uart5_config.BRR && uart5.CR1 == uart5_config.CR1 && uart5.CR3 == uart5_config.CR3);
}

static void setup(void)
{
    mock_rcc = (RCC_TypeDef){.APB1LENR = RCC_APB1LENR_UART5EN | OTHER_GATE,
                            .APB1LRSTR = OTHER_RESET, .D2CCIP2R = OTHER_MUX,
                            .AHB4ENR = RCC_AHB4ENR_GPIODEN};
    mock_gpiod = (GPIO_TypeDef){.MODER = UART5_RX_MODE, .AFR = {UART5_RX_AF, 0U}};
    uart5 = uart5_config;
    pclk1 = 64000000U;
    tick = 0U;
    resets = pin_edits = flushes = 0U;
    block_teack = block_ack_off = hold_auto_de = stuck_gpio_de = false;
    loaded = 0U;
    v1_complete_after = 0U;
    v1_supply_second = false;
}

static void v1_binding(void)
{
    setup();
    rmec_rs485_async_t port = {0};
    const uint8_t data[] = {0x45U, 0x62U};
    uint8_t byte;
    RCC->D2CCIP2R = OTHER_MUX | 5U;
    CHECK(dmmc02_rs485.start(true) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(pin_edits == 0U && resets == 0U);
    uart5_unchanged(OTHER_MUX | 5U);
    RCC->D2CCIP2R = OTHER_MUX;
    CHECK(dmmc02_rs485_p4_init(&port) == RMEC_OK);
    CHECK(dmmc02_rs485.start(true) == RMEC_ERROR_BUSY);
    CHECK(pin_edits == 0U && resets == 0U);
    dmmc02_rs485.stop();
    CHECK(rmec_rs485_async_deinit(&port) == RMEC_OK);
    /* A stuck GPIO DE can disappear once the alternate function takes over. */
    stuck_gpio_de = true;
    CHECK(dmmc02_rs485.start(true) == RMEC_ERROR_HARDWARE);
    CHECK(resets == 0U && !(RCC->APB1LENR & RCC_APB1LENR_USART2EN));
    CHECK(mode(4U) == GPIO_MODE_OUTPUT_PP && mode(5U) == GPIO_MODE_INPUT && mode(6U) == GPIO_MODE_INPUT);
    CHECK(dmmc02_rs485.send(data, 1U) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(dmmc02_rs485.start(false) == RMEC_ERROR_HARDWARE && resets == 0U);
    CHECK(dmmc02_rs485_p4_init(&port) == RMEC_ERROR_BUSY);
    uart5_unchanged(OTHER_MUX);
    stuck_gpio_de = false;
    CHECK(dmmc02_rs485.start(false) == RMEC_OK);
    CHECK(HAL_GPIO_ReadPin(GPIOD, GPIO_PIN_4) == GPIO_PIN_RESET);
    CHECK(usart2.BRR == 556U && dmmc02_rs485.send(data, 1U) == RMEC_ERROR_NOT_SUPPORTED);
    const unsigned int edits = pin_edits, started = resets;
    CHECK(dmmc02_rs485_p4_init(&port) == RMEC_ERROR_BUSY);
    CHECK(dmmc02_rs485.start(true) == RMEC_ERROR_BUSY);
    CHECK(pin_edits == edits && resets == started);
    usart2.ISR |= USART_ISR_RXNE_RXFNE;
    usart2.RDR = 0x93U;
    CHECK(dmmc02_rs485.receive(&byte) == RMEC_OK && byte == 0x93U);
    dmmc02_rs485.stop();
    dmmc02_rs485.stop();

    CHECK(dmmc02_rs485.start(false) == RMEC_OK);
    usart2.CR1 &= ~USART_CR1_RE;
    usart2.ISR = (usart2.ISR & ~USART_ISR_REACK) | USART_ISR_RXNE_RXFNE;
    usart2.RDR = 0x41U;
    CHECK(dmmc02_rs485.receive(&byte) == RMEC_ERROR_HARDWARE && byte == 0x93U);
    CHECK(dmmc02_rs485.receive(&byte) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(dmmc02_rs485.start(false) == RMEC_OK);
    usart2.CR1 &= ~USART_CR1_RE;
    usart2.ISR |= USART_ISR_RXNE_RXFNE; /* REACK still high. */
    CHECK(dmmc02_rs485.receive(&byte) == RMEC_ERROR_HARDWARE && byte == 0x93U);
    CHECK(dmmc02_rs485.start(true) == RMEC_OK);
    usart2.CR1 &= ~USART_CR1_RE;
    usart2.ISR &= ~USART_ISR_REACK;
    CHECK(dmmc02_rs485.send(data, sizeof data) == RMEC_ERROR_HARDWARE && loaded == 0U);
    CHECK(dmmc02_rs485.start(true) == RMEC_OK);
    RCC->APB1LENR &= ~RCC_APB1LENR_USART2EN;
    CHECK(dmmc02_rs485.receive(&byte) == RMEC_ERROR_HARDWARE);
    CHECK(mode(4U) == GPIO_MODE_OUTPUT_PP && mode(5U) == GPIO_MODE_INPUT);
    uart5_unchanged(OTHER_MUX);

    block_teack = true;
    CHECK(dmmc02_rs485.start(true) == RMEC_ERROR_HARDWARE);
    CHECK(mode(4U) == GPIO_MODE_OUTPUT_PP && !(RCC->APB1LENR & RCC_APB1LENR_USART2EN));
    block_teack = false;
    for (unsigned int scenario = 0; scenario < 3U; ++scenario) {
        CHECK(dmmc02_rs485.start(true) == RMEC_OK);
        CHECK(mode(4U) == GPIO_MODE_AF_PP && usart2.CR3 == USART_CR3_DEM);
        loaded = 0U;
        tick = UINT32_MAX - 5U;
        if (scenario == 0U) { usart2.ISR &= ~USART_ISR_TXE_TXFNF; }
        v1_supply_second = scenario == 2U;
        CHECK(dmmc02_rs485.send(data, sizeof data) == RMEC_ERROR_TIMEOUT);
        CHECK(loaded == scenario);
        if (scenario > 0U) { CHECK(transmitted[0] == data[0]); }
        if (scenario > 1U) { CHECK(transmitted[1] == data[1]); }
        CHECK(mode(4U) == GPIO_MODE_OUTPUT_PP && mode(5U) == GPIO_MODE_INPUT &&
              mode(6U) == GPIO_MODE_INPUT && HAL_GPIO_ReadPin(GPIOD, GPIO_PIN_4) == GPIO_PIN_RESET);
        CHECK(usart2.CR1 == 0U && !(RCC->APB1LENR & RCC_APB1LENR_USART2EN));
        CHECK(dmmc02_rs485.receive(&byte) == RMEC_ERROR_NOT_INITIALIZED);
        CHECK(dmmc02_rs485.send(data, 1U) == RMEC_ERROR_NOT_INITIALIZED);
        CHECK(dmmc02_rs485_p4_init(&port) == RMEC_OK);
        CHECK(rmec_rs485_async_deinit(&port) == RMEC_OK);
        uart5_unchanged(OTHER_MUX);
    }
    CHECK(dmmc02_rs485.start(true) == RMEC_OK);
    loaded = 0U;
    v1_supply_second = true;
    v1_complete_after = 2U;
    CHECK(dmmc02_rs485.send(data, sizeof data) == RMEC_OK);
    CHECK(loaded == 2U && transmitted[0] == data[0] && transmitted[1] == data[1]);
    CHECK(RCC->APB1LENR & RCC_APB1LENR_USART2EN);
    dmmc02_rs485.stop();
    uart5_unchanged(OTHER_MUX);
}

static void v1_receive_direction(bool echo)
{
    setup();
    uint8_t byte = 0x93U;
    CHECK(dmmc02_rs485.start(echo) == RMEC_OK);
    stuck_auto_de = echo;
    stuck_gpio_de = !echo;
    usart2.ISR |= USART_ISR_RXNE_RXFNE;
    usart2.RDR = 0x41U;
    CHECK(dmmc02_rs485.receive(&byte) == RMEC_ERROR_HARDWARE && byte == 0x93U);
    CHECK(!(RCC->APB1LENR & RCC_APB1LENR_USART2EN) && mode(4U) == GPIO_MODE_OUTPUT_PP);
    CHECK(dmmc02_rs485.receive(&byte) == RMEC_ERROR_NOT_INITIALIZED);
    stuck_auto_de = stuck_gpio_de = false;
    CHECK(dmmc02_rs485.start(echo) == RMEC_OK);
    CHECK(dmmc02_rs485.receive(&byte) == RMEC_ERROR_BUSY && byte == 0x93U);
    usart2.ISR |= USART_ISR_RXNE_RXFNE;
    usart2.RDR = 0x62U;
    CHECK(dmmc02_rs485.receive(&byte) == RMEC_OK && byte == 0x62U);
    dmmc02_rs485.stop();
    uart5_unchanged(OTHER_MUX);
}

static void v1_isolation_failure(bool stuck_ack)
{
    setup();
    rmec_rs485_async_t port = {0};
    const uint8_t byte = 0x45U;
    uint8_t received = 0x93U;
    CHECK(dmmc02_rs485.start(true) == RMEC_OK);
    block_ack_off = stuck_ack;
    stuck_gpio_de = !stuck_ack;
    dmmc02_rs485.stop();
    CHECK(dmmc02_rs485_p4_init(&port) == RMEC_ERROR_BUSY);
    CHECK(dmmc02_rs485.send(&byte, 1U) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(dmmc02_rs485.receive(&received) == RMEC_ERROR_NOT_INITIALIZED && received == 0x93U);
    CHECK(dmmc02_rs485.start(true) == RMEC_ERROR_HARDWARE && resets == 1U);
    CHECK(dmmc02_rs485_p4_init(&port) == RMEC_ERROR_BUSY);
    block_ack_off = stuck_gpio_de = false;
    dmmc02_rs485.stop();
    CHECK(!(RCC->APB1LENR & RCC_APB1LENR_USART2EN));
    CHECK(dmmc02_rs485_p4_init(&port) == RMEC_OK);
    CHECK(rmec_rs485_async_deinit(&port) == RMEC_OK);
    uart5_unchanged(OTHER_MUX);
}

static void v1_de_release(void)
{
    setup();
    const uint8_t byte = 0x45U;
    CHECK(dmmc02_rs485.start(true) == RMEC_OK);
    stuck_auto_de = true;
    usart2.ISR &= ~USART_ISR_TXE_TXFNF;
    CHECK(dmmc02_rs485.send(&byte, 1U) == RMEC_ERROR_HARDWARE);
    CHECK(loaded == 0U && mode(4U) == GPIO_MODE_OUTPUT_PP);
    stuck_auto_de = false;
    CHECK(dmmc02_rs485.start(true) == RMEC_OK);
    v1_complete_after = 1U;
    stuck_auto_de = true;
    CHECK(dmmc02_rs485.send(&byte, 1U) == RMEC_ERROR_HARDWARE);
    CHECK(loaded == 0U && mode(4U) == GPIO_MODE_OUTPUT_PP);
    stuck_auto_de = false;
    CHECK(dmmc02_rs485.start(true) == RMEC_OK);
    delayed_de_reads = 100U;
    CHECK(dmmc02_rs485.send(&byte, 1U) == RMEC_ERROR_TIMEOUT);
    delayed_de_reads = 0U;
    stuck_auto_de = true;
    CHECK(loaded == 1U && mode(4U) == GPIO_MODE_OUTPUT_PP && mode(5U) == GPIO_MODE_INPUT);
    CHECK(!(RCC->APB1LENR & RCC_APB1LENR_USART2EN));
    CHECK(dmmc02_rs485.send(&byte, 1U) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(dmmc02_rs485.start(true) == RMEC_ERROR_HARDWARE);
    stuck_auto_de = false;
    CHECK(dmmc02_rs485.start(true) == RMEC_OK);
    loaded = 0U;
    delayed_de_reads = 2U;
    CHECK(dmmc02_rs485.send(&byte, 1U) == RMEC_OK && loaded == 1U && delayed_de_reads == 0U);
    dmmc02_rs485.stop();
    uart5_unchanged(OTHER_MUX);
}

static void v1_frozen_tick(void)
{
    setup();
    const uint8_t data[] = {0x45U, 0x62U};
    const struct {
        const char *name;
        size_t size;
        size_t expected_loaded;
    } cases[] = {
        {"TXE before first TDR", 1U, 0U},
        {"TXE after first TDR", 2U, 1U},
        {"TC after final TDR", 1U, 1U},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        rmec_rs485_async_t port = {0};
        CHECK(dmmc02_rs485.start(true) == RMEC_OK);
        CHECK(mode(4U) == GPIO_MODE_AF_PP && usart2.CR3 == USART_CR3_DEM);
        loaded = 0U;
        if (i == 0U) { usart2.ISR &= ~USART_ISR_TXE_TXFNF; }
        tick = 0x76543210U;
        frozen_tick_reads = frozen_usart_accesses = 0U;
        freeze_tick = true;
        const rmec_status_t status = dmmc02_rs485.send(data, cases[i].size);
        freeze_tick = false;

        /* Each poll reads ISR, CR1/2/3, PRESC and BRR. Each loaded byte adds a TDR access.
         * Teardown writes CR1/3, checks ACK and CR1/3, then samples ISR. The first tick read sets the start. */
        const uint32_t isr_polls = frozen_tick_reads - 1U;
        CHECK(status == RMEC_ERROR_TIMEOUT && tick == 0x76543210U);
        CHECK(loaded == cases[i].expected_loaded);
        if (loaded) { CHECK(transmitted[0] == data[0]); }
        CHECK(isr_polls == 100000U + loaded);
        CHECK(frozen_usart_accesses == 6U * isr_polls + loaded + 6U);
        CHECK(mode(4U) == GPIO_MODE_OUTPUT_PP && mode(5U) == GPIO_MODE_INPUT &&
              mode(6U) == GPIO_MODE_INPUT && HAL_GPIO_ReadPin(GPIOD, GPIO_PIN_4) == GPIO_PIN_RESET);
        CHECK(usart2.CR1 == 0U && !(RCC->APB1LENR & RCC_APB1LENR_USART2EN));
        CHECK(dmmc02_rs485.send(data, 1U) == RMEC_ERROR_NOT_INITIALIZED);
        CHECK(dmmc02_rs485_p4_init(&port) == RMEC_OK);
        CHECK(rmec_rs485_async_deinit(&port) == RMEC_OK);
        CHECK(dmmc02_rs485.start(false) == RMEC_OK);
        CHECK(HAL_GPIO_ReadPin(GPIOD, GPIO_PIN_4) == GPIO_PIN_RESET);
        CHECK(dmmc02_rs485.send(data, 1U) == RMEC_ERROR_NOT_SUPPORTED);
        dmmc02_rs485.stop();
        uart5_unchanged(OTHER_MUX);
        printf("%s: tick=0x76543210 HAL_calls=%lu USART_accesses=%lu ISR_polls=%lu loaded=%lu\n",
               cases[i].name, (unsigned long)frozen_tick_reads, (unsigned long)frozen_usart_accesses,
               (unsigned long)isr_polls, (unsigned long)loaded);
    }
}

static void gap(rmec_rs485_async_t *port, uint32_t expected)
{
    rmec_rs485_rx_event_t event;
    CHECK(rmec_rs485_async_receive(port, &event) == RMEC_OK && event.gap == expected);
}

static void claims_mux_and_rollback(void)
{
    setup();
    rmec_rs485_async_t port = {0}, duplicate = {0};
    RCC->APB1LENR |= RCC_APB1LENR_USART2EN;
    CHECK(dmmc02_rs485_p4_init(&port) == RMEC_ERROR_BUSY);
    CHECK(dmmc02_rs485.start(false) == RMEC_ERROR_BUSY && pin_edits == 0U && resets == 0U);
    RCC->APB1LENR &= ~RCC_APB1LENR_USART2EN;
    CHECK(dmmc02_rs485_p4_init(&port) == RMEC_OK);
    CHECK(dmmc02_rs485_p4_init(&duplicate) == RMEC_ERROR_BUSY);
    CHECK(dmmc02_rs485.start(true) == RMEC_ERROR_BUSY);
    RCC->D2CCIP2R = OTHER_MUX | 5U;
    CHECK(rmec_rs485_async_start(&port, true) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(port.state == RMEC_RS485_STOPPED && pin_edits == 0U && resets == 0U);
    uart5_unchanged(OTHER_MUX | 5U);
    RCC->D2CCIP2R = OTHER_MUX;
    pclk1 = 100U;
    CHECK(rmec_rs485_async_start(&port, true) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(pin_edits == 0U && resets == 0U);
    pclk1 = 64000000U;

    block_teack = true;
    CHECK(rmec_rs485_async_start(&port, true) == RMEC_ERROR_HARDWARE);
    CHECK(port.state == RMEC_RS485_STOPPED && resets == 1U);
    CHECK(mode(4U) == GPIO_MODE_OUTPUT_PP && mode(5U) == GPIO_MODE_INPUT && mode(6U) == GPIO_MODE_INPUT);
    CHECK(!(RCC->APB1LENR & RCC_APB1LENR_USART2EN));
    uart5_unchanged(OTHER_MUX);
    block_ack_off = true;
    CHECK(rmec_rs485_async_start(&port, true) == RMEC_ERROR_HARDWARE);
    CHECK(port.state == RMEC_RS485_FAULTED && resets == 2U);
    CHECK(dmmc02_rs485.start(false) == RMEC_ERROR_BUSY);
    CHECK(rmec_rs485_async_recover_quiesce(&port) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_rs485_async_deinit(&port) == RMEC_ERROR_HARDWARE);
    block_ack_off = false;
    CHECK(rmec_rs485_async_recover_quiesce(&port) == RMEC_OK);
    CHECK(rmec_rs485_async_deinit(&port) == RMEC_OK);
    block_teack = false;
    CHECK(dmmc02_rs485.start(false) == RMEC_OK);
    CHECK(dmmc02_rs485_p4_init(&port) == RMEC_ERROR_BUSY);
    dmmc02_rs485.stop();
    CHECK(dmmc02_rs485_p4_init(&port) == RMEC_OK);
    CHECK(rmec_rs485_async_start(&port, false) == RMEC_OK);
    CHECK(usart2.BRR == 556U && usart2.CR3 == 0U && usart2.CR1 == (USART_CR1_UE | USART_CR1_RE));
    CHECK(mode(4U) == GPIO_MODE_OUTPUT_PP && mode(5U) == GPIO_MODE_INPUT && mode(6U) == GPIO_MODE_AF_PP);
    CHECK(HAL_GPIO_ReadPin(GPIOD, GPIO_PIN_4) == GPIO_PIN_RESET);
    CHECK(rmec_rs485_async_start(&port, true) == RMEC_ERROR_BUSY);
    gap(&port, RMEC_RS485_GAP_START);
    usart2.ISR |= ERRORS | USART_ISR_RXNE_RXFNE;
    usart2.RDR = 0x73U;
    gap(&port, RMEC_RS485_GAP_OVERRUN | RMEC_RS485_GAP_FRAMING | RMEC_RS485_GAP_NOISE | RMEC_RS485_GAP_PARITY);
    CHECK((mock_usart2()->ISR & (ERRORS | USART_ISR_RXNE_RXFNE)) == 0U && flushes == 1U);
    CHECK(rmec_rs485_async_stop(&port, 0U) == RMEC_OK);
    CHECK(rmec_rs485_async_stop(&port, 0U) == RMEC_OK);
    gap(&port, RMEC_RS485_GAP_STOP);
    CHECK(dmmc02_rs485.start(false) == RMEC_ERROR_BUSY);
    CHECK(rmec_rs485_async_deinit(&port) == RMEC_OK);
    uart5_unchanged(OTHER_MUX);
}

static void receiver_loss(void)
{
    setup();
    rmec_rs485_async_t port = {0};
    rmec_rs485_rx_event_t event = {.byte = 0x55U};
    for (unsigned i = 0; i < 3U; ++i) {
        CHECK(dmmc02_rs485_p4_init(&port) == RMEC_OK);
        CHECK(rmec_rs485_async_start(&port, i != 0U) == RMEC_OK);
        gap(&port, RMEC_RS485_GAP_START);
        CHECK(rmec_rs485_async_receive(&port, &event) == RMEC_ERROR_BUSY);
        rmec_rs485_ticket_t ticket = {0};
        const uint8_t byte = 0x73U;
        if (i) { CHECK(rmec_rs485_async_submit(&port, &byte, 1U, 0U, 10U, &ticket) == RMEC_OK); }
        usart2.CR1 &= ~USART_CR1_RE;
        if (i != 0U) { usart2.ISR &= ~USART_ISR_REACK; }
        usart2.ISR |= USART_ISR_RXNE_RXFNE;
        if (i == 2U) {
            RCC->APB1LENR &= ~RCC_APB1LENR_USART2EN;
            CHECK(rmec_rs485_async_service(&port, 1U) == RMEC_ERROR_HARDWARE);
        } else {
            CHECK(rmec_rs485_async_receive(&port, &event) == RMEC_ERROR_HARDWARE);
            CHECK(event.byte == 0x55U);
        }
        CHECK(port.state == RMEC_RS485_FAULTED && loaded == 0U);
        if (i) {
            rmec_rs485_tx_result_t result;
            CHECK(rmec_rs485_async_take_result(&port, &result) == RMEC_OK);
            CHECK(result.outcome == RMEC_RS485_TX_FAULT && result.loaded == 0U);
            CHECK(result.ticket.request == ticket.request && result.isolation_confirmed);
        }
        gap(&port, RMEC_RS485_GAP_FAULT);
        CHECK(rmec_rs485_async_deinit(&port) == RMEC_ERROR_HARDWARE);
        CHECK(rmec_rs485_async_recover_quiesce(&port) == RMEC_OK);
        CHECK(rmec_rs485_async_deinit(&port) == RMEC_OK);
        uart5_unchanged(OTHER_MUX);
    }
}

typedef enum { CHECK_RX, CHECK_TX, WAIT_TXE, CANCEL_TX, EXPIRE_TX } direction_check_t;

static void async_direction(bool echo, direction_check_t action)
{
    setup();
    rmec_rs485_async_t port = {0};
    rmec_rs485_rx_event_t event = {.byte = 0x93U};
    rmec_rs485_ticket_t ticket = {0};
    const uint8_t byte = 0x45U;
    CHECK(dmmc02_rs485_p4_init(&port) == RMEC_OK);
    CHECK(rmec_rs485_async_start(&port, echo) == RMEC_OK);
    gap(&port, RMEC_RS485_GAP_START);
    if (echo) {
        CHECK(rmec_rs485_async_submit(&port, &byte, 1U, 0U, 10U, &ticket) == RMEC_OK);
    }
    stuck_auto_de = echo;
    stuck_gpio_de = !echo;
    usart2.ISR |= USART_ISR_RXNE_RXFNE;
    usart2.RDR = 0x41U;
    if (action == WAIT_TXE) { usart2.ISR &= ~USART_ISR_TXE_TXFNF; }
    if (action == CHECK_RX) {
        CHECK(rmec_rs485_async_receive(&port, &event) == RMEC_ERROR_HARDWARE);
    } else if (action == CANCEL_TX) {
        CHECK(rmec_rs485_async_cancel(&port, ticket, 1U) == RMEC_ERROR_HARDWARE);
    } else {
        const uint32_t now = action == EXPIRE_TX ? 10U : 1U;
        CHECK(rmec_rs485_async_service(&port, now) == RMEC_ERROR_HARDWARE);
    }
    CHECK(event.byte == 0x93U && port.state == RMEC_RS485_FAULTED && loaded == 0U);
    if (echo) {
        rmec_rs485_tx_result_t result;
        CHECK(rmec_rs485_async_take_result(&port, &result) == RMEC_OK);
        CHECK(result.outcome == RMEC_RS485_TX_FAULT && result.loaded == 0U);
        CHECK(result.ticket.request == ticket.request && result.isolation_confirmed);
    } else {
        CHECK(rmec_rs485_async_recover_quiesce(&port) == RMEC_ERROR_HARDWARE);
    }
    gap(&port, RMEC_RS485_GAP_FAULT);
    CHECK(rmec_rs485_async_deinit(&port) == RMEC_ERROR_HARDWARE);
    stuck_auto_de = stuck_gpio_de = false;
    CHECK(rmec_rs485_async_recover_quiesce(&port) == RMEC_OK);
    CHECK(rmec_rs485_async_deinit(&port) == RMEC_OK);
    uart5_unchanged(OTHER_MUX);
}

static void lose_tx(bool lose_direction)
{
    if (lose_direction) {
        usart2.CR3 &= ~USART_CR3_DEM;
    } else {
        usart2.CR1 &= ~USART_CR1_TE;
        usart2.ISR &= ~USART_ISR_TEACK;
    }
}

static void inverted_de(bool lose_te)
{
    setup();
    rmec_rs485_async_t port = {0};
    invert_on_enable = true;
    CHECK(dmmc02_rs485.start(true) == RMEC_ERROR_HARDWARE);
    CHECK(mode(4U) == GPIO_MODE_OUTPUT_PP && !(RCC->APB1LENR & RCC_APB1LENR_USART2EN));
    CHECK(dmmc02_rs485_p4_init(&port) == RMEC_OK);
    CHECK(rmec_rs485_async_start(&port, true) == RMEC_ERROR_HARDWARE);
    CHECK(port.state == RMEC_RS485_STOPPED && mode(4U) == GPIO_MODE_OUTPUT_PP);
    invert_on_enable = false;
    CHECK(rmec_rs485_async_start(&port, true) == RMEC_OK);
    gap(&port, RMEC_RS485_GAP_START);
    usart2.CR3 |= USART_CR3_DEP;
    if (lose_te) { usart2.CR1 &= ~USART_CR1_TE; } /* TEACK can still be high. */
    usart2.ISR |= USART_ISR_RXNE_RXFNE;
    rmec_rs485_rx_event_t event = {.byte = 0x55U};
    CHECK(rmec_rs485_async_receive(&port, &event) == RMEC_ERROR_HARDWARE);
    CHECK(event.byte == 0x55U && port.state == RMEC_RS485_FAULTED);
    gap(&port, RMEC_RS485_GAP_FAULT);
    CHECK(rmec_rs485_async_recover_quiesce(&port) == RMEC_OK);
    CHECK(rmec_rs485_async_deinit(&port) == RMEC_OK);

    CHECK(dmmc02_rs485.start(true) == RMEC_OK);
    usart2.CR3 |= USART_CR3_DEP;
    usart2.ISR |= USART_ISR_RXNE_RXFNE;
    uint8_t byte = 0x55U;
    CHECK(dmmc02_rs485.receive(&byte) == RMEC_ERROR_HARDWARE && byte == 0x55U);
    CHECK(mode(4U) == GPIO_MODE_OUTPUT_PP && !(RCC->APB1LENR & RCC_APB1LENR_USART2EN));
}

static void rx_pin_loss(void)
{
    setup();
    rmec_rs485_async_t port = {0};
    rmec_rs485_rx_event_t event = {.byte = 0x55U};
    CHECK(dmmc02_rs485_p4_init(&port) == RMEC_OK);
    block_rx_af = true;
    CHECK(rmec_rs485_async_start(&port, false) == RMEC_ERROR_HARDWARE);
    CHECK(port.state == RMEC_RS485_STOPPED && !(RCC->APB1LENR & RCC_APB1LENR_USART2EN));
    block_rx_af = false;
    GPIOD->OTYPER |= GPIO_PIN_5; /* Input mode ignores the previous output type. */
    CHECK(rmec_rs485_async_start(&port, false) == RMEC_OK);
    gap(&port, RMEC_RS485_GAP_START);
    GPIOD->MODER &= ~(3U << (6U * 2U));
    usart2.ISR |= USART_ISR_RXNE_RXFNE;
    CHECK(rmec_rs485_async_receive(&port, &event) == RMEC_ERROR_HARDWARE);
    CHECK(event.byte == 0x55U && port.state == RMEC_RS485_FAULTED);
    CHECK(rmec_rs485_async_recover_quiesce(&port) == RMEC_OK);
    CHECK(rmec_rs485_async_deinit(&port) == RMEC_OK);
    uart5_unchanged(OTHER_MUX);
}

static void v1_pin_loss(void)
{
    setup();
    uint8_t byte = 0x55U;
    CHECK(dmmc02_rs485.start(false) == RMEC_OK);
    GPIOD->AFR[0] ^= 1U << (6U * 4U);
    usart2.ISR |= USART_ISR_RXNE_RXFNE;
    CHECK(dmmc02_rs485.receive(&byte) == RMEC_ERROR_HARDWARE && byte == 0x55U);
    CHECK(dmmc02_rs485.start(true) == RMEC_OK);
    GPIOD->AFR[0] ^= 1U << (5U * 4U);
    v1_complete_after = 1U;
    CHECK(dmmc02_rs485.send(&byte, 1U) == RMEC_ERROR_HARDWARE && !loaded);
    CHECK(dmmc02_rs485.start(false) == RMEC_OK);
    dmmc02_rs485.stop();
    uart5_unchanged(OTHER_MUX);
}

static void v1_tx_loss(void)
{
    const uint8_t byte = 0x55U;
    for (unsigned int i = 0; i < 4U; ++i) {
        setup();
        CHECK(dmmc02_rs485.start(true) == RMEC_OK);
        if (i == 3U) { usart2.CR3 |= USART_CR3_DEP; }
        else if (i == 2U) { usart2.CR1 &= ~USART_CR1_TE; }
        else { lose_tx(i != 0U); }
        v1_complete_after = 1U;
        CHECK(dmmc02_rs485.send(&byte, 1U) == RMEC_ERROR_HARDWARE);
        CHECK(loaded == 0U && !(RCC->APB1LENR & RCC_APB1LENR_USART2EN));
        CHECK(dmmc02_rs485.start(false) == RMEC_OK);
        dmmc02_rs485.stop();
    }
}

static void line_drift(void)
{
    setup();
    rmec_rs485_async_t port = {0};
    corrupt_brr = true;
    CHECK(dmmc02_rs485.start(false) == RMEC_ERROR_HARDWARE);
    CHECK(dmmc02_rs485_p4_init(&port) == RMEC_OK);
    CHECK(rmec_rs485_async_start(&port, true) == RMEC_ERROR_HARDWARE);
    CHECK(port.state == RMEC_RS485_STOPPED && mode(4U) == GPIO_MODE_OUTPUT_PP);
    corrupt_brr = false;
    CHECK(rmec_rs485_async_start(&port, false) == RMEC_OK);
    gap(&port, RMEC_RS485_GAP_START);
    usart2.PRESC = 1U;
    usart2.ISR |= USART_ISR_RXNE_RXFNE;
    rmec_rs485_rx_event_t event = {.byte = 0x55U};
    CHECK(rmec_rs485_async_receive(&port, &event) == RMEC_ERROR_HARDWARE);
    CHECK(event.byte == 0x55U && port.state == RMEC_RS485_FAULTED);
    gap(&port, RMEC_RS485_GAP_FAULT);
    CHECK(rmec_rs485_async_recover_quiesce(&port) == RMEC_OK);
    CHECK(rmec_rs485_async_deinit(&port) == RMEC_OK);
    CHECK(dmmc02_rs485.start(true) == RMEC_OK);
    usart2.CR2 = 1U << 13U; /* Two stop bits. */
    CHECK(dmmc02_rs485.send(&event.byte, 1U) == RMEC_ERROR_HARDWARE);
    CHECK(!loaded && mode(4U) == GPIO_MODE_OUTPUT_PP);
    CHECK(dmmc02_rs485.start(false) == RMEC_OK);
    usart2.CR1 |= 1U << 10U; /* Parity enabled. */
    usart2.ISR |= USART_ISR_RXNE_RXFNE;
    CHECK(dmmc02_rs485.receive(&event.byte) == RMEC_ERROR_HARDWARE && event.byte == 0x55U);
    CHECK(dmmc02_rs485.start(false) == RMEC_OK);
    pclk1 /= 2U;
    usart2.ISR |= USART_ISR_RXNE_RXFNE;
    CHECK(dmmc02_rs485.receive(&event.byte) == RMEC_ERROR_HARDWARE && event.byte == 0x55U);
    CHECK(mode(4U) == GPIO_MODE_OUTPUT_PP);
    CHECK(dmmc02_rs485.start(false) == RMEC_OK && usart2.BRR == 278U);
    dmmc02_rs485.stop();
    uart5_unchanged(OTHER_MUX);
}

static void link_loss_in_flight(unsigned int scenario, size_t size)
{
    setup();
    rmec_rs485_async_t port = {0};
    rmec_rs485_ticket_t ticket;
    rmec_rs485_tx_result_t result;
    const uint8_t bytes[] = {0x55U, 0x2cU};
    CHECK(dmmc02_rs485_p4_init(&port) == RMEC_OK);
    CHECK(rmec_rs485_async_start(&port, true) == RMEC_OK);
    gap(&port, RMEC_RS485_GAP_START);
    CHECK(rmec_rs485_async_submit(&port, bytes, size, 0U, 10U, &ticket) == RMEC_OK);
    CHECK(rmec_rs485_async_service(&port, 0U) == RMEC_OK);
    (void)mock_usart2();
    CHECK(loaded == 1U && transmitted[0] == bytes[0]);
    if (scenario == 11U) {
        RCC->AHB4ENR &= ~RCC_AHB4ENR_GPIODEN;
    } else if (scenario == 10U) {
        GPIOD->OTYPER |= GPIO_PIN_4;
    } else if (scenario == 9U) {
        GPIOD->MODER &= ~(3U << (5U * 2U));
    } else if (scenario == 8U) {
        GPIOD->AFR[0] ^= 1U << (4U * 4U);
    } else if (scenario == 7U) {
        pclk1 /= 2U; /* BRR, kernel mux and TC remain readable. */
    } else if (scenario == 6U) {
        RCC->D2CCIP2R |= 1U;
    } else if (scenario == 5U) {
        ++usart2.BRR;
    } else if (scenario == 4U) {
        usart2.CR3 |= USART_CR3_DEP;
    } else if (scenario == 3U) {
        usart2.CR1 &= ~USART_CR1_TE; /* TEACK still high. */
    } else if (scenario == 0U) {
        usart2.CR1 &= ~USART_CR1_RE;
        usart2.ISR &= ~USART_ISR_REACK;
    } else {
        lose_tx(scenario == 2U);
    }
    usart2.ISR |= USART_ISR_TC | USART_ISR_TXE_TXFNF;
    hold_auto_de = false;
    CHECK(rmec_rs485_async_service(&port, 1U) == RMEC_ERROR_HARDWARE);
    CHECK(loaded == 1U && port.state == RMEC_RS485_FAULTED);
    CHECK(rmec_rs485_async_take_result(&port, &result) == RMEC_OK);
    CHECK(result.ticket.request == ticket.request && result.ticket.generation == ticket.generation);
    CHECK(result.outcome == RMEC_RS485_TX_FAULT && result.isolation_confirmed);
    CHECK(result.loaded == 1U && result.tc_prefix == 0U && !result.rx_turnaround_observed);
    CHECK(rmec_rs485_async_take_result(&port, &result) == RMEC_ERROR_BUSY);
    gap(&port, RMEC_RS485_GAP_TX | RMEC_RS485_GAP_FAULT);
    CHECK(rmec_rs485_async_recover_quiesce(&port) == RMEC_OK);
    CHECK(rmec_rs485_async_deinit(&port) == RMEC_OK);
}

static void copied_port_cannot_release_p4(void)
{
    setup();
    rmec_rs485_async_t port = {0}, rival = {0};
    CHECK(dmmc02_rs485_p4_init(&port) == RMEC_OK);
    rmec_rs485_async_t copy = port;
    CHECK(rmec_rs485_async_deinit(&copy) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(dmmc02_rs485.start(false) == RMEC_ERROR_BUSY);
    CHECK(rmec_rs485_async_start(&copy, true) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(resets == 0U && pin_edits == 0U);
    CHECK(rmec_rs485_async_start(&port, false) == RMEC_OK);
    gap(&port, RMEC_RS485_GAP_START);
    usart2.ISR |= USART_ISR_RXNE_RXFNE;
    usart2.RDR = 0x91U;
    copy = port;
    rmec_rs485_rx_event_t event;
    CHECK(rmec_rs485_async_receive(&copy, &event) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_rs485_async_stop(&copy, 1U) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_rs485_async_receive(&port, &event) == RMEC_OK && event.byte == 0x91U);
    CHECK(rmec_rs485_async_stop(&port, 2U) == RMEC_OK);
    copy = port;
    CHECK(rmec_rs485_async_deinit(&port) == RMEC_OK);
    CHECK(dmmc02_rs485_p4_init(&rival) == RMEC_OK);
    CHECK(rmec_rs485_async_deinit(&copy) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(dmmc02_rs485.start(false) == RMEC_ERROR_BUSY);
    CHECK(rmec_rs485_async_deinit(&rival) == RMEC_OK);
    uart5_unchanged(OTHER_MUX);
}

static void direction_and_fault(void)
{
    setup();
    rmec_rs485_async_t port = {0}, duplicate = {0};
    rmec_rs485_ticket_t ticket;
    rmec_rs485_tx_result_t result;
    rmec_rs485_rx_event_t event;
    uint8_t bytes[] = {0x55U, 0x2cU};
    CHECK(dmmc02_rs485_p4_init(&port) == RMEC_OK);
    CHECK(rmec_rs485_async_start(&port, true) == RMEC_OK);
    CHECK(usart2.CR3 == USART_CR3_DEM && mode(4U) == GPIO_MODE_AF_PP);
    CHECK((usart2.CR1 & USART_CR1_TE) != 0U && !hold_auto_de);
    gap(&port, RMEC_RS485_GAP_START);
    usart2.ISR |= USART_ISR_RXNE_RXFNE | USART_ISR_ORE;
    CHECK(rmec_rs485_async_submit(&port, bytes, sizeof(bytes), 0U, 4U, &ticket) == RMEC_OK);
    bytes[0] = 0xffU;
    CHECK(rmec_rs485_async_service(&port, 0U) == RMEC_OK);
    CHECK((mock_usart2()->ISR & (USART_ISR_TC | USART_ISR_RXNE_RXFNE | USART_ISR_ORE)) == 0U);
    gap(&port, RMEC_RS485_GAP_TX | RMEC_RS485_GAP_OVERRUN);
    CHECK(rmec_rs485_async_receive(&port, &event) == RMEC_ERROR_BUSY);
    CHECK(rmec_rs485_async_service(&port, 1U) == RMEC_OK && loaded == 1U && transmitted[0] == 0x55U);
    usart2.ISR |= USART_ISR_TXE_TXFNF | USART_ISR_TC | USART_ISR_RXNE_RXFNE;
    hold_auto_de = false;
    CHECK(rmec_rs485_async_service(&port, 1U) == RMEC_OK);
    CHECK((mock_usart2()->ISR & (USART_ISR_TC | USART_ISR_RXNE_RXFNE)) == 0U);
    CHECK(loaded == 2U && transmitted[1] == 0x2cU && flushes == 2U);
    CHECK(rmec_rs485_async_service(&port, 4U) == RMEC_OK);
    CHECK(rmec_rs485_async_service(&port, 6U) == RMEC_ERROR_HARDWARE);
    CHECK(port.state == RMEC_RS485_FAULTED && mode(4U) == GPIO_MODE_OUTPUT_PP);
    CHECK(HAL_GPIO_ReadPin(GPIOD, GPIO_PIN_4) == GPIO_PIN_RESET);
    CHECK(!(RCC->APB1LENR & RCC_APB1LENR_USART2EN));
    CHECK(dmmc02_rs485_p4_init(&duplicate) == RMEC_ERROR_BUSY);
    CHECK(rmec_rs485_async_take_result(&port, &result) == RMEC_OK);
    CHECK(result.ticket.request == ticket.request && result.ticket.generation == ticket.generation);
    CHECK(result.outcome == RMEC_RS485_TX_FAULT && result.end_requested == RMEC_RS485_END_TIMEOUT);
    CHECK(result.loaded == 2U && result.tc_prefix == 1U && result.isolation_confirmed);
    CHECK(result.link.de == RMEC_RS485_DE_LOW && !result.link.usart_rx_enabled && !result.rx_turnaround_observed);
    CHECK(rmec_rs485_async_take_result(&port, &result) == RMEC_ERROR_BUSY);
    gap(&port, RMEC_RS485_GAP_FAULT);
    CHECK(rmec_rs485_async_deinit(&port) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_rs485_async_recover_quiesce(&port) == RMEC_OK);
    CHECK(rmec_rs485_async_deinit(&port) == RMEC_OK);
    CHECK(dmmc02_rs485_p4_init(&port) == RMEC_OK);
    CHECK(rmec_rs485_async_start(&port, true) == RMEC_OK);
    CHECK(rmec_rs485_async_service(&port, 7U) == RMEC_OK && loaded == 2U);
    gap(&port, RMEC_RS485_GAP_START);
    CHECK(rmec_rs485_async_submit(&port, bytes, 1U, 8U, 4U, &ticket) == RMEC_OK);
    CHECK(rmec_rs485_async_service(&port, 8U) == RMEC_OK);
    (void)mock_usart2();
    usart2.ISR |= USART_ISR_TC;
    CHECK(rmec_rs485_async_service(&port, 8U) == RMEC_OK);
    CHECK(rmec_rs485_async_take_result(&port, &result) == RMEC_ERROR_BUSY);
    hold_auto_de = false;
    usart2.RDR = 0x91U;
    usart2.ISR |= USART_ISR_RXNE_RXFNE;
    CHECK(rmec_rs485_async_service(&port, 8U) == RMEC_OK);
    CHECK(rmec_rs485_async_take_result(&port, &result) == RMEC_OK);
    CHECK(result.outcome == RMEC_RS485_TX_COMPLETE && result.loaded == 1U && result.tc_prefix == 1U);
    CHECK(result.link.usart_rx_enabled && result.link.de == RMEC_RS485_DE_LOW && result.rx_turnaround_observed);
    gap(&port, RMEC_RS485_GAP_TX);
    CHECK(rmec_rs485_async_receive(&port, &event) == RMEC_OK && event.byte == 0x91U && event.gap == 0U);
    CHECK(rmec_rs485_async_stop(&port, 9U) == RMEC_OK);
    CHECK(rmec_rs485_async_deinit(&port) == RMEC_OK);
    uart5_unchanged(OTHER_MUX);
}

static void bench_command(rmec_rs485_bench_command_t command, rmec_status_t expected)
{
    const uint32_t before = rmec_rs485_bench_observation.commands;
    rmec_rs485_bench_command = (uint32_t)command;
    dmmc02_rs485_observe_poll();
    CHECK(rmec_rs485_bench_command == 0U);
    CHECK(rmec_rs485_bench_observation.commands == before + 1U);
    CHECK(rmec_rs485_bench_observation.command_status == expected);
}

static void bench_request(uint8_t sequence)
{
    const uint8_t bytes[] = {0xa5U, 0x5aU, 0x52U, sequence};
    for (size_t i = 0; i < sizeof bytes; ++i) {
        usart2.RDR = bytes[i];
        usart2.ISR |= USART_ISR_RXNE_RXFNE;
        dmmc02_rs485_observe_poll();
        usart2.ISR &= ~USART_ISR_RXNE_RXFNE; /* Model the RDR read side effect. */
    }
}

static void bench_receive_byte(uint8_t byte)
{
    usart2.RDR = byte;
    usart2.ISR |= USART_ISR_RXNE_RXFNE;
    dmmc02_rs485_observe_poll();
    usart2.ISR &= ~USART_ISR_RXNE_RXFNE;
}

#ifdef RMEC_RS485_ECHO_BENCH
static void bench_complete_prefix(void)
{
    (void)mock_usart2();
    usart2.ISR |= USART_ISR_TC | USART_ISR_TXE_TXFNF;
    hold_auto_de = false;
}

static void bench_expect_echo(uint8_t sequence)
{
    const uint8_t expected[] = {0xa5U, 0x5aU, 0x72U, sequence};
    const size_t before = loaded;
    const uint32_t terminals = rmec_rs485_bench_observation.terminals;
    for (size_t i = 0U; i < sizeof expected; ++i) {
        dmmc02_rs485_observe_poll();
        bench_complete_prefix();
        CHECK(loaded == before + i + 1U);
        CHECK(transmitted[before + i] == expected[i]);
    }
    dmmc02_rs485_observe_poll();
    CHECK(rmec_rs485_bench_observation.terminals == terminals + 1U);
}

static void bench_frame_timeout(void)
{
    setup();
    dmmc02_rs485_observe_start();
    CHECK(rmec_rs485_bench_observation.run_status == RMEC_OK);
    bench_command(RMEC_RS485_BENCH_ARM_TX, RMEC_OK);
    dmmc02_rs485_observe_poll(); /* Consume the armed generation's start GAP. */
    const uint32_t gaps = rmec_rs485_bench_observation.rx_gaps;

    bench_receive_byte(0xa5U);
    bench_receive_byte(0x5aU);
    bench_receive_byte(0x52U);
    tick += 99U; /* 100 ms between the last prefix byte and the new header. */
    bench_receive_byte(0xa5U);
    CHECK(rmec_rs485_bench_observation.tx_accepted == 0U);
    bench_receive_byte(0x5aU);
    bench_receive_byte(0x52U);
    bench_receive_byte(0x71U);
    bench_expect_echo(0x71U);
    CHECK(rmec_rs485_bench_observation.rx_gaps == gaps + 1U); /* TX direction only. */

    /* A consecutive request can begin as soon as the preceding echo drains. */
    bench_request(0x72U);
    bench_expect_echo(0x72U);

    /* Adjacent bytes 9 ms apart keep a frame intact across tick wrap. */
    tick = UINT32_MAX - 12U;
    bench_receive_byte(0xa5U);
    tick += 8U;
    bench_receive_byte(0x5aU);
    tick += 8U;
    bench_receive_byte(0x52U);
    tick += 8U;
    bench_receive_byte(0x73U);
    bench_expect_echo(0x73U);

    /* A gap at the 10 ms boundary also expires the prefix across wrap. */
    tick = UINT32_MAX - 4U;
    bench_receive_byte(0xa5U);
    bench_receive_byte(0x5aU);
    bench_receive_byte(0x52U);
    tick += 9U;
    bench_request(0x74U);
    bench_expect_echo(0x74U);
    CHECK(rmec_rs485_bench_observation.tx_accepted == 4U);
}
#endif

static void bench_pattern(void)
{
    const uint8_t pattern[] = {0x00U, 0x55U, 0xa5U, 0xffU};
    setup();
    dmmc02_rs485_observe_start();
    bench_command(RMEC_RS485_BENCH_SEND_PATTERN, RMEC_ERROR_NOT_SUPPORTED);
    const uint32_t gaps = rmec_rs485_bench_observation.rx_gaps;
    for (size_t i = 0U; i < sizeof pattern; ++i) { bench_receive_byte(pattern[i]); }
    CHECK(rmec_rs485_bench_observation.rx_bytes == sizeof pattern);
    CHECK(rmec_rs485_bench_observation.rx_gaps == gaps);
    CHECK(rmec_rs485_bench_rx_tail == 0x0055a5ffU);
    CHECK(loaded == 0U && rmec_rs485_bench_observation.tx_accepted == 0U);
    usart2.ISR |= USART_ISR_ORE;
    dmmc02_rs485_observe_poll();
    CHECK(rmec_rs485_bench_rx_tail == 0U && rmec_rs485_bench_observation.rx_gaps == gaps + 1U);
#ifdef RMEC_RS485_ECHO_BENCH
    bench_command(RMEC_RS485_BENCH_ARM_TX, RMEC_OK);
    dmmc02_rs485_observe_poll();
    bench_command(RMEC_RS485_BENCH_SEND_PATTERN, RMEC_OK);
    bench_command(RMEC_RS485_BENCH_SEND_PATTERN, RMEC_ERROR_BUSY);
    bench_complete_prefix();
    CHECK(loaded == 1U && rmec_rs485_bench_observation.tx_accepted == 1U);
    for (size_t i = 1U; i < sizeof pattern; ++i) {
        dmmc02_rs485_observe_poll();
        bench_complete_prefix();
    }
    CHECK(loaded == sizeof pattern && memcmp(transmitted, pattern, sizeof pattern) == 0);
    CHECK(rmec_rs485_bench_observation.terminals == 0U);
    dmmc02_rs485_observe_poll();
    CHECK(rmec_rs485_bench_observation.terminals == 1U);
    CHECK(rmec_rs485_bench_observation.terminal.outcome == RMEC_RS485_TX_COMPLETE);
    CHECK(rmec_rs485_bench_observation.terminal.tc_prefix == sizeof pattern);
    CHECK(rmec_rs485_bench_observation.terminal.rx_turnaround_observed);
    bench_receive_byte(0x00U);
    CHECK(rmec_rs485_bench_observation.first_rx.seen && rmec_rs485_bench_observation.first_rx.byte == 0U);
    bench_command(RMEC_RS485_BENCH_RESTART_RX, RMEC_OK);
    bench_command(RMEC_RS485_BENCH_SEND_PATTERN, RMEC_ERROR_NOT_SUPPORTED);
    CHECK(loaded == sizeof pattern && rmec_rs485_bench_observation.tx_accepted == 1U);
#endif
    uart5_unchanged(OTHER_MUX);
}

static void bench_validation(void)
{
    setup();
    dmmc02_rs485_observe_start();
    CHECK(rmec_rs485_bench_observation.run_status == RMEC_OK);
    CHECK(!rmec_rs485_bench_observation.tx_armed && mode(4U) == GPIO_MODE_OUTPUT_PP);
    dmmc02_rs485_observe_poll(); /* Consume the start GAP. */
    bench_request(0x13U);
    CHECK(rmec_rs485_bench_observation.rx_bytes == 4U && rmec_rs485_bench_observation.terminals == 0U);
    CHECK(loaded == 0U && rmec_rs485_bench_observation.last_rx_byte == 0x13U);
    CHECK(rmec_rs485_bench_observation.tx_accepted == 0U);
    CHECK(rmec_rs485_bench_observation.tx_submit_status == RMEC_ERROR_NOT_INITIALIZED);
    bench_command(RMEC_RS485_BENCH_CANCEL_PREFIX, RMEC_ERROR_NOT_SUPPORTED);
#ifdef RMEC_RS485_ECHO_BENCH
    bench_command(RMEC_RS485_BENCH_ARM_TX, RMEC_OK);
    CHECK(rmec_rs485_bench_observation.tx_armed && mode(4U) == GPIO_MODE_AF_PP);
    dmmc02_rs485_observe_poll();
    bench_request(0x71U);

    const uint8_t echo[] = {0xa5U, 0x5aU, 0x72U, 0x71U};
    for (size_t i = 0; i < sizeof echo; ++i) {
        dmmc02_rs485_observe_poll();
        bench_complete_prefix();
        CHECK(loaded == i + 1U && transmitted[i] == echo[i]);
    }
    /* TC alone cannot finish while the terminal PD4 sample remains high. */
    hold_auto_de = true;
    dmmc02_rs485_observe_poll();
    CHECK(rmec_rs485_bench_observation.terminals == 0U);
    hold_auto_de = false;
    dmmc02_rs485_observe_poll();
    CHECK(rmec_rs485_bench_observation.terminals == 1U);
    CHECK(rmec_rs485_bench_observation.terminal.outcome == RMEC_RS485_TX_COMPLETE);
    CHECK(rmec_rs485_bench_observation.terminal.tc_prefix == sizeof echo);
    CHECK(rmec_rs485_bench_observation.terminal.rx_turnaround_observed);
    CHECK(rmec_rs485_bench_observation.terminal.link.de == RMEC_RS485_DE_LOW);
    CHECK(rmec_rs485_bench_observation.terminal.link.usart_rx_enabled);
    CHECK(rmec_rs485_bench_observation.tx_accepted == 1U);
    CHECK(!rmec_rs485_bench_observation.first_rx.seen);
    usart2.ISR |= USART_ISR_ORE;
    dmmc02_rs485_observe_poll();
    bench_receive_byte(0x81U);
    bench_receive_byte(0x82U);
    CHECK(rmec_rs485_bench_observation.first_rx.seen);
    CHECK(rmec_rs485_bench_observation.first_rx.byte == 0x81U);
    CHECK(rmec_rs485_bench_observation.first_rx.generation ==
          rmec_rs485_bench_observation.terminal.ticket.generation);
    CHECK(rmec_rs485_bench_observation.first_rx.observed_ms >
          rmec_rs485_bench_observation.tx_terminal_ms);
    CHECK(rmec_rs485_bench_observation.first_rx.gap_flags == RMEC_RS485_GAP_OVERRUN);
    const uint32_t echo_started_ms = rmec_rs485_bench_observation.tx_started_ms;
    const rmec_rs485_ticket_t echo_ticket = rmec_rs485_bench_observation.terminal.ticket;

    const uint32_t cancel_started_ms = tick;
    bench_command(RMEC_RS485_BENCH_CANCEL_PREFIX, RMEC_OK);
    CHECK(rmec_rs485_bench_observation.tx_accepted == 2U);
    CHECK(rmec_rs485_bench_observation.tx_started_ms == echo_started_ms);
    CHECK(rmec_rs485_bench_observation.terminal.ticket.request == echo_ticket.request);
    bench_complete_prefix();
    dmmc02_rs485_observe_poll();
    CHECK(loaded == 5U && transmitted[4] == 0xc3U);
    CHECK(rmec_rs485_bench_observation.terminals == 2U);
    CHECK(rmec_rs485_bench_observation.tx_started_ms == cancel_started_ms);
    CHECK(rmec_rs485_bench_observation.terminal.end_requested == RMEC_RS485_END_CANCEL);
    CHECK(rmec_rs485_bench_observation.terminal.loaded == 1U);
    CHECK(rmec_rs485_bench_observation.terminal.tc_prefix == 1U);
    CHECK(rmec_rs485_bench_observation.terminal.outcome == RMEC_RS485_TX_INTERRUPTED);
    CHECK(rmec_rs485_bench_observation.terminal.rx_turnaround_observed);
    CHECK(rmec_rs485_bench_observation.terminal.ticket.generation == echo_ticket.generation);
    CHECK(rmec_rs485_bench_observation.terminal.ticket.request == echo_ticket.request + 1U);
    CHECK(!rmec_rs485_bench_observation.first_rx.seen);
    bench_receive_byte(0x83U);
    CHECK(rmec_rs485_bench_observation.first_rx.seen && rmec_rs485_bench_observation.first_rx.byte == 0x83U);

    bench_command(RMEC_RS485_BENCH_TIMEOUT_PREFIX, RMEC_OK);
    bench_complete_prefix();
    dmmc02_rs485_observe_poll();
    CHECK(rmec_rs485_bench_observation.terminals == 2U);
    dmmc02_rs485_observe_poll();
    CHECK(loaded == 6U && transmitted[5] == 0x3cU);
    CHECK(rmec_rs485_bench_observation.terminals == 3U);
    CHECK(rmec_rs485_bench_observation.terminal.end_requested == RMEC_RS485_END_TIMEOUT);
    CHECK(rmec_rs485_bench_observation.terminal.outcome == RMEC_RS485_TX_INTERRUPTED);
    CHECK(rmec_rs485_bench_observation.terminal.tc_prefix == 1U);
    CHECK(rmec_rs485_bench_observation.terminal.loaded == 1U);
    CHECK(rmec_rs485_bench_observation.terminal.rx_turnaround_observed);
    CHECK(rmec_rs485_bench_observation.terminal.ticket.request == echo_ticket.request + 2U);
    bench_receive_byte(0x84U);
    CHECK(rmec_rs485_bench_observation.first_rx.seen && rmec_rs485_bench_observation.first_rx.byte == 0x84U);

    bench_command(RMEC_RS485_BENCH_TIMEOUT_PREFIX, RMEC_OK);
    /* Keep the model's TC clear to exercise forced isolation and recovery. */
    for (unsigned int i = 0; i < 4U; ++i) { dmmc02_rs485_observe_poll(); }
    CHECK(loaded == 7U && rmec_rs485_bench_observation.terminals == 4U);
    CHECK(rmec_rs485_bench_observation.terminal.outcome == RMEC_RS485_TX_FAULT);
    CHECK(transmitted[6] == 0x3cU && rmec_rs485_bench_observation.terminal.loaded == 1U);
    CHECK(rmec_rs485_bench_observation.terminal.tc_prefix == 0U);
    CHECK(rmec_rs485_bench_observation.terminal.end_requested == RMEC_RS485_END_TIMEOUT);
    CHECK(!rmec_rs485_bench_observation.terminal.rx_turnaround_observed);
    CHECK(rmec_rs485_bench_observation.terminal.ticket.request == echo_ticket.request + 3U);
    CHECK(rmec_rs485_bench_observation.terminal.isolation_confirmed);
    CHECK(rmec_rs485_bench_observation.tx_accepted == 4U);
    CHECK(!rmec_rs485_bench_observation.first_rx.seen);
    CHECK(!rmec_rs485_bench_observation.tx_armed && mode(4U) == GPIO_MODE_OUTPUT_PP);
    bench_command(RMEC_RS485_BENCH_ARM_TX, RMEC_ERROR_HARDWARE);
    stuck_gpio_de = true;
    bench_command(RMEC_RS485_BENCH_RESTART_RX, RMEC_ERROR_HARDWARE);
    CHECK(!rmec_rs485_bench_observation.tx_armed && rmec_rs485_bench_observation.terminals == 4U);
    stuck_gpio_de = false;
    bench_command(RMEC_RS485_BENCH_RESTART_RX, RMEC_OK);
    dmmc02_rs485_observe_poll();
    bench_request(0x45U);
    CHECK(loaded == 7U && rmec_rs485_bench_observation.terminals == 4U);
    CHECK(rmec_rs485_bench_observation.last_rx_byte == 0x45U);
    CHECK(rmec_rs485_bench_observation.rx_generation != rmec_rs485_bench_observation.terminal.ticket.generation);
    CHECK(!rmec_rs485_bench_observation.first_rx.seen);
    bench_command(RMEC_RS485_BENCH_ARM_TX, RMEC_OK);
    dmmc02_rs485_observe_poll();
    bench_request(0x46U);
    bench_expect_echo(0x46U);
    CHECK(loaded == 11U && rmec_rs485_bench_observation.tx_accepted == 5U);
    CHECK(rmec_rs485_bench_observation.terminal.ticket.generation != echo_ticket.generation);
    CHECK(rmec_rs485_bench_observation.terminal.ticket.request == echo_ticket.request + 4U);
    CHECK(rmec_rs485_bench_observation.terminal.outcome == RMEC_RS485_TX_COMPLETE);
    bench_receive_byte(0x85U);
    CHECK(rmec_rs485_bench_observation.first_rx.seen && rmec_rs485_bench_observation.first_rx.byte == 0x85U);
    CHECK(rmec_rs485_bench_observation.first_rx.generation ==
          rmec_rs485_bench_observation.terminal.ticket.generation);
#else
    bench_command(RMEC_RS485_BENCH_ARM_TX, RMEC_ERROR_NOT_SUPPORTED);
    bench_command(RMEC_RS485_BENCH_TIMEOUT_PREFIX, RMEC_ERROR_NOT_SUPPORTED);
    bench_command(RMEC_RS485_BENCH_RESTART_RX, RMEC_OK);
    dmmc02_rs485_observe_poll();
    bench_receive_byte(0x81U);
    CHECK(rmec_rs485_bench_observation.rx_generation == 2U);
    CHECK(rmec_rs485_bench_observation.rx_bytes == 5U);
    CHECK(rmec_rs485_bench_observation.tx_accepted == 0U);
    CHECK(rmec_rs485_bench_observation.terminals == 0U && loaded == 0U);
    CHECK(!rmec_rs485_bench_observation.first_rx.seen);
    CHECK(!rmec_rs485_bench_observation.tx_armed && !hold_auto_de);
    CHECK(mode(4U) == GPIO_MODE_OUTPUT_PP && mode(5U) == GPIO_MODE_INPUT);
#endif
    usart2.CR1 &= ~USART_CR1_RE;
    usart2.ISR &= ~USART_ISR_REACK;
    dmmc02_rs485_observe_poll();
    CHECK(rmec_rs485_bench_observation.run_status == RMEC_ERROR_HARDWARE);
    CHECK(!rmec_rs485_bench_observation.tx_armed);
    dmmc02_rs485_observe_poll();
    CHECK(rmec_rs485_bench_observation.gap_flags == RMEC_RS485_GAP_FAULT);
    bench_command(RMEC_RS485_BENCH_RESTART_RX, RMEC_OK);
    CHECK(!rmec_rs485_bench_observation.rcc_mux_changed && rmec_rs485_bench_observation.rcc_mux_last == 0U);
    uart5_unchanged(OTHER_MUX);
}

int main(int argc, char *argv[])
{
    if (argc == 2 && strcmp(argv[1], "pattern") == 0) {
        bench_pattern();
        return EXIT_SUCCESS;
    }
    if (argc == 2 && strcmp(argv[1], "v1_frozen_tick") == 0) {
        v1_frozen_tick();
        return EXIT_SUCCESS;
    }
    if (argc == 2 && strcmp(argv[1], "v1_binding") == 0) {
        v1_binding();
        v1_receive_direction(false);
        v1_receive_direction(true);
        v1_isolation_failure(false);
        v1_isolation_failure(true);
        v1_de_release();
        v1_pin_loss();
        v1_tx_loss();
        return EXIT_SUCCESS;
    }
#ifdef RMEC_RS485_ECHO_BENCH
    if (argc == 2 && strcmp(argv[1], "frame_timeout") == 0) {
        bench_frame_timeout();
        return EXIT_SUCCESS;
    }
#endif
    if (argc == 2 && strcmp(argv[1], "bench") == 0) {
        bench_validation();
        return EXIT_SUCCESS;
    }
    copied_port_cannot_release_p4();
    claims_mux_and_rollback();
    receiver_loss();
    rx_pin_loss();
    async_direction(false, CHECK_RX);
    async_direction(true, CHECK_RX);
    async_direction(true, CHECK_TX);
    async_direction(true, WAIT_TXE);
    async_direction(true, CANCEL_TX);
    async_direction(true, EXPIRE_TX);
    inverted_de(false);
    inverted_de(true);
    for (unsigned int i = 0; i < 12U; ++i) {
        link_loss_in_flight(i, 2U);
        link_loss_in_flight(i, 1U);
    }
    line_drift();
    direction_and_fault();
    return EXIT_SUCCESS;
}
