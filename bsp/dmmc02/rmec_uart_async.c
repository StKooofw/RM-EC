#include "rmec_uart_async.h"
#include "rmec_uart_inputs.h"

#include "stm32h7_uart_async.h"
#include "stm32h7xx_hal.h"

static stm32h7_uart_rx_timing_t dbus_timing, referee_timing;
static const stm32h7_uart_async_hw_t dbus_hw = {
    .uart = UART5,
    .gpio = GPIOD,
    .pin_index = 2U,
    .alternate = 8U,
    .gpio_clock_mask = RCC_AHB4ENR_GPIODEN,
    .gpio_pull = GPIO_NOPULL,
    .irq = UART5_IRQn,
    .clock_enable = &RCC->APB1LENR,
    .reset = &RCC->APB1LRSTR,
    .clock_mask = RCC_APB1LENR_UART5EN,
    .reset_mask = RCC_APB1LRSTR_UART5RST,
    .mux_mask = RCC_D2CCIP2R_USART28SEL,
    .apb_mask = RCC_D2CFGR_D2PPRE1,
    .timing = &dbus_timing,
    .clock_hz = HAL_RCC_GetPCLK1Freq,
    .baud_rate = 100000U,
    .stop_bits = 2U,
    .parity = RMEC_UART_PARITY_EVEN,
    .rx_idle = true,
};

static const stm32h7_uart_async_hw_t referee_hw = {
    .uart = USART1,
    .gpio = GPIOA,
    .pin_index = 10U,
    .alternate = 7U,
    .gpio_clock_mask = RCC_AHB4ENR_GPIOAEN,
    .gpio_pull = GPIO_NOPULL,
    .irq = USART1_IRQn,
    .clock_enable = &RCC->APB2ENR,
    .reset = &RCC->APB2RSTR,
    .clock_mask = RCC_APB2ENR_USART1EN,
    .reset_mask = RCC_APB2RSTR_USART1RST,
    .mux_mask = RCC_D2CCIP2R_USART16910SEL,
    .apb_mask = RCC_D2CFGR_D2PPRE2,
    .timing = &referee_timing,
    .clock_hz = HAL_RCC_GetPCLK2Freq,
    .baud_rate = 115200U,
    .alternate_baud_rate = 921600U,
    .stop_bits = 1U,
    .parity = RMEC_UART_PARITY_NONE,
};

static rmec_uart_async_claim_t dbus_claim;
static rmec_uart_async_claim_t referee_claim;
static const rmec_uart_async_binding_t dbus_binding = {
    .backend = &stm32h7_uart_async_backend,
    .hardware = &dbus_hw,
    .claim = &dbus_claim,
    .capabilities = {.directions = RMEC_UART_ASYNC_RX, .rx_idle = true},
};
static const rmec_uart_async_binding_t referee_binding = {
    .backend = &stm32h7_uart_async_backend,
    .hardware = &referee_hw,
    .claim = &referee_claim,
    .capabilities = {.directions = RMEC_UART_ASYNC_RX},
};

/* Usable slots match the RA-03a sizing. DBUS IDLE also consumes a slot. */
static rmec_uart_async_rx_slot_t dbus_slots[63];
static rmec_uart_async_rx_slot_t referee_slots[511];
static rmec_uart_async_t dbus = {
    .binding = &dbus_binding,
    .rx_slots = dbus_slots,
    .rx_capacity = sizeof(dbus_slots) / sizeof(dbus_slots[0]),
};
static rmec_uart_async_t referee = {
    .binding = &referee_binding,
    .rx_slots = referee_slots,
    .rx_capacity = sizeof(referee_slots) / sizeof(referee_slots[0]),
};

extern const rmec_time_source_t dmmc02_platform_time;

const rmec_uart_inputs_t rmec_board_uart_inputs = {
    .time = &dmmc02_platform_time,
    .dbus = &dbus,
    .referee = &referee,
    .dbus_profile = {
        .baud_rate = 100000U, .directions = RMEC_UART_ASYNC_RX,
        .data_bits = 8U, .parity = RMEC_UART_PARITY_EVEN,
        .rx_idle = true, .stop_bits = 2U,
    },
    .referee_profile = {
        .baud_rate = 115200U, .directions = RMEC_UART_ASYNC_RX,
        .data_bits = 8U, .parity = RMEC_UART_PARITY_NONE, .stop_bits = 1U,
    },
};

rmec_uart_async_t *dmmc02_uart_async_dbus(void) { return &dbus; }

rmec_uart_async_t *dmmc02_uart_async_referee(void) { return &referee; }

void dmmc02_uart_async_dbus_irq(void) { stm32h7_uart_async_irq(&dbus); }

void dmmc02_uart_async_referee_irq(void) { stm32h7_uart_async_irq(&referee); }
