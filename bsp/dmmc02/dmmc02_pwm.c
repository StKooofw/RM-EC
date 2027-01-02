#include "dmmc02_pwm.h"
#include "stm32h7_pwm.h"
#include "stm32h7xx_hal.h"

static stm32h7_pwm_binding_t buzzer = {
    .timer = TIM12,
    .port = GPIOB,
    .pin = GPIO_PIN_15,
    .alternate = GPIO_AF2_TIM12,
    .minimum_hz = 500U,
    .maximum_hz = 5000U,
};

rmec_pwm_t dmmc02_buzzer_pwm = {
    .backend = &stm32h7_tim12_ch2_backend,
    .binding = &buzzer,
};
rmec_pwm_t *const rmec_board_pwm_indicator = &dmmc02_buzzer_pwm;
