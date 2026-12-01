#include "board_c_io.h"
#include "stm32f407_board_io.h"

static const stm32f407_io_pin_t key = {GPIOA, 1U << 0};
static const stm32f407_io_pin_t tx = {GPIOG, 1U << 14};
static stm32f407_tim5_pwm_binding_t blue = {{GPIOH, 1U << 10}, 0U};
static stm32f407_tim5_pwm_binding_t green = {{GPIOH, 1U << 11}, 1U};
static stm32f407_tim5_pwm_binding_t red = {{GPIOH, 1U << 12}, 2U};
rmec_gpio_t board_c_user_key = {.backend = &stm32f407_key_backend, .binding = &key};
rmec_uart_t board_c_console_tx = {.backend = &stm32f407_usart6_tx_backend, .binding = &tx};
rmec_pwm_t board_c_blue_led_pwm = {.backend = &stm32f407_tim5_pwm_backend, .binding = &blue};
rmec_pwm_t board_c_green_led_pwm = {.backend = &stm32f407_tim5_pwm_backend, .binding = &green};
rmec_pwm_t board_c_red_led_pwm = {.backend = &stm32f407_tim5_pwm_backend, .binding = &red};
