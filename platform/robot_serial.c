#include "robot_serial.h"
#include <string.h>

#ifdef RMEC_CAN_BENCH_BOARD_C
#define RX_FLAG USART_SR_RXNE
#define IDLE_FLAG USART_SR_IDLE
#define ERR_FLAGS (USART_SR_ORE | USART_SR_NE | USART_SR_FE | USART_SR_PE)
#define RX_IE USART_CR1_RXNEIE
#define WORD_9 USART_CR1_M
#else
#define RX_FLAG USART_ISR_RXNE_RXFNE
#define IDLE_FLAG USART_ISR_IDLE
#define ERR_FLAGS (USART_ISR_ORE | USART_ISR_NE | USART_ISR_FE | USART_ISR_PE)
#define RX_IE USART_CR1_RXNEIE_RXFNEIE
#define WORD_9 USART_CR1_M0
#endif

static uint8_t dbus_work[18], dbus_latest[18];
static unsigned int dbus_count;
static bool dbus_aligned;
static volatile bool dbus_ready;
static uint32_t dbus_stamp, dbus_last_byte;
enum { REFEREE_QUEUE_SIZE = 512 };
static uint8_t referee_bytes[REFEREE_QUEUE_SIZE];
static uint32_t referee_stamps[REFEREE_QUEUE_SIZE];
static volatile unsigned int referee_head, referee_tail;
static volatile bool referee_gap;
volatile uint32_t rmec_referee_rx_dropped, rmec_referee_rx_high_water, rmec_referee_rx_gaps;

static uint32_t receive(USART_TypeDef *uart, uint8_t *byte)
{
#ifdef RMEC_CAN_BENCH_BOARD_C
    uint32_t status = uart->SR;
    *byte = (uint8_t)uart->DR;
#else
    uint32_t status = uart->ISR;
    if ((status & RX_FLAG) != 0U) { *byte = (uint8_t)uart->RDR; }
    uart->ICR = status & (ERR_FLAGS | IDLE_FLAG);
#endif
    return status;
}

void rmec_platform_robot_dbus_irq(USART_TypeDef *uart)
{
    uint8_t byte = 0;
    const uint32_t status = receive(uart, &byte);
    if ((status & ERR_FLAGS) != 0U) { dbus_count = 19U; }
    if ((status & RX_FLAG) != 0U && dbus_count < 19U) {
        if (dbus_count < sizeof dbus_work) {
            dbus_work[dbus_count] = byte;
            dbus_last_byte = HAL_GetTick();
        }
        ++dbus_count;
    }
    if ((status & IDLE_FLAG) != 0U) {
        if (dbus_aligned && dbus_count == sizeof dbus_work) {
            memcpy(dbus_latest, dbus_work, sizeof dbus_latest);
            dbus_stamp = dbus_last_byte;
            dbus_ready = true;
        }
        dbus_count = 0U;
        dbus_aligned = true;
    }
}

void rmec_platform_robot_referee_irq(USART_TypeDef *uart)
{
    uint8_t byte = 0;
    const uint32_t status = receive(uart, &byte);
    const unsigned int next = (referee_head + 1U) % REFEREE_QUEUE_SIZE;
    const bool got_byte = (status & RX_FLAG) != 0U;
    if ((status & ERR_FLAGS) != 0U || (got_byte && next == referee_tail)) {
        rmec_referee_rx_dropped += (referee_head - referee_tail) % REFEREE_QUEUE_SIZE + got_byte;
        ++rmec_referee_rx_gaps;
        referee_head = referee_tail;
        referee_gap = true;
    } else if (got_byte) {
        referee_bytes[referee_head] = byte;
        referee_stamps[referee_head] = HAL_GetTick();
        referee_head = next;
        const unsigned int depth = (next - referee_tail) % REFEREE_QUEUE_SIZE;
        if (depth > rmec_referee_rx_high_water) { rmec_referee_rx_high_water = depth; }
    }
}

bool rmec_robot_dbus_read(uint8_t frame[18], uint32_t *stamp)
{
    const uint32_t previous = __get_PRIMASK();
    __disable_irq();
    const bool ready = dbus_ready;
    if (ready) {
        memcpy(frame, dbus_latest, sizeof dbus_latest);
        *stamp = dbus_stamp;
        dbus_ready = false;
    }
    __set_PRIMASK(previous);
    return ready;
}

bool rmec_robot_referee_read(uint8_t *byte, uint32_t *stamp, bool *gap)
{
    const uint32_t previous = __get_PRIMASK();
    __disable_irq();
    *gap = referee_gap;
    referee_gap = false;
    const bool ready = referee_tail != referee_head;
    if (ready) {
        *byte = referee_bytes[referee_tail];
        *stamp = referee_stamps[referee_tail];
        referee_tail = (referee_tail + 1U) % REFEREE_QUEUE_SIZE;
    }
    __set_PRIMASK(previous);
    return ready;
}

static void rx_pin(GPIO_TypeDef *gpio, uint32_t pin, uint32_t af)
{
    GPIO_InitTypeDef settings = {.Pin = pin, .Mode = GPIO_MODE_AF_PP, .Alternate = af};
    HAL_GPIO_Init(gpio, &settings);
}

void rmec_platform_robot_serial_start(const rmec_robot_serial_rx_t *dbus,
                                     const rmec_robot_serial_rx_t *referee, bool dbus_two_stop_bits)
{
    dbus->uart->CR2 = dbus_two_stop_bits ? USART_CR2_STOP_1 : 0U;
    rx_pin(dbus->gpio, dbus->pin, dbus->alternate);
    rx_pin(referee->gpio, referee->pin, referee->alternate);
    dbus->uart->BRR = (HAL_RCC_GetPCLK1Freq() + dbus->baud / 2U) / dbus->baud;
    referee->uart->BRR = (HAL_RCC_GetPCLK2Freq() + referee->baud / 2U) / referee->baud;
    dbus->uart->CR3 = USART_CR3_EIE;
    referee->uart->CR3 = USART_CR3_EIE;
    referee->uart->CR1 = USART_CR1_UE | USART_CR1_RE | RX_IE;
    dbus->uart->CR1 = USART_CR1_UE | USART_CR1_RE | RX_IE | USART_CR1_IDLEIE |
                    USART_CR1_PCE | USART_CR1_PEIE | WORD_9;
    HAL_NVIC_SetPriority(dbus->irq, 5U, 0U);
    HAL_NVIC_SetPriority(referee->irq, 5U, 0U);
    HAL_NVIC_EnableIRQ(dbus->irq);
    HAL_NVIC_EnableIRQ(referee->irq);
}
