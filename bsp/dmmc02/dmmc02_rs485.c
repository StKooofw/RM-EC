#include "rmec_rs485.h"
#include "stm32h7_rs485.h"
#include "stm32h7xx_hal.h"

static void dmmc02_rs485_pins(bool active, bool tx)
{
#if defined(STM32H723xx)
    /* HAL updates GPIOD pin fields with read-modify-write. UART5 uses PD2. */
    const uint32_t old_mask = __get_PRIMASK();
    __disable_irq();
#endif
    __HAL_RCC_GPIOD_CLK_ENABLE();
    /* Force DE low during receive-only operation and teardown. */
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_4, GPIO_PIN_RESET);
    GPIO_InitTypeDef pin = {.Pin = GPIO_PIN_4, .Mode = GPIO_MODE_OUTPUT_PP};
    HAL_GPIO_Init(GPIOD, &pin);
    pin.Pin = GPIO_PIN_5;
    pin.Mode = active && tx ? GPIO_MODE_AF_PP : GPIO_MODE_INPUT;
    pin.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOD, &pin);
    pin.Pin = GPIO_PIN_6;
    pin.Mode = active ? GPIO_MODE_AF_PP : GPIO_MODE_INPUT;
    HAL_GPIO_Init(GPIOD, &pin);
    if (active && tx) {
        pin.Pin = GPIO_PIN_4;
        HAL_GPIO_Init(GPIOD, &pin); /* Connect hardware DE after TX and RX. */
    }
#if defined(STM32H723xx)
    __set_PRIMASK(old_mask);
#endif
}

static rmec_rs485_de_t sample_de(void)
{
    return HAL_GPIO_ReadPin(GPIOD, GPIO_PIN_4) == GPIO_PIN_SET
        ? RMEC_RS485_DE_HIGH : RMEC_RS485_DE_LOW;
}

static bool pins_active(bool tx)
{
    if (!(RCC->AHB4ENR & RCC_AHB4ENR_GPIODEN)) { return false; }
    /* PD4/5/6 are adjacent. In RX-only mode PD5 is input and PD4 drives low. */
    const uint32_t modes = (GPIOD->MODER >> 8U) & 0x3fU;
    const uint32_t af = (GPIOD->AFR[0] >> 16U) & 0xfffU;
    if (GPIOD->OTYPER & GPIO_PIN_4) { return false; }
    if (tx) {
        return modes == 0x2aU && af == 0x111U * GPIO_AF7_USART2 &&
               !(GPIOD->OTYPER & GPIO_PIN_5);
    }
    return modes == 0x21U && (af >> 8U) == GPIO_AF7_USART2 && !(GPIOD->ODR & GPIO_PIN_4);
}

static bool pins_isolated(void)
{
    const uint32_t pin_modes = (GPIOD->MODER >> (4U * 2U)) & 0x3fU;
    return pin_modes == 1U && (GPIOD->OTYPER & GPIO_PIN_4) == 0U &&
           (GPIOD->ODR & GPIO_PIN_4) == 0U && sample_de() == RMEC_RS485_DE_LOW;
}

static const stm32h7_rs485_pins_t p4_pins = {
    .pins = dmmc02_rs485_pins,
    .sample_de = sample_de,
    .pins_active = pins_active,
    .pins_isolated = pins_isolated,
};

static rmec_status_t v1_start(bool enable_tx)
{
    return stm32h7_rs485_v1_start(&p4_pins, enable_tx);
}

const rmec_rs485_port_t dmmc02_rs485 = {
    .start = v1_start,
    .receive = stm32h7_rs485_v1_receive,
    .send = stm32h7_rs485_v1_send,
    .stop = stm32h7_rs485_v1_stop,
};

static const rmec_rs485_binding_t p4 = {
    .ops = &stm32h7_rs485_usart2_backend,
    .hardware = &p4_pins,
    .abort_window_ms = 2U,
};

rmec_status_t dmmc02_rs485_p4_init(rmec_rs485_async_t *port)
{
    return rmec_rs485_async_init(port, &p4);
}
