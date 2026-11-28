#include "rmec_can.h"
#include "stm32f4xx_hal.h"

rmec_status_t stm32f407_can1_start(GPIO_TypeDef *gpio, uint32_t pins, uint32_t af, bool silent,
                                 uint16_t id, uint16_t mask);
rmec_status_t stm32f407_can1_receive(rmec_can_frame_t *frame);
rmec_status_t stm32f407_can1_send(const rmec_can_frame_t *frame);
void stm32f407_can1_cancel(void);

#ifndef RMEC_DM_LISTEN
static rmec_status_t start(bool silent)
{
    __HAL_RCC_GPIOD_CLK_ENABLE();
    return stm32f407_can1_start(GPIOD, GPIO_PIN_0 | GPIO_PIN_1, 9U, silent, 0x200, 0x7f0);
}
#else
static rmec_status_t start_listen(uint16_t id)
{
    if (id > 0x7ffU) { return RMEC_ERROR_INVALID_PARAM; }
    __HAL_RCC_GPIOD_CLK_ENABLE();
    return stm32f407_can1_start(GPIOD, GPIO_PIN_0, 9U, true, id, 0x7ff);
}
#endif

#ifdef RMEC_WHEELED_ROBOT
#define CAN_PORT rmec_robot_can
#else
#define CAN_PORT rmec_bench_can
#endif
const rmec_can_port_t CAN_PORT = {
#ifdef RMEC_DM_LISTEN
    .start_listen = start_listen, .receive = stm32f407_can1_receive,
#else
    .start = start, .receive = stm32f407_can1_receive,
#ifndef RMEC_CAN_CAPTURE
    .send = stm32f407_can1_send, .cancel_tx = stm32f407_can1_cancel,
#endif
#endif
};
