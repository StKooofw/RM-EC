#include "rmec_adc.h"
#include "stm32h7xx_hal.h"
extern const rmec_adc_port_t stm32h7_adc1;

static rmec_status_t start(void)
{
    const rmec_status_t status = stm32h7_adc1.start();
    if (status != RMEC_OK) { return status; }
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    GPIO_InitTypeDef pins = {.Pin = GPIO_PIN_5, .Mode = GPIO_MODE_ANALOG, .Pull = GPIO_NOPULL};
    HAL_GPIO_Init(GPIOA, &pins);
    pins.Pin = GPIO_PIN_4;
    HAL_GPIO_Init(GPIOC, &pins);
    return RMEC_OK;
}

static rmec_status_t read(unsigned int input, uint16_t *raw)
{
    return stm32h7_adc1.read(input, raw);
}
const rmec_adc_port_t rmec_board_adc = {start, read, 12U, 2U};
