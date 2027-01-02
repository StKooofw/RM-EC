#include "dmmc02_gpio.h"
#include "dmmc02_gpio_v1.h"
#include "dmmc02_uart.h"
#include "stm32h7_uart.h"
#include "stm32h7xx_hal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                             \
    do {                                                                                             \
        if (!(condition)) {                                                                          \
            fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #condition);                           \
            exit(EXIT_FAILURE);                                                                      \
        }                                                                                            \
    } while (0)

enum { TEST_PIN = 6, TEST_MASK = 1U << TEST_PIN, NEIGHBOUR = 1U << 9 };
GPIO_TypeDef mock_gpioa, mock_gpioc;
uint32_t mock_usart1;

/* Link the actual UART BSP binding without executing any UART backend calls. */
const rmec_uart_backend_t stm32h7_uart_backend = {0};

static uint32_t ipsr;
static uint32_t locked;
static bool clock_a, clock_c;
static unsigned int init_calls, clock_calls, reads, writes, event, last_init, last_write;
static uint32_t latch_at_init;

uint32_t __get_IPSR(void)
{
    return ipsr;
}

void mock_enable_gpio_clock(GPIO_TypeDef *port)
{
    CHECK(port == GPIOA || port == GPIOC);
    if (port == GPIOA) {
        clock_a = true;
    } else {
        clock_c = true;
    }
    ++clock_calls;
}

static void check_access(const GPIO_TypeDef *port, uint32_t mask)
{
    CHECK(ipsr == 0U && (port == GPIOA ? clock_a : port == GPIOC && clock_c));
    CHECK(mask != 0U && mask <= 0x8000U && (mask & (mask - 1U)) == 0U);
}

void HAL_GPIO_Init(GPIO_TypeDef *port, GPIO_InitTypeDef *config)
{
    const uint32_t mask = config->Pin;
    check_access(port, mask);
    ++init_calls;
    last_init = ++event;
    latch_at_init = port->ODR;
    if ((locked & mask) != 0U) {
        return;
    }
    unsigned int shift = 0U;
    for (uint32_t pin = mask; pin > 1U; pin >>= 1U) {
        shift += 2U;
    }
    if (config->Mode != GPIO_MODE_INPUT) {
        port->OSPEEDR = (port->OSPEEDR & ~(3U << shift)) | (config->Speed << shift);
        port->OTYPER = (port->OTYPER & ~mask) | (config->Mode == GPIO_MODE_OUTPUT_OD ? mask : 0U);
    }
    port->PUPDR = (port->PUPDR & ~(3U << shift)) | (config->Pull << shift);
    port->MODER = (port->MODER & ~(3U << shift)) | ((config->Mode & 3U) << shift);
}

GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint16_t pin)
{
    check_access(port, pin);
    ++reads;
    return (port->IDR & pin) != 0U ? GPIO_PIN_SET : GPIO_PIN_RESET;
}

void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState state)
{
    check_access(port, pin);
    ++writes;
    last_write = ++event;
    if (state == GPIO_PIN_SET) {
        port->ODR |= pin;
    } else {
        port->ODR &= ~(uint32_t)pin;
    }
}

static const stm32h7_gpio_port_policy_t fixture_policy = {
    .port = STM32H7_GPIO_PORT_A,
    .input_mask = TEST_MASK,
    .output_mask = TEST_MASK,
};
static const stm32h7_gpio_binding_t fixture = {
    .policy = &fixture_policy,
    .pin = TEST_PIN,
    .allowed_pulls = (1U << RMEC_GPIO_NO_PULL) | (1U << RMEC_GPIO_PULL_UP) | (1U << RMEC_GPIO_PULL_DOWN),
    .safe_pull = RMEC_GPIO_PULL_DOWN,
};
static const rmec_gpio_config_t input = {.direction = RMEC_GPIO_INPUT};
static const rmec_gpio_config_t output = {
    .direction = RMEC_GPIO_OUTPUT,
    .pull = RMEC_GPIO_PULL_UP,
    .output_type = RMEC_GPIO_PUSH_PULL,
    .initial_high = true,
};

static rmec_gpio_t make_pin(const stm32h7_gpio_binding_t *binding)
{
    return (rmec_gpio_t){.backend = &stm32h7_gpio_backend, .binding = binding};
}

