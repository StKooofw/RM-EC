#include "board_c_io.h"
#include "board_c_diagnostics.h"
#include "board_c_rgb_observe.h"
#include "rmec_time.h"
#include "stm32f407_board_io.h"
#include "stm32f4xx_hal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); exit(1); } } while (0)

GPIO_TypeDef test_gpio_a, test_gpio_g, test_gpio_h;
TIM_TypeDef test_tim5, test_tim7;
RCC_TypeDef test_rcc;
USART_TypeDef test_usart6;
static unsigned int timer_resets, gpio_claims, gpio_changes;
static const rmec_pwm_config_t blue = {1000U, 1000U};
static const rmec_pwm_config_t green = {1000U, 2500U};
static const rmec_pwm_config_t red = {1000U, 7500U};
static const rmec_pwm_config_t other_rate = {2000U, 5000U};
static unsigned int observer_waits;
static bool blue_held;
static bool blue_fault_on_init;

void test_gpio_h_clock_enable(void) { ++gpio_claims; }
void test_tim5_reset(void) { ++timer_resets; test_tim5 = (TIM_TypeDef){0}; }
uint32_t HAL_RCC_GetPCLK1Freq(void) { return 42000000U; }
static uint32_t pclk2 = 84000000U;
static bool lose_tx_mode;
uint32_t HAL_RCC_GetPCLK2Freq(void) { return pclk2; }
uint32_t HAL_GetTick(void) { return 0; }
static bool usart6_irq_enabled;
uint32_t NVIC_GetEnableIRQ(int irq) { return irq == TIM7_IRQn || (irq == USART6_IRQn && usart6_irq_enabled); }

unsigned int test_pin_index(uint32_t mask)
{
    unsigned int pin = 0U;
    while ((1U << pin) != mask) { ++pin; CHECK(pin < 16U); }
    return pin;
}

void HAL_GPIO_Init(GPIO_TypeDef *gpio, const GPIO_InitTypeDef *config)
{
    ++gpio_changes;
    const unsigned int pin = test_pin_index(config->Pin);
    if (gpio == GPIOG) {
        CHECK(__HAL_RCC_GPIOG_IS_CLK_ENABLED());
        if (lose_tx_mode && config->Mode == GPIO_MODE_AF_PP) { return; }
    }
    if (config->Mode == GPIO_MODE_AF_PP) { gpio->OTYPER &= ~config->Pin; }
    if (gpio == GPIOH && config->Mode == GPIO_MODE_OUTPUT_PP) {
        CHECK(gpio->BSRR == (config->Pin << 16U));
        gpio->ODR &= ~config->Pin;
    }
    const unsigned int mode_shift = pin * 2U;
    const unsigned int af_shift = (pin % 8U) * 4U;
    gpio->MODER = (gpio->MODER & ~(3U << mode_shift)) | (config->Mode << mode_shift);
    gpio->AFR[pin / 8U] = (gpio->AFR[pin / 8U] & ~(15U << af_shift)) | (config->Alternate << af_shift);
}

static unsigned int pin_mode(unsigned int pin)
{
    return (GPIOH->MODER >> (2U * pin)) & 3U;
}

static void observe_delay(uint32_t duration)
{
    if (blue_fault_on_init) {
        CHECK(duration == 100U && TIM5->CCER == 0x110U && pin_mode(10) == 1U);
        GPIOH->IDR = 0U;
        return;
    }
    CHECK(duration == 100U && TIM5->CCER == 0x111U && (TIM5->CR1 & TIM_CR1_CEN));
    CHECK(TIM5->PSC == 0U && TIM5->ARR == 83999U);
    CHECK(TIM5->CCR1 == (blue_held ? 33600U : 8400U));
    CHECK(TIM5->CCR2 == 16800U && TIM5->CCR3 == 25200U);
    CHECK(pin_mode(10) == 2U && pin_mode(11) == 2U && pin_mode(12) == 2U);
    ++observer_waits;
}

const rmec_time_source_t board_c_platform_time = {.delay_ms = observe_delay};

