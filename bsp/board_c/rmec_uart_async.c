#include "rmec_uart_async.h"
#include "rmec_uart_inputs.h"
#include "stm32f407_uart_async.h"

/* RoboMaster Development-Board-C-Examples at
 * 59d12b1adcd321dbf1f9e9166aef5eb95ab657bf, 20.standard_robot/Src/usart.c
 * lines 55-88, 150-251: USARTs, pins, AF, baud, parity, stop bits and vectors.
 * Retain the RM-EC RX word lengths, pulls and IRQ priority from robot_inputs.c,
 * using RXNE instead of the example's DMA. Clock rates follow firmware/main.c. */
static const stm32f407_uart_async_hw_t dbus_hw = {
    .usart = USART3, .gpio = GPIOC, .pin = 11, .af = 7, .irqn = USART3_IRQn,
    .gpio_enable = RCC_AHB1ENR_GPIOCEN,
    .clock_enable_reg = &RCC->APB1ENR, .clock_enable = RCC_APB1ENR_USART3EN,
    .reset_reg = &RCC->APB1RSTR, .reset = RCC_APB1RSTR_USART3RST,
    .pclk_hz = HAL_RCC_GetPCLK1Freq, .expected_pclk_hz = 42000000U,
    .baud_rate = 100000U, .parity = RMEC_UART_PARITY_EVEN, .idle = true,
};
static const stm32f407_uart_async_hw_t referee_hw = {
    .usart = USART6, .gpio = GPIOG, .pin = 9, .af = 8, .irqn = USART6_IRQn,
    .gpio_enable = RCC_AHB1ENR_GPIOGEN,
    .clock_enable_reg = &RCC->APB2ENR, .clock_enable = RCC_APB2ENR_USART6EN,
    .reset_reg = &RCC->APB2RSTR, .reset = RCC_APB2RSTR_USART6RST,
    .pclk_hz = HAL_RCC_GetPCLK2Freq, .expected_pclk_hz = 84000000U,
    .baud_rate = 115200U, .parity = RMEC_UART_PARITY_NONE, .idle = false,
};

static rmec_uart_async_claim_t usart3_claim;
static rmec_uart_async_claim_t usart6_claim;
static rmec_uart_async_rx_slot_t dbus_slots[63];
static rmec_uart_async_rx_slot_t referee_slots[511];

static const rmec_uart_async_binding_t dbus_binding = {
    .backend = &stm32f407_uart_async_backend, .hardware = &dbus_hw, .claim = &usart3_claim,
    .capabilities = {.directions = RMEC_UART_ASYNC_RX, .rx_idle = true},
};
static const rmec_uart_async_binding_t referee_binding = {
    .backend = &stm32f407_uart_async_backend, .hardware = &referee_hw, .claim = &usart6_claim,
    .capabilities = {.directions = RMEC_UART_ASYNC_RX, .rx_idle = false},
};

rmec_uart_async_t rmec_board_c_dbus_uart = {
    .binding = &dbus_binding, .rx_slots = dbus_slots,
    .rx_capacity = sizeof dbus_slots / sizeof dbus_slots[0],
};
rmec_uart_async_t rmec_board_c_referee_uart = {
    .binding = &referee_binding, .rx_slots = referee_slots,
    .rx_capacity = sizeof referee_slots / sizeof referee_slots[0],
};

extern const rmec_time_source_t board_c_platform_time;

const rmec_uart_inputs_t rmec_board_uart_inputs = {
    .time = &board_c_platform_time,
    .dbus = &rmec_board_c_dbus_uart,
    .referee = &rmec_board_c_referee_uart,
    .dbus_profile = {
        .baud_rate = 100000U, .directions = RMEC_UART_ASYNC_RX,
        .data_bits = 8U, .parity = RMEC_UART_PARITY_EVEN,
        .rx_idle = true, .stop_bits = 1U,
    },
    .referee_profile = {
        .baud_rate = 115200U, .directions = RMEC_UART_ASYNC_RX,
        .data_bits = 8U, .parity = RMEC_UART_PARITY_NONE, .stop_bits = 1U,
    },
};

void rmec_board_c_dbus_uart_irq(void)
{
    stm32f407_uart_async_irq(&rmec_board_c_dbus_uart);
}

void rmec_board_c_referee_uart_irq(void)
{
    stm32f407_uart_async_irq(&rmec_board_c_referee_uart);
}