static void check_no_io(void)
{
    CHECK(init_calls == 0U && clock_calls == 0U && reads == 0U && writes == 0U);
}

static void lifecycle(void)
{
    rmec_gpio_t pin = make_pin(&fixture);
    bool high = true;
    CHECK(rmec_gpio_read(&pin, &high) == RMEC_ERROR_NOT_INITIALIZED && high);
    CHECK(rmec_gpio_write(&pin, true) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_gpio_deinit(&pin) == RMEC_ERROR_NOT_INITIALIZED);
    check_no_io();

    rmec_gpio_config_t config = input;
    config.output_type = (rmec_gpio_output_type_t)99;
    config.initial_high = true;
    CHECK(rmec_gpio_init(&pin, &config) == RMEC_OK);
    CHECK(rmec_gpio_init(&pin, &input) == RMEC_ERROR_BUSY);
    mock_gpioa.IDR = TEST_MASK;
    CHECK(rmec_gpio_read(&pin, &high) == RMEC_OK && high);
    mock_gpioa.IDR = NEIGHBOUR;
    CHECK(rmec_gpio_read(&pin, &high) == RMEC_OK && !high);
    CHECK(rmec_gpio_write(&pin, true) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(init_calls == 1U && clock_calls == 1U && writes == 0U);
    CHECK(rmec_gpio_deinit(&pin) == RMEC_OK);
    CHECK(mock_gpioa.PUPDR == (GPIO_PULLDOWN << (2U * TEST_PIN)));
    CHECK(rmec_gpio_deinit(&pin) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_gpio_read(&pin, &high) == RMEC_ERROR_NOT_INITIALIZED && !high);
    CHECK(rmec_gpio_write(&pin, false) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_gpio_init(&pin, &input) == RMEC_OK);
}

static void output_levels(void)
{
    const unsigned int shift = 2U * TEST_PIN;
    const GPIO_TypeDef before = {
        .MODER = 2U << 18U, .PUPDR = 1U << 18U, .OTYPER = NEIGHBOUR,
        .OSPEEDR = (3U << shift) | (1U << 18U), .ODR = NEIGHBOUR,
        .AFR = {0U, 7U << 4U},
    };
    mock_gpioa = before;
    rmec_gpio_t pin = make_pin(&fixture);
    CHECK(rmec_gpio_init(&pin, &output) == RMEC_OK);
    CHECK(last_write != 0U && last_write < last_init && latch_at_init == (NEIGHBOUR | TEST_MASK));
    CHECK(mock_gpioa.MODER == (before.MODER | (1U << shift)));
    CHECK(mock_gpioa.PUPDR == (before.PUPDR | (GPIO_PULLUP << shift)));
    CHECK(mock_gpioa.OSPEEDR == (before.OSPEEDR & ~(3U << shift)));
    CHECK(mock_gpioa.OTYPER == before.OTYPER);
    CHECK(rmec_gpio_write(&pin, false) == RMEC_OK && mock_gpioa.ODR == NEIGHBOUR);
    CHECK(rmec_gpio_write(&pin, true) == RMEC_OK && mock_gpioa.ODR == (NEIGHBOUR | TEST_MASK));
    bool high = true;
    CHECK(rmec_gpio_read(&pin, &high) == RMEC_OK && !high);
    mock_gpioa.IDR = TEST_MASK;
    CHECK(rmec_gpio_read(&pin, &high) == RMEC_OK && high);
    CHECK(rmec_gpio_deinit(&pin) == RMEC_OK);
    CHECK(mock_gpioa.MODER == before.MODER && clock_a && clock_calls == 1U);
    CHECK(mock_gpioa.AFR[1] == before.AFR[1]);
    CHECK(mock_gpioa.PUPDR == (before.PUPDR | (GPIO_PULLDOWN << shift)));
    CHECK(mock_gpioa.OTYPER == before.OTYPER && (mock_gpioa.ODR & NEIGHBOUR) != 0U);

    rmec_gpio_config_t open_drain = output;
    open_drain.output_type = RMEC_GPIO_OPEN_DRAIN;
    open_drain.initial_high = false;
    CHECK(rmec_gpio_init(&pin, &open_drain) == RMEC_OK);
    CHECK(last_write < last_init && latch_at_init == NEIGHBOUR);
    CHECK(mock_gpioa.OTYPER == (NEIGHBOUR | TEST_MASK));
    CHECK(rmec_gpio_write(&pin, true) == RMEC_OK && (mock_gpioa.ODR & TEST_MASK) != 0U);
    mock_gpioa.IDR = 0U;
    CHECK(rmec_gpio_read(&pin, &high) == RMEC_OK && !high);
}

static void validation(void)
{
    stm32h7_gpio_port_policy_t policy = fixture_policy;
    stm32h7_gpio_binding_t binding = fixture;
    binding.policy = &policy;
    rmec_gpio_t pin = make_pin(&binding);
    bool high = true;
    CHECK(rmec_gpio_init(NULL, &input) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_gpio_init(&pin, NULL) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_gpio_read(NULL, &high) == RMEC_ERROR_INVALID_PARAM && high);
    CHECK(rmec_gpio_read(&pin, NULL) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_gpio_write(NULL, true) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_gpio_deinit(NULL) == RMEC_ERROR_INVALID_PARAM);
    rmec_gpio_t invalid = {0};
    CHECK(rmec_gpio_init(&invalid, &input) == RMEC_ERROR_INVALID_PARAM);

    rmec_gpio_config_t config = input;
    config.direction = (rmec_gpio_direction_t)2;
    CHECK(rmec_gpio_init(&pin, &config) == RMEC_ERROR_INVALID_PARAM);
    config = input;
    config.pull = (rmec_gpio_pull_t)3;
    CHECK(rmec_gpio_init(&pin, &config) == RMEC_ERROR_INVALID_PARAM);
    config = output;
    config.output_type = (rmec_gpio_output_type_t)2;
    CHECK(rmec_gpio_init(&pin, &config) == RMEC_ERROR_INVALID_PARAM);

    policy.port = (stm32h7_gpio_port_t)99;
    CHECK(rmec_gpio_init(&pin, &input) == RMEC_ERROR_INVALID_PARAM);
    policy.port = fixture_policy.port;
    binding.pin = 16U;
    CHECK(rmec_gpio_init(&pin, &input) == RMEC_ERROR_INVALID_PARAM);
    binding.pin = 7U;
    CHECK(rmec_gpio_init(&pin, &input) == RMEC_ERROR_NOT_SUPPORTED);
    binding.policy = NULL;
    CHECK(rmec_gpio_init(&pin, &input) == RMEC_ERROR_INVALID_PARAM);
    check_no_io();
    CHECK(rmec_gpio_read(&pin, &high) == RMEC_ERROR_NOT_INITIALIZED && high);
}

static void restore_failure(void)
{
    rmec_gpio_t pin = make_pin(&fixture);
    locked = TEST_MASK;
    mock_gpioa.PUPDR = GPIO_PULLDOWN << (2U * TEST_PIN);
    CHECK(rmec_gpio_init(&pin, &output) == RMEC_ERROR_HARDWARE);
    CHECK(init_calls == 2U);
    bool high = true;
    CHECK(rmec_gpio_read(&pin, &high) == RMEC_ERROR_NOT_INITIALIZED && high);

    locked = 0U;
    CHECK(rmec_gpio_init(&pin, &output) == RMEC_OK);
    locked = TEST_MASK;
    CHECK(rmec_gpio_deinit(&pin) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_gpio_init(&pin, &input) == RMEC_ERROR_BUSY);
    CHECK(rmec_gpio_deinit(&pin) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_gpio_write(&pin, false) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_gpio_read(&pin, &high) == RMEC_ERROR_HARDWARE && high);

    rmec_gpio_t failed_setup = make_pin(&fixture);
    mock_gpioa.PUPDR = 0U;
    CHECK(rmec_gpio_init(&failed_setup, &output) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_gpio_init(&failed_setup, &output) == RMEC_ERROR_BUSY);
    CHECK(rmec_gpio_read(&failed_setup, &high) == RMEC_ERROR_HARDWARE && high);
    CHECK(init_calls == 6U && reads == 0U && writes == 3U);
}

static void context(void)
{
    rmec_gpio_t pin = make_pin(&fixture);
    ipsr = 15U;
    CHECK(rmec_gpio_init(&pin, &output) == RMEC_ERROR_NOT_SUPPORTED);
    check_no_io();
    ipsr = 0U;
    CHECK(rmec_gpio_init(&pin, &output) == RMEC_OK);
    ipsr = 15U;
    bool high = false;
    CHECK(rmec_gpio_read(&pin, &high) == RMEC_ERROR_NOT_SUPPORTED && !high);
    CHECK(rmec_gpio_write(&pin, false) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(rmec_gpio_deinit(&pin) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(rmec_gpio_init(&pin, &output) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(init_calls == 1U && writes == 1U && reads == 0U);
    ipsr = 0U;
    CHECK(rmec_gpio_deinit(&pin) == RMEC_OK);
}

static void ownership(void)
{
    CHECK(rmec_board_uart_console == &dmmc02_uart1);
    const stm32h7_uart_binding_t *uart = rmec_board_uart_console->binding;
    CHECK(uart->instance == USART1 && uart->port == GPIOA && uart->alternate == 7U);
    CHECK(uart->tx_pin == (1U << 9U) && uart->rx_pin == (1U << 10U));
    CHECK(dmmc02_gpioa_policy.port == STM32H7_GPIO_PORT_A);
    CHECK(dmmc02_gpioc_policy.port == STM32H7_GPIO_PORT_C);
    CHECK(dmmc02_gpioa_policy.input_mask == (1U << 15U) && dmmc02_gpioa_policy.output_mask == 0U);
    CHECK(dmmc02_gpioa_policy.reserved_mask == (uart->tx_pin | uart->rx_pin | (3U << 13U)));
    CHECK((dmmc02_gpioa_policy.reserved_mask & dmmc02_gpioa_policy.input_mask) == 0U);
    CHECK(dmmc02_gpioc_policy.reserved_mask == (7U << 13U));

    stm32h7_gpio_binding_t binding = fixture;
    binding.policy = &dmmc02_gpioa_policy;
    rmec_gpio_t pin = make_pin(&binding);
    const uint8_t reserved[] = {9U, 10U, 13U, 14U};
    for (size_t i = 0U; i < sizeof(reserved); ++i) {
        binding.pin = reserved[i];
        CHECK(rmec_gpio_init(&pin, &input) == RMEC_ERROR_BUSY);
        CHECK(rmec_gpio_init(&pin, &output) == RMEC_ERROR_BUSY);
    }
    binding.pin = 15U;
    CHECK(rmec_gpio_init(&pin, &output) == RMEC_ERROR_NOT_SUPPORTED);
    binding.policy = &dmmc02_gpioc_policy;
    for (uint8_t power_pin = 13U; power_pin <= 15U; ++power_pin) {
        binding.pin = power_pin;
        CHECK(rmec_gpio_init(&pin, &input) == RMEC_ERROR_BUSY);
    }
    check_no_io();

    mock_gpioa.MODER = (2U << 18U) | (2U << 20U) | (3U << 30U);
    mock_gpioa.PUPDR = (1U << 20U) | (2U << 30U);
    mock_gpioa.AFR[1] = (7U << 4U) | (7U << 8U);
    CHECK(rmec_board_init(&dmmc02_board) == RMEC_OK);
    CHECK(rmec_board_init(&dmmc02_board) == RMEC_OK);
    CHECK(init_calls == 1U && clock_calls == 1U && writes == 0U && !clock_c);
    CHECK(mock_gpioa.MODER == ((2U << 18U) | (2U << 20U)));
    CHECK(mock_gpioa.PUPDR == (1U << 20U) && mock_gpioa.AFR[1] == ((7U << 4U) | (7U << 8U)));
    bool high = false;
    mock_gpioa.IDR = 1U << 15U;
    CHECK(rmec_board_read_user_key(&dmmc02_board, &high) == RMEC_OK && high);
    mock_gpioa.IDR = 0U;
    CHECK(rmec_board_read_user_key(&dmmc02_board, &high) == RMEC_OK && !high);
}

int main(int argc, char **argv)
{
    const struct {
        const char *name;
        void (*run)(void);
    } suites[] = {
        {"lifecycle", lifecycle}, {"output", output_levels}, {"validation", validation},
        {"restore", restore_failure}, {"context", context}, {"ownership", ownership},
    };
    CHECK(argc == 2);
    for (size_t i = 0U; i < sizeof(suites) / sizeof(suites[0]); ++i) {
        if (strcmp(argv[1], suites[i].name) == 0) {
            suites[i].run();
            return EXIT_SUCCESS;
        }
    }
    fprintf(stderr, "Unknown GPIO test: %s\n", argv[1]);
    return EXIT_FAILURE;
}
