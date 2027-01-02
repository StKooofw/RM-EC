#include "rmec_can.h"
#include "stm32h7xx_hal.h"

rmec_status_t stm32h7_fdcan1_start(GPIO_TypeDef *gpio, uint32_t pins, uint32_t af, bool silent,
                                 uint16_t id, uint16_t mask);
rmec_status_t stm32h7_fdcan1_receive(rmec_can_frame_t *frame);
rmec_status_t stm32h7_fdcan1_send(const rmec_can_frame_t *frame);
void stm32h7_fdcan1_cancel(void);

#ifdef RMEC_CAN_INSTANCE_ENABLED
#include "dmmc02_can.h"
#include "stm32h7_can_backend.h"

static rmec_can_claim_t can1_claim;
static const char legacy_owner;
static stm32h7_fdcan1_context_t can1 = {.gpio = GPIOD, .af = 9U};

const rmec_can_binding_t rmec_dmmc02_can1_binding = {
    .claim = &can1_claim, .backend = &stm32h7_fdcan1_backend, .context = &can1,
};

const rmec_can_binding_t *const rmec_board_can1 = &rmec_dmmc02_can1_binding;

static bool legacy_claim(void)
{
    return rmec_can_claim_acquire(&can1_claim, &legacy_owner) || rmec_can_claim_owned(&can1_claim, &legacy_owner);
}
#endif

#ifndef RMEC_DM_LISTEN
static rmec_status_t start(bool silent)
{
#ifdef RMEC_CAN_INSTANCE_ENABLED
    if (!legacy_claim()) { return RMEC_ERROR_BUSY; }
#endif
    __HAL_RCC_GPIOD_CLK_ENABLE();
    return stm32h7_fdcan1_start(GPIOD, GPIO_PIN_0 | GPIO_PIN_1, 9U, silent, 0x200, 0x7f0);
}
#else
static rmec_status_t start_listen(uint16_t id)
{
    if (id > 0x7ffU) { return RMEC_ERROR_INVALID_PARAM; }
#ifdef RMEC_CAN_INSTANCE_ENABLED
    if (!legacy_claim()) { return RMEC_ERROR_BUSY; }
#endif
    __HAL_RCC_GPIOD_CLK_ENABLE();
    return stm32h7_fdcan1_start(GPIOD, GPIO_PIN_0, 9U, true, id, 0x7ff);
}
#endif

#ifdef RMEC_CAN_INSTANCE_ENABLED
static rmec_status_t legacy_receive(rmec_can_frame_t *frame)
{
    if (!rmec_can_claim_owned(&can1_claim, &legacy_owner)) { return RMEC_ERROR_BUSY; }
    return stm32h7_fdcan1_receive(frame);
}

#if !defined(RMEC_DM_LISTEN) && !defined(RMEC_CAN_CAPTURE)
static rmec_status_t legacy_send(const rmec_can_frame_t *frame)
{
    if (!rmec_can_claim_owned(&can1_claim, &legacy_owner)) { return RMEC_ERROR_BUSY; }
    return stm32h7_fdcan1_send(frame);
}

static void legacy_cancel(void)
{
    if (rmec_can_claim_owned(&can1_claim, &legacy_owner)) { stm32h7_fdcan1_cancel(); }
}
#endif
#else
#define legacy_receive stm32h7_fdcan1_receive
#define legacy_send stm32h7_fdcan1_send
#define legacy_cancel stm32h7_fdcan1_cancel
#endif

#ifdef RMEC_WHEELED_ROBOT
#define CAN_PORT rmec_robot_can
#else
#define CAN_PORT rmec_bench_can
#endif
const rmec_can_port_t CAN_PORT = {
#ifdef RMEC_DM_LISTEN
    .start_listen = start_listen, .receive = legacy_receive,
#else
    .start = start, .receive = legacy_receive, .send = legacy_send, .cancel_tx = legacy_cancel,
#endif
};
