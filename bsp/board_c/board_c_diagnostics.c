#include "board_c_diagnostics.h"
#include "board_c_io.h"
#include "stm32f407_diagnostics.h"
#include "stm32f4xx_hal.h"

enum { IST_RESET = 6U };

void board_c_key_init(void)
{
    const rmec_gpio_config_t config = {.direction = RMEC_GPIO_INPUT, .pull = RMEC_GPIO_PULL_UP};
    (void)rmec_gpio_init(&board_c_user_key, &config);
}

bool board_c_key_is_high(void)
{
    bool high = false;
    (void)rmec_gpio_read(&board_c_user_key, &high);
    return high;
}

rmec_status_t board_c_console_write(char value)
{
    const rmec_uart_config_t config = {.baud_rate = 115200, .data_bits = 8, .stop_bits = 1, .tx_enabled = true};
    const rmec_status_t init = rmec_uart_init(&board_c_console_tx, &config);
    if (init != RMEC_OK) { return init; }
    const uint8_t byte = (uint8_t)value;
    size_t accepted;
    const rmec_status_t write = rmec_uart_write(&board_c_console_tx, &byte, 1, 0, &accepted);
    for (unsigned int i = 0; i < 100000U; ++i) {
        const rmec_status_t release = rmec_uart_deinit(&board_c_console_tx);
        if (release != RMEC_ERROR_BUSY) { return write == RMEC_OK ? release : write; }
    }
    return RMEC_ERROR_TIMEOUT;
}

void board_c_ist8310_reset(const rmec_time_source_t *time)
{
    __HAL_RCC_GPIOG_CLK_ENABLE();
    stm32f407_output(GPIOG, IST_RESET, false);
    rmec_delay_ms(time, 50U);
    stm32f407_output(GPIOG, IST_RESET, true);
    rmec_delay_ms(time, 50U);
}
