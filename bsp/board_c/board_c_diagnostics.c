#include "board_c_diagnostics.h"
#include "board_c_io.h"

void board_c_key_init(void)
{
    (void)board_c_user_key_init();
}

bool board_c_key_is_high(void)
{
    bool high = false;
    (void)rmec_gpio_read_user_key(&high);
    return high;
}

rmec_status_t board_c_console_write(char value)
{
    const rmec_uart_config_t config = {.baud_rate = 115200, .data_bits = 8, .stop_bits = 1, .tx_enabled = true};
    const rmec_status_t init = rmec_uart_init(&board_c_console_tx, &config);
    if (init != RMEC_OK) {
        if (init == RMEC_ERROR_HARDWARE) { (void)rmec_uart_deinit(&board_c_console_tx); }
        return init;
    }
    const uint8_t byte = (uint8_t)value;
    size_t accepted;
    const rmec_status_t write = rmec_uart_write(&board_c_console_tx, &byte, 1, 0, &accepted);
    for (unsigned int i = 0; i < 100000U; ++i) {
        const rmec_status_t release = rmec_uart_deinit(&board_c_console_tx);
        if (release != RMEC_ERROR_BUSY) { return write == RMEC_OK ? release : write; }
    }
    return RMEC_ERROR_TIMEOUT;
}
