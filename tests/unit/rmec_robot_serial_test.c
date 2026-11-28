#include "robot_ports.h"
#include "robot_serial.h"
#include <stdio.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } } while (0)
extern const rmec_robot_ports_t rmec_board_robot_ports;
const rmec_can_port_t rmec_robot_can = {0};
USART_TypeDef mock_uart[4];
GPIO_TypeDef mock_gpio[4];
unsigned int mock_clocks;
static unsigned int enabled_irqs;
static uint32_t tick;
extern volatile uint32_t rmec_referee_rx_dropped, rmec_referee_rx_high_water, rmec_referee_rx_gaps;

#ifdef RMEC_CAN_BENCH_BOARD_C
const rmec_time_source_t board_c_platform_time = {.now_ms = HAL_GetTick};
void USART6_IRQHandler(void);
void USART3_IRQHandler(void);
uint32_t HAL_RCC_GetPCLK1Freq(void) { return 42000000U; }
uint32_t HAL_RCC_GetPCLK2Freq(void) { return 84000000U; }
#else
const rmec_time_source_t dmmc02_platform_time = {.now_ms = HAL_GetTick};
void USART1_IRQHandler(void);
void UART5_IRQHandler(void);
uint32_t HAL_RCC_GetPCLK1Freq(void) { return 64000000U; }
uint32_t HAL_RCC_GetPCLK2Freq(void) { return 64000000U; }
#endif
uint32_t HAL_GetTick(void) { return tick; }
void HAL_GPIO_Init(GPIO_TypeDef *gpio, const GPIO_InitTypeDef *settings)
{
    gpio->pin = settings->Pin;
    gpio->alternate = settings->Alternate;
}
void HAL_NVIC_SetPriority(IRQn_Type irq, uint32_t priority, uint32_t subpriority)
{
    (void)irq;
    (void)priority;
    (void)subpriority;
}
void HAL_NVIC_EnableIRQ(IRQn_Type irq) { enabled_irqs |= 1U << irq; }

static void dbus_irq(uint32_t status, uint8_t byte)
{
#ifdef RMEC_CAN_BENCH_BOARD_C
    USART3->SR = status;
    USART3->DR = byte;
    USART3_IRQHandler();
#else
    UART5->ISR = status;
    UART5->RDR = byte;
    UART5_IRQHandler();
#endif
}

static void referee_irq(uint32_t status, uint8_t byte)
{
#ifdef RMEC_CAN_BENCH_BOARD_C
    USART6->SR = status;
    USART6->DR = byte;
    USART6_IRQHandler();
#else
    USART1->ISR = status;
    USART1->RDR = byte;
    USART1_IRQHandler();
#endif
}

static void referee_frame(const uint8_t *bytes, size_t size)
{
    for (size_t i = 0; i < size; ++i) { referee_irq(USART_SR_RXNE, bytes[i]); }
}

