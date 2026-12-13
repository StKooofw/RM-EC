#include "dmmc02_gpio.h"

#ifdef RMEC_DMMC02_GPIO_V1
#include "dmmc02_gpio_v1.h"

enum {
    USER_KEY_PIN = 15,
    USER_KEY_MASK = 1U << USER_KEY_PIN,
    UART_TX_MASK = 1U << 9,
    UART_RX_MASK = 1U << 10,
    SWD_MASK = (1U << 13) | (1U << 14),
    POWER_CONTROL_MASK = (1U << 13) | (1U << 14) | (1U << 15),
#ifdef RMEC_DMMC02_SPI_DIAGNOSTIC
    SPI2_PORT_C_RESERVED = 0xfU,
#else
    SPI2_PORT_C_RESERVED = 0U,
#endif
};

_Static_assert((UART_TX_MASK & UART_RX_MASK) == 0U, "USART1 pad collision");
_Static_assert(((UART_TX_MASK | UART_RX_MASK) & SWD_MASK) == 0U, "USART1/SWD pad collision");
_Static_assert((USER_KEY_MASK & (UART_TX_MASK | UART_RX_MASK | SWD_MASK)) == 0U,
               "PA15 owner collision");

const stm32h7_gpio_port_policy_t dmmc02_gpioa_policy = {
    .port = STM32H7_GPIO_PORT_A,
    .input_mask = USER_KEY_MASK,
    .reserved_mask = UART_TX_MASK | UART_RX_MASK | SWD_MASK,
};

const stm32h7_gpio_port_policy_t dmmc02_gpioc_policy = {
    .port = STM32H7_GPIO_PORT_C,
    .reserved_mask = POWER_CONTROL_MASK | SPI2_PORT_C_RESERVED,
};

static const stm32h7_gpio_binding_t user_key_binding = {
    .policy = &dmmc02_gpioa_policy,
    .pin = USER_KEY_PIN,
    .allowed_pulls = 1U << RMEC_GPIO_NO_PULL,
    .safe_pull = RMEC_GPIO_NO_PULL,
};

static rmec_gpio_t user_key = {
    .backend = &stm32h7_gpio_backend,
    .binding = &user_key_binding,
};

static rmec_status_t user_key_init(void)
{
    const rmec_gpio_config_t config = {
        .direction = RMEC_GPIO_INPUT,
        .pull = RMEC_GPIO_NO_PULL,
    };
    const rmec_status_t status = rmec_gpio_init(&user_key, &config);
    /* Preserve Board init success on repeat calls without reconfiguring PA15. */
    if (status == RMEC_ERROR_BUSY && user_key.state == RMEC_GPIO_READY_INPUT) {
        return RMEC_OK;
    }
    return status;
}

rmec_status_t rmec_gpio_read_user_key(bool *high)
{
    return rmec_gpio_read(&user_key, high);
}

static bool user_key_is_high(void)
{
    bool high = false;
    (void)rmec_gpio_read_user_key(&high);
    return high;
}
#else
#include "dmmc02_platform.h"
#endif

static const rmec_board_info_t dmmc02_info = {
    .name = "DM-MC02",
    .revision = "UNKNOWN",
    .mcu = "STM32H723VGT6",
    .debug_transport = "SWD",
    .flash_size_bytes = 1024U * 1024U,
};

const rmec_board_t dmmc02_board = {
    .info = &dmmc02_info,
#ifdef RMEC_DMMC02_GPIO_V1
    .init = user_key_init,
    .read_user_key = user_key_is_high,
#else
    .init = dmmc02_platform_key_init,
    .read_user_key = dmmc02_platform_key_is_high,
#endif
};