static void foreign_tim5(void)
{
    /* External timebase lease, independent of Board C's USART6/TIM7. */
    RCC->APB1ENR = RCC_APB1ENR_TIM5EN | 1U;
    RCC->APB2ENR = RCC_APB2ENR_USART6EN;
    TIM5->CR1 = TIM_CR1_CEN;
    TIM5->ARR = UINT32_MAX;
    TIM5->PSC = 83U;
    TIM5->CCER = 0x1234U;
    TIM7->DIER = TIM_DIER_UIE;
    USART6->BRR = 729U;
    const TIM_TypeDef foreign = test_tim5;
    const GPIO_TypeDef pins = test_gpio_h;
    rmec_pwm_rate_t rate = {4U, 5U};
    CHECK(rmec_pwm_init(&board_c_green_led_pwm, &green, &rate) == RMEC_ERROR_BUSY);
    CHECK(rmec_pwm_init(&board_c_red_led_pwm, &red, &rate) == RMEC_ERROR_BUSY);
    CHECK(rmec_pwm_init(&board_c_blue_led_pwm, &blue, &rate) == RMEC_ERROR_BUSY);
    board_c_rgb_observe();
    CHECK(board_c_blue_led_status == RMEC_ERROR_BUSY && observer_waits == 0U);
    for (unsigned int i = 0U; i < 3U; ++i) {
        CHECK(board_c_rgb_status[i] == RMEC_ERROR_BUSY);
    }
    CHECK(rate.numerator_hz == 4U && rate.denominator == 5U);
    CHECK(memcmp(&test_tim5, &foreign, sizeof foreign) == 0);
    CHECK(memcmp(GPIOH, &pins, sizeof pins) == 0);
    CHECK(RCC->APB1ENR == (RCC_APB1ENR_TIM5EN | 1U) && RCC->APB2ENR == RCC_APB2ENR_USART6EN);
    CHECK(USART6->BRR == 729U && TIM7->DIER == TIM_DIER_UIE);
    CHECK(timer_resets == 0U && gpio_changes == 0U && gpio_claims == 0U);
    RCC->APB1ENR &= ~RCC_APB1ENR_TIM5EN;
}