int main(void)
{
    const rmec_robot_ports_t *ports = &rmec_board_robot_ports;
    ports->start_input();
#ifdef RMEC_CAN_BENCH_BOARD_C
    const USART_TypeDef *dbus = USART3, *referee = USART6;
    CHECK(mock_clocks == 0x0fU && enabled_irqs == 3U);
    CHECK(GPIOC->pin == GPIO_PIN_11 && GPIOC->alternate == 7U);
    CHECK(GPIOG->pin == GPIO_PIN_9 && GPIOG->alternate == 8U);
    CHECK(dbus->BRR == 420U && dbus->CR2 == 0U);
    CHECK(referee->BRR == 729U);
    USART6->SR = USART_SR_RXNE;
    USART6->DR = 0xa5;
    USART6_IRQHandler();
#else
    const USART_TypeDef *dbus = UART5, *referee = USART1;
    CHECK(mock_clocks == 0xf0U && enabled_irqs == 12U);
    CHECK(GPIOD->pin == GPIO_PIN_2 && GPIOD->alternate == 8U);
    CHECK(GPIOA->pin == GPIO_PIN_10 && GPIOA->alternate == 7U);
    CHECK(dbus->BRR == 640U && dbus->CR2 == (2U << 12));
    CHECK(referee->BRR == EXPECTED_REFEREE_BRR);
    USART1->ISR = USART_ISR_RXNE_RXFNE;
    USART1->RDR = 0xa5;
    USART1_IRQHandler();
#endif
    CHECK(dbus->CR3 == USART_CR3_EIE && referee->CR3 == USART_CR3_EIE);
    CHECK(dbus->CR1 == (USART_CR1_UE | USART_CR1_RE | USART_CR1_RXNEIE | USART_CR1_IDLEIE |
                        USART_CR1_PCE | USART_CR1_PEIE | USART_CR1_M));
    CHECK(referee->CR1 == (USART_CR1_UE | USART_CR1_RE | USART_CR1_RXNEIE) && referee->CR2 == 0U);
    uint8_t byte;
    bool gap;
    uint32_t stamp = 1;
    CHECK(ports->referee_read(&byte, &stamp, &gap) && byte == 0xa5 && stamp == 0 && !gap);
    uint8_t frame[18];
    dbus_irq(USART_SR_IDLE, 0);
    for (uint8_t i = 0; i < sizeof frame; ++i) {
        dbus_irq(USART_SR_RXNE, (uint8_t)(0x40U + i));
    }
    tick = 1;
    dbus_irq(USART_SR_IDLE, 0);
    CHECK(ports->dbus_read(frame, &stamp) && stamp == 0);
    for (uint8_t i = 0; i < sizeof frame; ++i) {
        CHECK(frame[i] == 0x40U + i);
    }

    static const uint8_t status[] = {0xa5,13,0,1,0x8d,1,2,0,0,0,0,0,0,0,0,0,0,80,0,2,0x75,0xfa};
    static const uint8_t power[] = {0xa5,16,0,1,0xd7,2,2,0,0,0,0,0,0,0xb4,0x42,10,0,0,0,0,0,0,0,0x8a,0xdc};
    static const uint8_t remote[18] = {0,0xa4,0x34,0,1,0x58};
    rmec_robot_control_t robot;
    rmec_robot_input_stats_t stats = {0};
    CHECK(rmec_robot_init(&robot, &rmec_robot_bench_config));
    tick = UINT32_MAX - 20U;
    referee_frame(status, sizeof status);
    referee_frame(power, sizeof power);
    for (size_t i = 0; i < sizeof remote; ++i) { dbus_irq(USART_SR_RXNE, remote[i]); }
    tick = 2;
    dbus_irq(USART_SR_IDLE, 0);
    rmec_robot_read_input(&robot, ports, false, &stats);
    CHECK(robot.remote.last_ms == UINT32_MAX - 20U && robot.topic.sequence == 1);
    CHECK(robot.referee_status.last_ms == UINT32_MAX - 20U && robot.referee_power.last_ms == UINT32_MAX - 20U);
    CHECK(stats.max_age_ms == 23 && robot.referee.limit_w == 80 && robot.referee.buffer_j == 10);
    referee_frame(status, sizeof status - 1);
    rmec_robot_read_input(&robot, ports, false, &stats);
    CHECK(robot.referee.used > 0 && robot.referee_status.last_ms == UINT32_MAX - 20U);
    referee_irq(USART_SR_ORE | USART_SR_RXNE, 0x00);
    referee_irq(USART_SR_RXNE, status[sizeof status - 1]);
    rmec_robot_read_input(&robot, ports, false, &stats);
    CHECK(robot.referee.used == 0 && robot.referee_status.state == RMEC_LINK_OFFLINE);
    CHECK(robot.referee_power.state == RMEC_LINK_OFFLINE && rmec_referee_rx_gaps == 1 && stats.stream_gaps == 1);
    referee_frame(status, sizeof status);
    referee_frame(power, sizeof power);
    tick += 500;
    dbus_irq(USART_SR_RXNE | USART_SR_FE, 0);
    dbus_irq(USART_SR_IDLE, 0);
    rmec_robot_read_input(&robot, ports, false, &stats);
    CHECK(stats.stale_bytes == sizeof status + sizeof power && stats.max_age_ms == 500);
    CHECK(robot.referee_status.state == RMEC_LINK_OFFLINE && robot.topic.sequence == 1);
    tick++;
    referee_frame(status, sizeof status - 1);
    referee_irq(USART_SR_RXNE, 0);
    referee_frame(power, sizeof power);
    rmec_robot_read_input(&robot, ports, false, &stats);
    CHECK(robot.referee_status.state == RMEC_LINK_OFFLINE && robot.referee_status.last_ms == UINT32_MAX - 20U);
    CHECK(robot.referee_power.state == RMEC_LINK_ONLINE && robot.referee_power.last_ms == tick);
    for (unsigned int i = 0; i < 512; ++i) { referee_irq(USART_SR_RXNE, 0); }
    referee_frame(status, sizeof status);
    rmec_robot_read_input(&robot, ports, false, &stats);
    CHECK(rmec_referee_rx_high_water == 511 && rmec_referee_rx_dropped == 513 && rmec_referee_rx_gaps == 2);
    CHECK(robot.referee_status.state == RMEC_LINK_ONLINE && robot.referee_power.state == RMEC_LINK_OFFLINE);
    for (unsigned int i = 0; i < 400; ++i) { referee_irq(USART_SR_RXNE, 0); }
    referee_frame(power, sizeof power);
    rmec_robot_read_input(&robot, ports, false, &stats);
    CHECK(stats.drain_limit_hits == 1 && robot.referee_power.state == RMEC_LINK_OFFLINE);
    rmec_robot_read_input(&robot, ports, false, &stats);
    CHECK(robot.referee_power.state == RMEC_LINK_ONLINE && robot.referee_power.last_ms == tick);
    return 0;
}
