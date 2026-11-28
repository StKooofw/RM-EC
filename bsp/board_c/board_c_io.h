#ifndef BOARD_C_IO_H
#define BOARD_C_IO_H
#include "rmec_gpio.h"
#include "rmec_pwm.h"
#include "rmec_uart.h"

extern rmec_gpio_t board_c_user_key;
extern rmec_uart_t board_c_console_tx;
extern rmec_pwm_t board_c_blue_led_pwm;
#endif