static void rgb(void)
{
    CHECK(rmec_board_uart_console == &board_c_console_tx);
    CHECK(rmec_board_pwm_indicator == &board_c_blue_led_pwm);
    const rmec_uart_config_t console = {
        .baud_rate = 115200U, .data_bits = 8U, .stop_bits = 1U, .tx_enabled = true,
    };
    RCC->APB2ENR = 0U;
    TIM7->CR1 = TIM_CR1_CEN;
    USART6->SR = USART_SR_TC | USART_SR_TXE;
    const USART_TypeDef reserved = test_usart6;
    const GPIO_TypeDef pins = test_gpio_g;
    usart6_irq_enabled = true;
    CHECK(rmec_uart_init(&board_c_console_tx, &console) == RMEC_ERROR_BUSY);
    usart6_irq_enabled = false;
    RCC->APB2RSTR = RCC_APB2RSTR_USART6RST;
    CHECK(rmec_uart_init(&board_c_console_tx, &console) == RMEC_ERROR_BUSY);
    CHECK(RCC->APB2RSTR == RCC_APB2RSTR_USART6RST && RCC->APB2ENR == 0U);
    CHECK(memcmp(USART6, &reserved, sizeof reserved) == 0 && memcmp(GPIOG, &pins, sizeof pins) == 0);
    CHECK(board_c_console_tx.status.state == RMEC_UART_UNINITIALIZED);
    RCC->APB2RSTR = 0U;
    CHECK(rmec_uart_init(&board_c_console_tx, &console) == RMEC_OK);
    const USART_TypeDef uart = test_usart6;
    rmec_pwm_rate_t rate;
    CHECK(rmec_pwm_init(&board_c_blue_led_pwm, &blue, &rate) == RMEC_OK);
    CHECK(rate.numerator_hz == 84000000U && rate.denominator == 84000U);
    CHECK(rmec_pwm_set_enabled(&board_c_blue_led_pwm, true) == RMEC_OK);
    TIM5->EGR = 0U; /* A write-only hardware register, observed here by the mock. */
    rmec_pwm_t alias = {.backend = board_c_blue_led_pwm.backend, .binding = board_c_blue_led_pwm.binding};
    const unsigned int changes = gpio_changes;
    CHECK(rmec_pwm_init(&alias, &blue, &rate) == RMEC_ERROR_BUSY);
    CHECK(rmec_pwm_deinit(&alias) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_pwm_init(&board_c_green_led_pwm, &other_rate, &rate) == RMEC_ERROR_BUSY);
    CHECK(gpio_changes == changes && TIM5->CCR1 == 8400U && TIM5->EGR == 0U);
    CHECK(rmec_pwm_init(&board_c_green_led_pwm, &green, &rate) == RMEC_OK);
    CHECK(rmec_pwm_init(&board_c_red_led_pwm, &red, &rate) == RMEC_OK);
    CHECK(rmec_pwm_configure(&board_c_red_led_pwm, &other_rate, &rate) == RMEC_ERROR_BUSY);
    CHECK(TIM5->PSC == 0U && TIM5->ARR == 83999U && timer_resets == 1U && gpio_claims == 1U);
    CHECK(TIM5->CCMR1 == 0x6868U && TIM5->CCMR2 == 0x68U);
    CHECK(TIM5->CCR1 == 8400U && TIM5->CCR2 == 21000U && TIM5->CCR3 == 63000U);
    CHECK(rmec_pwm_set_enabled(&board_c_green_led_pwm, true) == RMEC_OK);
    CHECK(rmec_pwm_set_enabled(&board_c_red_led_pwm, true) == RMEC_OK);
    CHECK(TIM5->EGR == 0U && TIM5->CCER == 0x111U && (TIM5->CR1 & TIM_CR1_CEN));
    CHECK(pin_mode(10) == 2U && pin_mode(11) == 2U && pin_mode(12) == 2U);
    CHECK((GPIOH->AFR[1] & 0xFFF00U) == 0x22200U);
    CHECK(rmec_pwm_set_duty(&board_c_green_led_pwm, 5000U) == RMEC_OK);
    CHECK(TIM5->CCR1 == 8400U && TIM5->CCR2 == 42000U && TIM5->CCR3 == 63000U);
    CHECK(rmec_pwm_set_enabled(&board_c_green_led_pwm, false) == RMEC_OK);
    CHECK(TIM5->CCER == 0x101U && (TIM5->CR1 & TIM_CR1_CEN) && pin_mode(11) == 1U);
    CHECK(GPIOH->BSRR == (1U << 27));
    CHECK(rmec_pwm_configure(&board_c_green_led_pwm, &green, &rate) == RMEC_OK);
    CHECK(TIM5->CCR2 == 21000U && TIM5->EGR == 0U);
    CHECK(rmec_pwm_deinit(&board_c_blue_led_pwm) == RMEC_OK);
    CHECK(rmec_pwm_deinit(&board_c_blue_led_pwm) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(pin_mode(10) == 1U && GPIOH->BSRR == (1U << 26));
    CHECK(TIM5->CCER == 0x100U && (TIM5->CR1 & TIM_CR1_CEN) && TIM5->EGR == 0U);
    CHECK(TIM5->CCR3 == 63000U && (RCC->APB1ENR & RCC_APB1ENR_TIM5EN));
    CHECK(rmec_pwm_set_enabled(&board_c_red_led_pwm, false) == RMEC_OK);
    CHECK(pin_mode(12) == 1U && GPIOH->BSRR == (1U << 28));
    CHECK(TIM5->CCER == 0U && !(TIM5->CR1 & TIM_CR1_CEN));
    CHECK(rmec_pwm_configure(&board_c_red_led_pwm, &other_rate, &rate) == RMEC_ERROR_BUSY);
    CHECK(rmec_pwm_deinit(&board_c_green_led_pwm) == RMEC_OK);
    CHECK(rmec_pwm_configure(&board_c_red_led_pwm, &other_rate, &rate) == RMEC_OK);
    CHECK(TIM5->ARR == 41999U && TIM5->CCR3 == 21000U);
    CHECK(rmec_pwm_deinit(&board_c_red_led_pwm) == RMEC_OK);
    CHECK(RCC->APB1ENR == 1U && timer_resets == 1U && gpio_claims == 1U);
    CHECK(RCC->APB2ENR == RCC_APB2ENR_USART6EN && memcmp(USART6, &uart, sizeof uart) == 0);
    CHECK(TIM7->CR1 == TIM_CR1_CEN && TIM7->DIER == TIM_DIER_UIE);
    const uint8_t byte = 0x43U;
    size_t accepted = 0U;
    USART6->DR = 0x55U;
    USART6->SR = 0U;
    CHECK(rmec_uart_write(&board_c_console_tx, &byte, 1U, 1U, &accepted) == RMEC_ERROR_HARDWARE);
    CHECK(accepted == 0U && USART6->DR == 0x55U);
    USART6->CR1 &= ~USART_CR1_TE;
    CHECK(rmec_uart_write(&board_c_console_tx, &byte, 1U, 0U, &accepted) == RMEC_ERROR_HARDWARE);
    CHECK(accepted == 0U && USART6->DR == 0x55U);
    CHECK(rmec_uart_configure(&board_c_console_tx, &console) == RMEC_ERROR_HARDWARE);
    USART6->SR = USART_SR_TXE;
    CHECK(rmec_uart_deinit(&board_c_console_tx) == RMEC_OK);
    CHECK(rmec_uart_init(&board_c_console_tx, &console) == RMEC_OK);
    CHECK(rmec_uart_deinit(&board_c_console_tx) == RMEC_ERROR_BUSY);
    CHECK(rmec_uart_configure(&board_c_console_tx, &console) == RMEC_ERROR_BUSY);
    USART6->CR1 = USART_CR1_TE;
    CHECK(rmec_uart_write(&board_c_console_tx, &byte, 1U, 0U, &accepted) == RMEC_ERROR_HARDWARE);
    CHECK(accepted == 0U && USART6->DR == 0x55U);
    CHECK(rmec_uart_deinit(&board_c_console_tx) == RMEC_OK);
    CHECK(rmec_uart_init(&board_c_console_tx, &console) == RMEC_OK);
    RCC->APB2ENR &= ~RCC_APB2ENR_USART6EN;
    CHECK(rmec_uart_write(&board_c_console_tx, &byte, 1U, 0U, &accepted) == RMEC_ERROR_HARDWARE);
    CHECK(accepted == 0U && USART6->DR == 0x55U);
    CHECK(rmec_uart_deinit(&board_c_console_tx) == RMEC_OK);
    CHECK(rmec_uart_init(&board_c_console_tx, &console) == RMEC_OK);
    USART6->SR = USART_SR_TC | USART_SR_TXE;
    CHECK(rmec_uart_write(&board_c_console_tx, &byte, 1U, 0U, &accepted) == RMEC_OK);
    CHECK(accepted == 1U && USART6->DR == byte);
    USART6->SR = USART_SR_TXE;
    CHECK(rmec_uart_deinit(&board_c_console_tx) == RMEC_ERROR_BUSY);
    RCC->APB2ENR &= ~RCC_APB2ENR_USART6EN;
    CHECK(rmec_uart_deinit(&board_c_console_tx) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_uart_init(&board_c_console_tx, &console) == RMEC_OK);
    USART6->SR = USART_SR_TC | USART_SR_TXE;
    CHECK(rmec_uart_write(&board_c_console_tx, &byte, 1U, 0U, &accepted) == RMEC_OK);
    CHECK(rmec_uart_deinit(&board_c_console_tx) == RMEC_OK);
    uint32_t *settings[] = {&USART6->BRR, &USART6->CR1, &USART6->CR2, &pclk2, &GPIOG->AFR[1],
                            &GPIOG->MODER, &GPIOG->OTYPER, &RCC->AHB1ENR, &USART6->CR3};
    const uint32_t line_changes[] = {1U, 1U << 15, 1U << 13, 0x1000000U, 1U << 24, 1U << 28,
                                     1U << 14, RCC_AHB1ENR_GPIOGEN, 1U << 9};
    for (unsigned i = 0; i < sizeof line_changes / sizeof line_changes[0]; ++i) {
        CHECK(rmec_uart_init(&board_c_console_tx, &console) == RMEC_OK);
        CHECK(rmec_uart_write(&board_c_console_tx, &byte, 1U, 0U, &accepted) == RMEC_OK);
        USART6->DR = 0x55U;
        *settings[i] ^= line_changes[i];
        CHECK(rmec_uart_write(&board_c_console_tx, &byte, 1U, 0U, &accepted) == RMEC_ERROR_HARDWARE);
        CHECK(!accepted && USART6->DR == 0x55U);
        *settings[i] ^= line_changes[i];
        CHECK(rmec_uart_write(&board_c_console_tx, &byte, 1U, 0U, &accepted) == RMEC_ERROR_HARDWARE);
        CHECK(!accepted && USART6->DR == 0x55U);
        CHECK(rmec_uart_deinit(&board_c_console_tx) == RMEC_ERROR_HARDWARE);
    }
    lose_tx_mode = true;
    CHECK(rmec_uart_init(&board_c_console_tx, &console) == RMEC_ERROR_HARDWARE);
    CHECK(!(RCC->APB2ENR & RCC_APB2ENR_USART6EN) && USART6->CR1 == 0U);
    CHECK(rmec_uart_init(&board_c_console_tx, &console) == RMEC_ERROR_BUSY);
    /* Another consumer may acquire USART6 after the backend rolls back. */
    RCC->APB2ENR |= RCC_APB2ENR_USART6EN;
    USART6->CR1 = USART_CR1_UE;
    const unsigned int before_cleanup = gpio_changes;
    CHECK(rmec_uart_deinit(&board_c_console_tx) == RMEC_OK);
    CHECK((RCC->APB2ENR & RCC_APB2ENR_USART6EN) && USART6->CR1 == USART_CR1_UE);
    CHECK(gpio_changes == before_cleanup);
    RCC->APB2ENR &= ~RCC_APB2ENR_USART6EN;
    CHECK(board_c_console_write('C') == RMEC_ERROR_HARDWARE);
    CHECK(!(RCC->APB2ENR & RCC_APB2ENR_USART6EN));
    lose_tx_mode = false;
    CHECK(board_c_console_write('C') == RMEC_OK);
    CHECK(USART6->DR == 'C' && !(RCC->APB2ENR & RCC_APB2ENR_USART6EN));
    CHECK(rmec_uart_init(&board_c_console_tx, &console) == RMEC_OK);
    CHECK(board_c_console_write('X') == RMEC_ERROR_BUSY);
    CHECK(USART6->DR == 'C' && (RCC->APB2ENR & RCC_APB2ENR_USART6EN));
    CHECK(rmec_uart_write(&board_c_console_tx, &byte, 1U, 0U, &accepted) == RMEC_OK);
    RCC->AHB1ENR &= ~RCC_AHB1ENR_GPIOGEN;
    CHECK(rmec_uart_deinit(&board_c_console_tx) == RMEC_ERROR_HARDWARE);
    CHECK(!(RCC->APB2ENR & RCC_APB2ENR_USART6EN) && !(GPIOG->MODER & (3U << 28)));
    CHECK(rmec_uart_init(&board_c_console_tx, &console) == RMEC_OK);
    CHECK(rmec_uart_write(&board_c_console_tx, &byte, 1U, 0U, &accepted) == RMEC_OK);
    GPIOG->AFR[1] ^= 1U << 24;
    CHECK(rmec_uart_configure(&board_c_console_tx, &console) == RMEC_ERROR_HARDWARE);
    CHECK(!(RCC->APB2ENR & RCC_APB2ENR_USART6EN) && USART6->CR1 == 0U);
    CHECK(rmec_uart_deinit(&board_c_console_tx) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_pwm_init(&board_c_green_led_pwm, &other_rate, &rate) == RMEC_OK && timer_resets == 2U);
    CHECK(rmec_pwm_deinit(&board_c_green_led_pwm) == RMEC_OK);
}

static void observer(void)
{
    const unsigned int resets_before = timer_resets;
    const TIM_TypeDef tick = test_tim7;
    const USART_TypeDef uart = test_usart6;
    board_c_rgb_observe();
    CHECK(observer_waits == 1U && timer_resets == resets_before + 1U);
    CHECK(board_c_blue_led_status == RMEC_OK);
    for (unsigned int i = 0U; i < 3U; ++i) {
        CHECK(board_c_rgb_status[i] == RMEC_OK && pin_mode(10U + i) == 1U);
    }
    CHECK(TIM5->CCER == 0U && (RCC->APB1ENR & RCC_APB1ENR_TIM5EN) == 0U);

    rmec_pwm_t alias = {.backend = board_c_blue_led_pwm.backend, .binding = board_c_blue_led_pwm.binding};
    const rmec_pwm_config_t shared_rate = {1000U, 4000U};
    rmec_pwm_rate_t rate;
    CHECK(rmec_pwm_init(&alias, &shared_rate, &rate) == RMEC_OK);
    CHECK(rmec_pwm_set_enabled(&alias, true) == RMEC_OK);
    blue_held = true;
    board_c_rgb_observe();
    CHECK(observer_waits == 2U && timer_resets == resets_before + 2U);
    CHECK(board_c_blue_led_status == RMEC_ERROR_BUSY && board_c_rgb_status[0] == RMEC_ERROR_BUSY);
    CHECK(board_c_rgb_status[1] == RMEC_OK && board_c_rgb_status[2] == RMEC_OK);
    CHECK(TIM5->CCER == 1U && TIM5->CCR1 == 33600U && pin_mode(10) == 2U);
    CHECK(pin_mode(11) == 1U && pin_mode(12) == 1U);
    CHECK(rmec_pwm_deinit(&alias) == RMEC_OK);
    CHECK((RCC->APB1ENR & RCC_APB1ENR_TIM5EN) == 0U);
    CHECK(memcmp(TIM7, &tick, sizeof tick) == 0 && memcmp(USART6, &uart, sizeof uart) == 0);
}

static void failed_isolation_retains_ownership(void)
{
    rmec_pwm_rate_t rate;
    rmec_pwm_t alias = {.backend = board_c_blue_led_pwm.backend, .binding = board_c_blue_led_pwm.binding};
    CHECK(rmec_pwm_init(&board_c_blue_led_pwm, &blue, &rate) == RMEC_OK);
    CHECK(rmec_pwm_init(&board_c_red_led_pwm, &red, &rate) == RMEC_OK);
    CHECK(rmec_pwm_set_enabled(&board_c_blue_led_pwm, true) == RMEC_OK);
    CHECK(rmec_pwm_set_enabled(&board_c_red_led_pwm, true) == RMEC_OK);
    CHECK(rmec_pwm_set_enabled(&board_c_blue_led_pwm, false) == RMEC_OK);
    GPIOH->IDR = 1U << 10U;
    CHECK(rmec_pwm_set_enabled(&board_c_blue_led_pwm, false) == RMEC_ERROR_HARDWARE);
    CHECK(TIM5->CCER == 0x100U && (TIM5->CR1 & TIM_CR1_CEN));
    CHECK(rmec_pwm_set_enabled(&board_c_blue_led_pwm, true) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_pwm_deinit(&board_c_blue_led_pwm) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_pwm_init(&alias, &blue, &rate) == RMEC_ERROR_BUSY);
    CHECK(rmec_pwm_init(&board_c_blue_led_pwm, &blue, &rate) == RMEC_ERROR_BUSY);
    GPIOH->IDR = 0U;
    CHECK(rmec_pwm_deinit(&board_c_blue_led_pwm) == RMEC_OK);
    CHECK(TIM5->CCER == 0x100U && TIM5->CCR3 == 63000U && (TIM5->CR1 & TIM_CR1_CEN));
    CHECK(rmec_pwm_deinit(&board_c_red_led_pwm) == RMEC_OK);
    CHECK((RCC->APB1ENR & RCC_APB1ENR_TIM5EN) == 0U);

    GPIOH->IDR = 1U << 10U;
    CHECK(rmec_pwm_init(&board_c_blue_led_pwm, &blue, &rate) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_pwm_init(&alias, &blue, &rate) == RMEC_ERROR_BUSY);
    CHECK(rmec_pwm_init(&board_c_blue_led_pwm, &blue, &rate) == RMEC_ERROR_BUSY);
    GPIOH->IDR = 0U;
    CHECK(rmec_pwm_deinit(&board_c_blue_led_pwm) == RMEC_OK);
    CHECK(rmec_pwm_init(&alias, &blue, &rate) == RMEC_OK);
    CHECK(rmec_pwm_deinit(&alias) == RMEC_OK);

    CHECK(rmec_pwm_init(&board_c_red_led_pwm, &red, &rate) == RMEC_OK);
    CHECK(rmec_pwm_set_enabled(&board_c_red_led_pwm, true) == RMEC_OK);
    GPIOH->IDR = 1U << 10U;
    blue_fault_on_init = true;
    board_c_rgb_observe();
    CHECK(board_c_rgb_status[0] == RMEC_ERROR_HARDWARE);
    CHECK(board_c_rgb_status[1] == RMEC_OK && board_c_rgb_status[2] == RMEC_ERROR_BUSY);
    CHECK(TIM5->CCER == 0x100U && TIM5->CCR3 == 63000U && (TIM5->CR1 & TIM_CR1_CEN));
    CHECK(rmec_pwm_deinit(&board_c_red_led_pwm) == RMEC_OK);
    CHECK((RCC->APB1ENR & RCC_APB1ENR_TIM5EN) == 0U);
    CHECK(rmec_pwm_init(&alias, &blue, &rate) == RMEC_OK);
    CHECK(rmec_pwm_deinit(&alias) == RMEC_OK);
}

static void lost_output_path(void)
{
    rmec_pwm_t *pwm = &board_c_blue_led_pwm;
    rmec_pwm_rate_t rate;
    for (unsigned int i = 0; i < 6U; ++i) {
        CHECK(rmec_pwm_init(pwm, &blue, &rate) == RMEC_OK);
        if (i != 0U) { CHECK(rmec_pwm_set_enabled(pwm, true) == RMEC_OK); }
        if (i < 3U) {
            RCC->APB1ENR &= ~RCC_APB1ENR_TIM5EN;
        } else if (i == 3U) {
            TIM5->CR1 &= ~TIM_CR1_CEN;
        } else if (i == 4U) {
            TIM5->CCER &= ~TIM_CCER_CC1E;
        } else {
            GPIOH->AFR[1] &= ~(15U << 8U);
        }
        const rmec_status_t status = i == 2U || i == 4U
            ? rmec_pwm_set_duty(pwm, 3000U) : rmec_pwm_set_enabled(pwm, true);
        CHECK(status == RMEC_ERROR_HARDWARE && pin_mode(10U) == GPIO_MODE_OUTPUT_PP);
        CHECK(rmec_pwm_set_enabled(pwm, true) == RMEC_ERROR_HARDWARE);
        CHECK(rmec_pwm_deinit(pwm) == RMEC_OK);
        CHECK(!(RCC->APB1ENR & RCC_APB1ENR_TIM5EN));
    }
}

static void lost_channel_preserves_peer(void)
{
    rmec_pwm_rate_t rate;
    CHECK(rmec_pwm_init(&board_c_red_led_pwm, &red, &rate) == RMEC_OK);
    CHECK(rmec_pwm_init(&board_c_blue_led_pwm, &blue, &rate) == RMEC_OK);
    CHECK(rmec_pwm_set_enabled(&board_c_red_led_pwm, true) == RMEC_OK);
    CHECK(rmec_pwm_set_enabled(&board_c_blue_led_pwm, true) == RMEC_OK);
    TIM5->EGR = 0U;
    TIM5->CCER &= ~TIM_CCER_CC1E;
    CHECK(rmec_pwm_set_enabled(&board_c_blue_led_pwm, true) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_pwm_deinit(&board_c_blue_led_pwm) == RMEC_OK);
    CHECK(TIM5->CCER == TIM_CCER_CC3E && (TIM5->CR1 & TIM_CR1_CEN));
    CHECK(TIM5->CCR3 == 63000U && TIM5->EGR == 0U && pin_mode(12U) == GPIO_MODE_AF_PP);
    CHECK(rmec_pwm_deinit(&board_c_red_led_pwm) == RMEC_OK);
}

int main(void)
{
    foreign_tim5();
    rgb();
    observer();
    failed_isolation_retains_ownership();
    lost_output_path();
    lost_channel_preserves_peer();
    return EXIT_SUCCESS;
}
