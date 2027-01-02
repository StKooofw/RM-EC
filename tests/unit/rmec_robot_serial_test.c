#include "robot_ports.h"
#include "rmec_uart_inputs.h"
#include "rmec_can_backend.h"
#include "robot_tx.h"
#include "task.h"
#include "../../robots/wheeled/assembly.h"

#include <stdio.h>
#include <string.h>

#ifdef STM32F407xx
#include "stm32f4xx_hal.h"
#define DBUS USART3
#define DBUS_GATE RCC_APB1ENR_USART3EN
#define REFEREE_GATE RCC_APB2ENR_USART6EN
#define DBUS_CLOCKS RCC->APB1ENR
#define TICK_TIMER TIM7
#define REFEREE USART6
#define DATA USART_SR_RXNE
#define IDLE USART_SR_IDLE
#define ORE USART_SR_ORE
#define FE USART_SR_FE
#define DBUS_LINE USART3_IRQn
#define REFEREE_LINE USART6_IRQn
#define DBUS_VECTOR USART3_IRQHandler
#define REFEREE_VECTOR USART6_IRQHandler
#define tick uart_board_c_mock_tick
#define IRQ_PRIORITY uart_board_c_irq_priority
#define SET_IRQ_PENDING uart_board_c_set_irq_pending
#else
#include "../../bsp/dmmc02/rmec_uart_async.h"
#include "stm32h7xx_hal.h"
#define DBUS UART5
#define DBUS_GATE RCC_APB1LENR_UART5EN
#define REFEREE_GATE RCC_APB2ENR_USART1EN
#define DBUS_CLOCKS RCC->APB1LENR
#define TICK_TIMER TIM23
#define REFEREE USART1
#define DATA USART_ISR_RXNE_RXFNE
#define IDLE USART_ISR_IDLE
#define ORE USART_ISR_ORE
#define FE USART_ISR_FE
#define DBUS_LINE UART5_IRQn
#define REFEREE_LINE USART1_IRQn
#define DBUS_VECTOR UART5_IRQHandler
#define REFEREE_VECTOR USART1_IRQHandler
#define tick uart_dmmc02_mock_tick
#define IRQ_PRIORITY uart_dmmc02_irq_priority
#define SET_IRQ_PENDING uart_dmmc02_set_irq_pending
#endif

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } } while (0)
extern uint32_t tick;
uint32_t IRQ_PRIORITY(IRQn_Type irq);
void SET_IRQ_PENDING(IRQn_Type irq);
void DBUS_VECTOR(void);
void REFEREE_VECTOR(void);

static const uint8_t status[] = {0xa5,13,0,1,0x8d,1,2,0,0,0,0,0,0,0,0,0,0,80,0,2,0x75,0xfa};
static const uint8_t power[] = {0xa5,16,0,1,0xd7,2,2,0,0,0,0,0,0,0xb4,0x42,10,0,0,0,0,0,0,0,0x8a,0xdc};
static const uint8_t remote[18] = {0,0xa4,0x34,0,1,0x58};
static const rmec_robot_ports_t *ports;
static unsigned int batches_until_gap;
static unsigned int time_reads;
static rmec_robot_control_t robot;
static rmec_robot_input_t input;
static rmec_robot_input_stats_t stats;
static TickType_t scheduler_tick;

TickType_t xTaskGetTickCount(void) { return scheduler_tick; }

static void inject(USART_TypeDef *uart, uint32_t flags, uint8_t byte)
{
#ifdef STM32F407xx
    uart->SR = flags;
    uart->DR = byte;
#else
    uart->ISR = flags | USART_ISR_REACK;
    uart->RDR = byte;
#endif
    if (uart == DBUS) { DBUS_VECTOR(); }
    else { REFEREE_VECTOR(); }
}

static uint32_t now_ms(void)
{
    ++time_reads;
    if (batches_until_gap && --batches_until_gap == 0U) { inject(REFEREE, ORE | DATA, 0); }
    return tick;
}

#ifdef STM32F407xx
const rmec_time_source_t board_c_platform_time = {.now_ms = now_ms};
void uart_board_c_enable_timebase(void);
#else
const rmec_time_source_t dmmc02_platform_time = {.now_ms = now_ms};
void uart_dmmc02_acknowledge_configured_rx(bool enable);
uint32_t uart_dmmc02_irq_pending(IRQn_Type irq);
#endif

#ifdef STM32F407xx
const rmec_can_binding_t rmec_board_c_can1_binding = {0};
#define ROBOT_CAN_BINDING rmec_board_c_can1_binding
#else
const rmec_can_binding_t rmec_dmmc02_can1_binding = {0};
#define ROBOT_CAN_BINDING rmec_dmmc02_can1_binding
#endif

bool rmec_robot_create_task(const rmec_robot_ports_t *bound, const rmec_robot_config_t *config, bool silent)
{
    ports = bound;
    return silent && bound->can == &ROBOT_CAN_BINDING && rmec_robot_init(&robot, config);
}

static void data(USART_TypeDef *uart, const uint8_t *bytes, size_t size)
{
    for (size_t i = 0; i < size; ++i) { inject(uart, DATA, bytes[i]); }
}

static void dbus_frame(const uint8_t *bytes, size_t size)
{
    data(DBUS, bytes, size);
    inject(DBUS, IDLE, 0);
}

static void consume(bool scheduler_gap)
{
    rmec_robot_read_input(&input, ports, tick, scheduler_gap, &stats);
    rmec_robot_commit_input(&robot, &input, ports, tick, false, &stats);
}

static bool motor_feedback(void)
{
    for (uint16_t id = 0x201; id <= 0x204; ++id) {
        const rmec_can_frame_t frame = {.id = id, .length = 8};
        if (!rmec_robot_motor_receive(&robot, &frame, tick)) { return false; }
    }
    return true;
}

static bool zero_output(const rmec_can_frame_t command[2])
{
    const uint8_t zero[8] = {0};
    return memcmp(command[0].data, zero, sizeof zero) == 0 &&
           memcmp(command[1].data, zero, sizeof zero) == 0;
}

static int test_profiles_and_dbus(void)
{
    CHECK(sizeof(rmec_uart_async_event_t) == 24U);
    CHECK(rmec_wheeled_robot_create_task());
    CHECK(ports->time == rmec_board_uart_inputs.time);
    CHECK(ports->dbus == rmec_board_uart_inputs.dbus && ports->referee == rmec_board_uart_inputs.referee);
    CHECK(ports->dbus_profile.baud_rate == 100000U && ports->dbus_profile.rx_idle);
    CHECK(rmec_board_uart_inputs.referee_profile.baud_rate == 115200U);
#ifdef STM32F407xx
    CHECK(ports->dbus_profile.stop_bits == 1U && ports->referee_profile.baud_rate == 115200U);
    uart_board_c_enable_timebase();
#else
    /* Check the actual assembly handoff before applying it to the UART backend. */
    CHECK(ports->referee_profile.baud_rate == EXPECTED_REFEREE_BAUD);
    CHECK(ports->referee == dmmc02_uart_async_referee());
    CHECK(ports->dbus == dmmc02_uart_async_dbus());
    CHECK(ports->dbus_profile.stop_bits == 2U);
    RCC->APB1HENR = RCC_APB1HENR_TIM23EN;
    TIM23->CR1 = TIM_CR1_CEN;
    TIM23->DIER = TIM_DIER_UIE;
    NVIC_EnableIRQ(TIM23_IRQn);
    DBUS->ISR = REFEREE->ISR = USART_ISR_REACK;
#endif
#ifdef STM32F407xx
    const uint32_t dbus_cr1 = USART_CR1_UE | USART_CR1_RE | USART_CR1_RXNEIE | USART_CR1_IDLEIE |
                             USART_CR1_PEIE | USART_CR1_PCE | USART_CR1_M;
    const uint32_t referee_cr1 = USART_CR1_UE | USART_CR1_RE | USART_CR1_RXNEIE;
    const uint32_t dbus_brr = 420U, dbus_stop = 0U, referee_brr = 729U;
#else
    DBUS->ISR = REFEREE->ISR = USART_ISR_REACK;
    const uint32_t dbus_cr1 = USART_CR1_UE | USART_CR1_RE | USART_CR1_RXNEIE_RXFNEIE | USART_CR1_IDLEIE |
                             USART_CR1_PEIE | USART_CR1_PCE | USART_CR1_M0;
    const uint32_t referee_cr1 = USART_CR1_UE | USART_CR1_RE |
        (EXPECTED_REFEREE_BAUD == 921600U ? USART_CR1_FIFOEN | USART_CR1_IDLEIE : USART_CR1_RXNEIE_RXFNEIE);
    const uint32_t dbus_brr = 640U, dbus_stop = USART_CR2_STOP_1, referee_brr = EXPECTED_REFEREE_BRR;
#endif
    rmec_robot_start_input(&input, ports, &stats);
    CHECK(stats.dbus_start == RMEC_OK && stats.referee_start == RMEC_OK);
    CHECK(NVIC_GetEnableIRQ(DBUS_LINE) && NVIC_GetEnableIRQ(REFEREE_LINE));
    CHECK(IRQ_PRIORITY(DBUS_LINE) == 5 && IRQ_PRIORITY(REFEREE_LINE) == 5);
    CHECK(DBUS->BRR == dbus_brr && DBUS->CR1 == dbus_cr1 && DBUS->CR2 == dbus_stop);
    CHECK(REFEREE->BRR == referee_brr && REFEREE->CR1 == referee_cr1 && REFEREE->CR2 == 0);
    CHECK(DBUS->CR3 == USART_CR3_EIE);
#ifdef RMEC_DMMC02_REFEREE_921600
    CHECK(REFEREE->CR3 == (USART_CR3_RXFTCFG_1 | USART_CR3_RXFTIE | USART_CR3_EIE));
#else
    CHECK(REFEREE->CR3 == USART_CR3_EIE);
#endif
#ifdef STM32F407xx
    CHECK((GPIOC->AFR[1] >> 12) == 7U && (GPIOG->AFR[1] >> 4) == 8U);
#else
    CHECK((GPIOD->AFR[0] >> 8) == 8U && (GPIOA->AFR[1] >> 8) == 7U);
#endif
    tick = 0;
    dbus_frame(remote, sizeof remote); /* Start waits for a boundary. */
    consume(false);
    CHECK(robot.topic.sequence == 0U);
    data(DBUS, remote, sizeof remote);
    tick = 1;
    inject(DBUS, IDLE, 0);
    tick = 99;
    consume(false);
    CHECK(robot.remote.last_ms == 0U && robot.topic.sequence == 1U);
    tick = 100;
    dbus_frame(remote, sizeof remote);
    tick = 200;
    consume(false);
    CHECK(robot.topic.sequence == 1U);
    uint8_t long_frame[19] = {0};
    memcpy(long_frame, remote, sizeof remote);
    dbus_frame(remote, sizeof remote - 1U);
    dbus_frame(long_frame, sizeof long_frame);
    consume(false);
    CHECK(robot.topic.sequence == 1U);
    for (size_t chunk = 0; chunk < 8U; ++chunk) {
        for (size_t i = 0; i < 32U; ++i) { inject(DBUS, DATA, 0); }
        consume(false);
        CHECK(input.dbus_used == sizeof remote + 1U && robot.topic.sequence == 1U);
    }
    dbus_frame(remote, sizeof remote);
    consume(false);
    CHECK(input.dbus_used == 0U && input.dbus_aligned && robot.topic.sequence == 1U);
    /* A missing IDLE must not let a fresh suffix revive an expired prefix. */
    tick = UINT32_MAX - 50U;
    data(DBUS, remote, 9U);
    consume(false);
    tick += RMEC_REMOTE_TIMEOUT_MS;
    dbus_frame(remote + 9U, sizeof remote - 9U);
    consume(false);
    CHECK(robot.topic.sequence == 1U && input.dbus_aligned && input.dbus_used == 0U);
    data(DBUS, remote, 9U);
    consume(false);
    tick += RMEC_REMOTE_TIMEOUT_MS;
    consume(false); /* No new IRQ or IDLE to retire the incomplete frame. */
    CHECK(!input.dbus_aligned && input.dbus_used == 0U);
    tick -= RMEC_REMOTE_TIMEOUT_MS; /* Same timestamp after a full counter cycle. */
    dbus_frame(remote + 9U, sizeof remote - 9U);
    consume(false);
    CHECK(robot.topic.sequence == 1U && input.dbus_aligned);
    tick = UINT32_MAX - 20U;
    dbus_frame(remote, sizeof remote);
    ++tick;
    dbus_frame(remote, sizeof remote);
    tick = 2;
    consume(false);
    CHECK(robot.topic.sequence == 2U && robot.remote.last_ms == UINT32_MAX - 19U);
    data(DBUS, remote, sizeof remote - 1U);
    inject(DBUS, IDLE | DATA, remote[17]);
    dbus_frame(remote, sizeof remote);
    consume(false);
    CHECK(robot.topic.sequence == 2U && robot.remote.state == RMEC_LINK_OFFLINE && input.dbus_aligned);
    rmec_uart_async_status_t snapshot;
    CHECK(rmec_uart_async_get_status(ports->dbus, &snapshot) == RMEC_OK && snapshot.gap_counts.ambiguous == 1U);
    inject(DBUS, IDLE | DATA | FE, 0);
    consume(false);
    CHECK(!input.dbus_aligned && input.dbus_used == 0U);
    CHECK(rmec_uart_async_get_status(ports->dbus, &snapshot) == RMEC_OK && snapshot.gap_counts.framing == 1U);
    inject(DBUS, IDLE, 0);
    /* A fresh frame split across the tick wrap must still be accepted. */
    tick = UINT32_MAX;
    data(DBUS, remote, 9U);
    consume(false);
    tick = 2;
    dbus_frame(remote + 9U, sizeof remote - 9U);
    consume(false);
    CHECK(robot.topic.sequence == 3U && robot.remote.last_ms == 2U);
    return 0;
}

static int test_referee_gaps(void)
{
    rmec_can_frame_t command[2];
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    consume(false);
    CHECK(robot.referee_status.last_ms == 2 && robot.referee_power.last_ms == 2);
    CHECK(robot.referee.limit_w == 80 && robot.referee.buffer_j == 10);
    CHECK(motor_feedback());
    rmec_robot_poll(&robot, tick, false);
    CHECK(rmec_robot_step(&robot, tick, 3, true, command) && !zero_output(command));
    uint32_t arm = 1;
    rmec_robot_tx_t tx = {.groups = 1};

    data(REFEREE, status, sizeof status - 1);
    consume(false);
    CHECK(input.referee_parser.used > 0);
    inject(REFEREE, ORE | DATA, 0);
    inject(REFEREE, DATA, status[sizeof status - 1]);
    consume(false);
    CHECK(input.referee_parser.used == 0 && robot.referee_status.state == RMEC_LINK_OFFLINE);
    CHECK(robot.referee_power.state == RMEC_LINK_OFFLINE && stats.stream_gaps == 1);
    const bool armed = rmec_robot_step(&robot, tick, 3, true, command);
    CHECK(!armed && zero_output(command));
    rmec_robot_tx_update_arm(&tx, &arm, true, armed);
    CHECK(arm == 0U && tx.faulted && tx.pending_zero == tx.groups);

    ++tick;
    data(REFEREE, status, sizeof status);
    batches_until_gap = 1; /* After the first drain, before parsing that batch. */
    consume(false);
    CHECK(input.referee_parser.used == 0 && stats.stream_gaps == 2 && robot.referee_status.last_ms == 2);
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    consume(false);
    CHECK(robot.referee_status.state == RMEC_LINK_ONLINE && robot.referee_power.state == RMEC_LINK_ONLINE);
    rmec_robot_poll(&robot, tick, false);
    CHECK(!rmec_robot_step(&robot, tick, 3, arm == 1U, command) && zero_output(command));
    CHECK(rmec_robot_step(&robot, tick, 3, true, command));

    ++tick;
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    dbus_frame(remote, sizeof remote);
    rmec_robot_read_input(&input, ports, tick, false, &stats);
    CHECK(input.referee_accepted == (RMEC_REFEREE_STATE | RMEC_REFEREE_POWER) && input.dbus_ready);
    inject(REFEREE, ORE, 0);
    inject(DBUS, DATA | IDLE, 0);
    rmec_robot_commit_input(&robot, &input, ports, tick, false, &stats);
    CHECK(robot.remote.state == RMEC_LINK_OFFLINE && robot.topic.sequence == 3U);
    CHECK(robot.referee_status.state == RMEC_LINK_OFFLINE && robot.referee_status.last_ms == tick - 1U);
    CHECK(robot.referee_power.state == RMEC_LINK_OFFLINE && stats.stream_gaps == 3);
    CHECK(!rmec_robot_step(&robot, tick, 3, true, command) && zero_output(command));
    consume(false); /* Consume the pending GAP exactly once. */
    CHECK(stats.stream_gaps == 3);
    return 0;
}

static int test_referee_vectors_and_backlog(void)
{
    /* Silence must retire an incomplete frame even without another IRQ. */
    const uint32_t before = input.referee_parser.rejected;
    data(REFEREE, status, sizeof status - 1U);
    consume(false);
    tick += 29U;
    consume(false);
    CHECK(input.referee_parser.used == sizeof status - 1U);
    ++tick;
    consume(false);
    tick -= 30U; /* Same timestamp after a complete counter cycle. */
    inject(REFEREE, DATA, status[sizeof status - 1U]);
    consume(false);
    CHECK(robot.referee_status.state == RMEC_LINK_OFFLINE && input.referee_parser.used == 0U);
    CHECK(input.referee_parser.rejected == before + 1U);

    ++tick;
    data(REFEREE, status, sizeof status - 1);
    consume(false);
    tick += 30;
    inject(REFEREE, DATA, status[sizeof status - 1]);
    consume(false);
    CHECK(input.referee_parser.used == 0 && robot.referee_status.state == RMEC_LINK_OFFLINE);
    uint8_t invalid[sizeof status];
    memcpy(invalid, status, sizeof invalid);
    invalid[sizeof invalid - 1] ^= 1U;
    data(REFEREE, invalid, sizeof invalid);
    consume(false);
    CHECK(input.referee_parser.rejected == before + 3U && robot.referee_status.state == RMEC_LINK_OFFLINE);
    data(REFEREE, status, 6); /* Outer candidate has a valid header and an invalid CRC. */
    data(REFEREE, status, sizeof status);
    consume(false);
    CHECK(robot.referee_status.state == RMEC_LINK_ONLINE && robot.referee_status.last_ms == tick);
    CHECK(robot.referee_power.state == RMEC_LINK_OFFLINE);
    data(REFEREE, power, sizeof power);
    tick += 500;
    consume(false);
    CHECK(stats.max_age_ms == 500 && stats.stale_bytes == sizeof power && robot.referee_power.state == RMEC_LINK_OFFLINE);

    const uint32_t dropped_before_overflow = stats.referee_rx_dropped;
    for (size_t i = 0; i < 512; ++i) { inject(REFEREE, DATA, 0); }
    consume(false);
    CHECK(stats.referee_rx_high_water == 511 && stats.referee_rx_dropped == dropped_before_overflow + 512 &&
          stats.referee_rx_gaps == 4);
    const uint32_t limits = stats.drain_limit_hits;
    const uint32_t dropped = stats.referee_rx_dropped;
    inject(REFEREE, ORE, 0); /* A sideband GAP consumes no DATA budget. */
    for (size_t i = 0; i < 384; ++i) { inject(REFEREE, DATA, 0); }
    data(REFEREE, power, sizeof power);
    consume(false);
    CHECK(stats.drain_limit_hits == limits + 1 && robot.referee_power.state == RMEC_LINK_OFFLINE);
    CHECK(input.referee_parser.used == 0 && stats.referee_rx_dropped == dropped);
    consume(false);
    CHECK(robot.referee_power.state == RMEC_LINK_ONLINE && robot.referee_power.last_ms == tick);

    /* A queued suffix across wrap is fresh even when its consumer is late. */
    tick = UINT32_MAX - 5U;
    data(REFEREE, status, 6U);
    consume(false);
    tick = 2U;
    data(REFEREE, status + 6U, sizeof status - 6U);
    tick = 40U;
    consume(false);
    CHECK(robot.referee_status.state == RMEC_LINK_ONLINE && robot.referee_status.last_ms == 2U);

    /* Hitting the drain budget leaves the rest of the same frame queued. */
    tick = 50U;
    for (size_t i = 0; i < RMEC_ROBOT_REFEREE_DRAIN_LIMIT - 6U; ++i) { inject(REFEREE, DATA, 0); }
    data(REFEREE, status, sizeof status);
    tick += 35U;
    consume(false);
    CHECK(input.referee_parser.used == 6U);
    consume(false);
    CHECK(input.referee_parser.used == 0U && robot.referee_status.last_ms == 50U);

    tick = UINT32_MAX - 49U;
    for (size_t i = 0; i < 400; ++i) { inject(REFEREE, DATA, 0); }
    data(REFEREE, status, sizeof status);
    tick = 0;
    data(REFEREE, power, sizeof power);
    consume(true);
    CHECK(robot.referee_power.state == RMEC_LINK_OFFLINE && stats.drain_limit_hits == limits + 3);
    ++tick;
    data(REFEREE, status, sizeof status);
    consume(false);
    CHECK(robot.referee_status.state == RMEC_LINK_ONLINE && robot.referee_status.last_ms == 1);
    CHECK(robot.referee_power.state == RMEC_LINK_OFFLINE);
    data(REFEREE, power, sizeof power);
    rmec_robot_read_input(&input, ports, tick, false, &stats);
    rmec_robot_commit_input(&robot, &input, ports, tick, true, &stats);
    CHECK(robot.referee_status.state == RMEC_LINK_OFFLINE && robot.referee_power.state == RMEC_LINK_OFFLINE);
    return 0;
}

static int test_runtime_recovery(void)
{
    rmec_robot_stop_input(&input, ports);
    CHECK(rmec_wheeled_robot_create_task());
    input = (rmec_robot_input_t){0};
    stats = (rmec_robot_input_stats_t){0};
    tick = UINT32_MAX - 1U;
#ifndef STM32F407xx
    uart_dmmc02_acknowledge_configured_rx(true);
#endif
    rmec_robot_start_input(&input, ports, &stats);
    CHECK(stats.dbus_start == RMEC_OK && stats.referee_start == RMEC_OK);

    rmec_uart_async_status_t before, peer, current;
    CHECK(rmec_uart_async_get_status(ports->dbus, &before) == RMEC_OK);
    CHECK(rmec_uart_async_get_status(ports->referee, &peer) == RMEC_OK);
    scheduler_tick = UINT32_MAX - 49U;
    rmec_robot_recover_input(&input, ports, &stats);
    CHECK(stats.dbus_recovery.attempts == 0U && stats.referee_recovery.attempts == 0U);

    for (unsigned int cycle = 0; cycle < 3U; ++cycle) {
        tick += cycle == 0 ? 1U : 100U;
        if (cycle != 0U) { scheduler_tick += 100U; }
        inject(DBUS, IDLE, 0);
        dbus_frame(remote, sizeof remote);
        data(REFEREE, status, sizeof status);
        data(REFEREE, power, sizeof power);
        consume(false);
        CHECK(motor_feedback());
        rmec_robot_poll(&robot, tick, false);
        rmec_can_frame_t command[2];
        CHECK(rmec_robot_step(&robot, tick, 3U, true, command) && !zero_output(command));
        uint32_t arm = 1U;
        rmec_robot_tx_t tx = {.groups = 1};
        const uint32_t sequence = robot.topic.sequence;
        dbus_frame(remote, sizeof remote); /* Queued before the terminal fault. */
        SET_IRQ_PENDING(DBUS_LINE);
#ifdef STM32F407xx
        inject(DBUS, USART_SR_PE | USART_SR_NE, 0);
#else
        if (cycle < 2U) {
            RCC->APB1LENR &= ~RCC_APB1LENR_UART5EN;
        } else {
            TIM23->DIER = 0U;
        }
        inject(DBUS, DATA, 0);
        if (cycle == 2U) {
            TIM23->DIER = TIM_DIER_UIE;
            uart_dmmc02_acknowledge_configured_rx(true);
        }
#endif
        CHECK(rmec_uart_async_get_status(ports->dbus, &current) == RMEC_OK);
        CHECK(current.state == RMEC_UART_ASYNC_FAULTED && current.fault_status == RMEC_ERROR_HARDWARE);
        CHECK(current.rx_known_dropped >= sizeof remote && !NVIC_GetEnableIRQ(DBUS_LINE));
        consume(false);
        CHECK(robot.remote.state == RMEC_LINK_OFFLINE && robot.topic.sequence == sequence);
        const bool armed = rmec_robot_step(&robot, tick, 3U, true, command);
        CHECK(!armed && zero_output(command));
        rmec_robot_tx_update_arm(&tx, &arm, true, armed);
        CHECK(arm == 0U && tx.faulted && tx.pending_zero == tx.groups);
        CHECK(zero_output(robot.safe_motor_frames));

        const uint32_t attempts = stats.dbus_recovery.attempts;
        const uint32_t restarts = stats.dbus_recovery.restarts;
#ifdef STM32F407xx
        if (cycle == 0) { TIM7->DIER = 0U; }
#endif
        rmec_robot_recover_input(&input, ports, &stats);
        CHECK(stats.dbus_recovery.fault == RMEC_ERROR_HARDWARE);
        CHECK(stats.dbus_recovery.attempts == attempts + 1U);
#ifdef STM32F407xx
        if (cycle == 0) {
            CHECK(stats.dbus_recovery.last_result == RMEC_ERROR_NOT_INITIALIZED && !NVIC_GetEnableIRQ(DBUS_LINE));
            uart_board_c_enable_timebase();
        }
#else
        if (cycle < 2U) {
            CHECK(stats.dbus_recovery.last_result == RMEC_ERROR_HARDWARE && !NVIC_GetEnableIRQ(DBUS_LINE));
            RCC->APB1LENR |= RCC_APB1LENR_UART5EN;
            DBUS->ISR = 0; /* Receiver disabled before reclaim. */
            uart_dmmc02_acknowledge_configured_rx(true);
        } else {
            CHECK(stats.dbus_recovery.last_result == RMEC_OK);
        }
#endif
        if (stats.dbus_recovery.last_result != RMEC_OK) {
            /* The business clock remains frozen while the owner keeps running. */
            scheduler_tick += 99U;
            consume(false);
            rmec_robot_recover_input(&input, ports, &stats);
            CHECK(stats.dbus_recovery.attempts == attempts + 1U && !NVIC_GetEnableIRQ(DBUS_LINE));
            CHECK(!rmec_robot_step(&robot, tick, 3U, arm != 0U, command) && zero_output(command));
            ++scheduler_tick;
            rmec_robot_recover_input(&input, ports, &stats);
            CHECK(stats.dbus_recovery.attempts == attempts + 2U);
        }
#ifndef STM32F407xx
        uart_dmmc02_acknowledge_configured_rx(false);
        CHECK((DBUS->RQR & USART_RQR_RXFRQ) != 0U && !uart_dmmc02_irq_pending(DBUS_LINE));
#else
        CHECK((DBUS->SR & (USART_SR_PE | USART_SR_NE | USART_SR_RXNE)) == 0U);
#endif
        CHECK(stats.dbus_recovery.restarts == restarts + 1U && stats.dbus_recovery.last_result == RMEC_OK);
        CHECK(NVIC_GetEnableIRQ(DBUS_LINE) && NVIC_GetEnableIRQ(REFEREE_LINE));
        CHECK(rmec_uart_async_get_status(ports->dbus, &current) == RMEC_OK);
        CHECK(current.state == RMEC_UART_ASYNC_RUNNING && current.run_generation == before.run_generation + 1U);
        before = current;
        CHECK(rmec_uart_async_get_status(ports->referee, &current) == RMEC_OK);
        CHECK(peer.run_generation == current.run_generation && stats.referee_recovery.attempts == 0U);
        const uint32_t stale_before = stats.stale_bytes;
        /* The healthy UART can still hold complete frames across the cutoff. */
        data(REFEREE, status, sizeof status);
        data(REFEREE, power, sizeof power);
        ++tick;
        data(REFEREE, status, sizeof status);
        data(REFEREE, power, sizeof power);
        consume(false);
        CHECK(input.referee_accepted == 0U);
        CHECK(stats.stale_bytes - stale_before == 2U * (sizeof status + sizeof power));
        CHECK(robot.remote.state == RMEC_LINK_OFFLINE && robot.topic.sequence == sequence);
        CHECK(robot.referee_status.state == RMEC_LINK_OFFLINE && robot.referee_power.state == RMEC_LINK_OFFLINE);
        ++tick;
        inject(DBUS, IDLE, 0);
        dbus_frame(remote, sizeof remote);
        consume(false);
        CHECK(robot.remote.state == RMEC_LINK_ONLINE && robot.remote.last_ms == tick);
        CHECK(robot.topic.sequence == sequence + 1U);
        CHECK(motor_feedback());
        rmec_robot_poll(&robot, tick, false);
        CHECK(!rmec_robot_step(&robot, tick, 3U, true, command) && zero_output(command));

        data(REFEREE, status, sizeof status);
        consume(false);
        CHECK(robot.referee_status.state == RMEC_LINK_ONLINE && robot.referee_status.last_ms == tick);
        CHECK(robot.referee_power.state == RMEC_LINK_OFFLINE);
        rmec_robot_poll(&robot, tick, false);
        CHECK(!rmec_robot_step(&robot, tick, 3U, true, command) && zero_output(command));

        data(REFEREE, power, sizeof power);
        consume(false);
        CHECK(robot.referee_power.state == RMEC_LINK_ONLINE && robot.referee_power.last_ms == tick);
        rmec_robot_poll(&robot, tick, false);
        CHECK(!rmec_robot_step(&robot, tick, 3U, arm != 0U, command) && zero_output(command));
        CHECK(rmec_robot_step(&robot, tick, 3U, true, command) && !zero_output(command));
    }
    return 0;
}

static int test_stop_and_restart(void)
{
    ++tick;
    inject(REFEREE, ORE, 0); /* Establish a gap count in the run that will be restarted. */
    consume(false);
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    consume(false);
    CHECK(robot.referee_status.state == RMEC_LINK_ONLINE && robot.referee_power.state == RMEC_LINK_ONLINE);
    data(REFEREE, status, sizeof status);
    rmec_robot_read_input(&input, ports, tick, false, &stats);
#ifdef STM32F407xx
    /* SR effects are handled by the mock reads. */
#else
    REFEREE->ISR = DBUS->ISR = 0; /* Model RX disable acknowledgment. */
#endif
    CHECK(rmec_uart_async_stop(ports->dbus) == RMEC_OK);
    CHECK(rmec_uart_async_stop(ports->referee) == RMEC_OK);
    rmec_robot_commit_input(&robot, &input, ports, tick, false, &stats);
    CHECK(!NVIC_GetEnableIRQ(DBUS_LINE) && !NVIC_GetEnableIRQ(REFEREE_LINE));
    CHECK(robot.referee_status.state == RMEC_LINK_OFFLINE && robot.referee_power.state == RMEC_LINK_OFFLINE);
    data(REFEREE, status, sizeof status);
#ifdef STM32F407xx
    REFEREE->SR = USART_SR_RXNE;
#else
    REFEREE->ISR = DBUS->ISR = USART_ISR_REACK;
#endif
    const uint32_t stopped_gaps = stats.stream_gaps;
    CHECK(rmec_uart_async_start(ports->dbus) == RMEC_OK && rmec_uart_async_start(ports->referee) == RMEC_OK);
    inject(REFEREE, ORE, 0);
    consume(false);
    CHECK(stats.stream_gaps == stopped_gaps + 1U);
    CHECK(robot.referee_status.state == RMEC_LINK_OFFLINE && input.referee_parser.used == 0);
    ++tick;
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    consume(false);
    CHECK(robot.referee_status.state == RMEC_LINK_ONLINE && robot.referee_power.state == RMEC_LINK_ONLINE);
    const uint32_t previous_gaps = stats.stream_gaps;
    CHECK(stats.referee_rx_gaps > 0U);
#ifndef STM32F407xx
    REFEREE->ISR = DBUS->ISR = 0;
#endif
    rmec_robot_stop_input(&input, ports);
    CHECK(!(DBUS_CLOCKS & DBUS_GATE) && !(RCC->APB2ENR & REFEREE_GATE));
#ifndef STM32F407xx
    REFEREE->ISR = DBUS->ISR = USART_ISR_REACK;
#endif
    rmec_robot_start_input(&input, ports, &stats);
    CHECK(stats.dbus_start == RMEC_OK && stats.referee_start == RMEC_OK);
    consume(false); /* The observer skipped the STOPPED and UNINITIALIZED states. */
    CHECK(stats.referee_rx_gaps == 0U && stats.stream_gaps == previous_gaps);
    CHECK(robot.referee_status.state == RMEC_LINK_OFFLINE && robot.referee_power.state == RMEC_LINK_OFFLINE);
    inject(REFEREE, ORE, 0);
    consume(false);
    CHECK(stats.referee_rx_gaps == 1U && stats.stream_gaps == previous_gaps + 1U);
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    consume(false);
    CHECK(robot.referee_status.state == RMEC_LINK_ONLINE && robot.referee_power.state == RMEC_LINK_ONLINE);
    ++tick;
    data(REFEREE, status, sizeof status);
    rmec_robot_read_input(&input, ports, tick, false, &stats);
#ifdef STM32F407xx
    RCC->APB2ENR &= ~RCC_APB2ENR_USART6EN;
#else
    RCC->APB2ENR &= ~RCC_APB2ENR_USART1EN;
#endif
    inject(REFEREE, DATA, 0xA5);
    rmec_robot_commit_input(&robot, &input, ports, tick, false, &stats);
    CHECK(robot.referee_status.state == RMEC_LINK_OFFLINE &&
          robot.referee_status.last_ms == tick - 1U && !input.referee_parser.used);
    data(REFEREE, power, sizeof power);
    consume(false);
    CHECK(!NVIC_GetEnableIRQ(REFEREE_LINE) && robot.referee_power.state == RMEC_LINK_OFFLINE);

    /* Restore the simulated clock and verify only the faulted referee is restarted. */
#ifdef STM32F407xx
    RCC->APB2ENR |= RCC_APB2ENR_USART6EN;
#else
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
    REFEREE->ISR = 0;
    uart_dmmc02_acknowledge_configured_rx(true);
#endif
    SET_IRQ_PENDING(REFEREE_LINE);
    rmec_robot_recover_input(&input, ports, &stats);
#ifndef STM32F407xx
    uart_dmmc02_acknowledge_configured_rx(false);
    CHECK(!uart_dmmc02_irq_pending(REFEREE_LINE));
#endif
    CHECK(stats.referee_recovery.attempts == 1U && stats.referee_recovery.restarts == 1U);
    CHECK(stats.referee_recovery.last_result == RMEC_OK && NVIC_GetEnableIRQ(REFEREE_LINE));
    consume(false);
    CHECK(robot.referee_status.state == RMEC_LINK_OFFLINE && robot.referee_power.state == RMEC_LINK_OFFLINE);
    ++tick;
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    consume(false);
    CHECK(robot.referee_status.state == RMEC_LINK_ONLINE && robot.referee_status.last_ms == tick);
    CHECK(robot.referee_power.state == RMEC_LINK_ONLINE && robot.referee_power.last_ms == tick);
    return 0;
}

static int check_inhibited(void)
{
    rmec_can_frame_t commands[2];
    CHECK(motor_feedback());
    rmec_robot_poll(&robot, tick, false);
    CHECK(robot.inhibit);
    CHECK(!rmec_robot_step(&robot, tick, 3U, true, commands) && zero_output(commands));
    return 0;
}

static int test_startup_retries(unsigned int occupied, bool tick_suspended)
{
    CHECK(rmec_wheeled_robot_create_task());
    input = (rmec_robot_input_t){0};
    stats = (rmec_robot_input_stats_t){0};
    tick = 23U;
    scheduler_tick = UINT32_MAX - 49U;
    if (occupied & 1U) { DBUS_CLOCKS |= DBUS_GATE; }
    if (occupied & 2U) { RCC->APB2ENR |= REFEREE_GATE; }
    if (tick_suspended) { TICK_TIMER->DIER = 0U; }
#ifndef STM32F407xx
    uart_dmmc02_acknowledge_configured_rx(!tick_suspended);
#endif
    SET_IRQ_PENDING(DBUS_LINE);
    SET_IRQ_PENDING(REFEREE_LINE);
    rmec_robot_start_input(&input, ports, &stats);
    CHECK(stats.dbus_start == ((occupied & 1U) ? RMEC_ERROR_BUSY :
                               tick_suspended ? RMEC_ERROR_NOT_INITIALIZED : RMEC_OK));
    CHECK(stats.referee_start == ((occupied & 2U) ? RMEC_ERROR_BUSY :
                                  tick_suspended ? RMEC_ERROR_NOT_INITIALIZED : RMEC_OK));
    CHECK(NVIC_GetEnableIRQ(DBUS_LINE) == (stats.dbus_start == RMEC_OK));
    CHECK(NVIC_GetEnableIRQ(REFEREE_LINE) == (stats.referee_start == RMEC_OK));
    if (tick_suspended) {
        /* A failed prepare must release its clock and claim so init can run again. */
        CHECK(!(DBUS_CLOCKS & DBUS_GATE) && !(RCC->APB2ENR & REFEREE_GATE));
    }
    rmec_uart_async_status_t dbus_status, referee_status;
    CHECK(rmec_uart_async_get_status(ports->dbus, &dbus_status) == RMEC_OK);
    CHECK(rmec_uart_async_get_status(ports->referee, &referee_status) == RMEC_OK);
    scheduler_tick += 99U;
    consume(false);
    rmec_robot_recover_input(&input, ports, &stats);
    CHECK(stats.dbus_recovery.attempts == 0U && stats.referee_recovery.attempts == 0U);
    CHECK(!check_inhibited());

    ++scheduler_tick;
    if (occupied & 1U) { DBUS_CLOCKS &= ~DBUS_GATE; }
    if (occupied == 2U) { RCC->APB2ENR &= ~REFEREE_GATE; }
    rmec_robot_recover_input(&input, ports, &stats);
    if (tick_suspended) {
        CHECK(stats.dbus_recovery.attempts == 1U && stats.referee_recovery.attempts == 1U);
        CHECK(stats.dbus_recovery.last_result == RMEC_ERROR_NOT_INITIALIZED &&
              stats.referee_recovery.last_result == RMEC_ERROR_NOT_INITIALIZED);
        scheduler_tick += 20U;
        consume(false);
        rmec_robot_recover_input(&input, ports, &stats);
        CHECK(stats.dbus_recovery.attempts == 1U && stats.referee_recovery.attempts == 1U);
        CHECK(!NVIC_GetEnableIRQ(DBUS_LINE) && !NVIC_GetEnableIRQ(REFEREE_LINE) && !check_inhibited());

        TICK_TIMER->DIER = TIM_DIER_UIE;
#ifndef STM32F407xx
        uart_dmmc02_acknowledge_configured_rx(true);
#endif
        scheduler_tick += 79U;
        rmec_robot_recover_input(&input, ports, &stats);
        CHECK(stats.dbus_recovery.attempts == 1U && stats.referee_recovery.attempts == 1U);
        ++scheduler_tick;
        rmec_robot_recover_input(&input, ports, &stats);
        CHECK(stats.dbus_recovery.attempts == 2U && stats.referee_recovery.attempts == 2U);
    }
    if (occupied == 3U) {
        CHECK(stats.referee_recovery.attempts == 1U && stats.referee_recovery.last_result == RMEC_ERROR_BUSY);
        CHECK(NVIC_GetEnableIRQ(DBUS_LINE) && !NVIC_GetEnableIRQ(REFEREE_LINE));
        CHECK(RCC->APB2ENR & REFEREE_GATE); /* A rejected claim preserves the existing owner's gate. */
        RCC->APB2ENR &= ~REFEREE_GATE;
        scheduler_tick += 99U;
        consume(false);
        rmec_robot_recover_input(&input, ports, &stats);
        CHECK(stats.referee_recovery.attempts == 1U && !check_inhibited());
        ++scheduler_tick;
        rmec_robot_recover_input(&input, ports, &stats);
        CHECK(stats.referee_recovery.attempts == 2U);
    }
    CHECK(NVIC_GetEnableIRQ(DBUS_LINE) && NVIC_GetEnableIRQ(REFEREE_LINE));
    rmec_uart_async_status_t current;
    CHECK(rmec_uart_async_get_status(ports->dbus, &current) == RMEC_OK);
    CHECK(current.run_generation == dbus_status.run_generation + (stats.dbus_start != RMEC_OK));
    CHECK(rmec_uart_async_get_status(ports->referee, &current) == RMEC_OK);
    CHECK(current.run_generation == referee_status.run_generation + (stats.referee_start != RMEC_OK));
    CHECK(tick == 23U && !check_inhibited());

    /* Both streams must cross the requalification cutoff. Bytes already queued do not qualify. */
    inject(DBUS, IDLE, 0);
    dbus_frame(remote, sizeof remote);
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    consume(false);
    CHECK(robot.topic.sequence == 0U && !check_inhibited());
    ++tick;
    inject(DBUS, IDLE, 0);
    dbus_frame(remote, sizeof remote);
    consume(false);
    CHECK(robot.remote.state == RMEC_LINK_ONLINE && !check_inhibited());
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    consume(false);
    CHECK(robot.referee_status.state == RMEC_LINK_ONLINE && robot.referee_power.state == RMEC_LINK_ONLINE);
    CHECK(motor_feedback());
    rmec_robot_poll(&robot, tick, false);
    rmec_can_frame_t commands[2];
    CHECK(rmec_robot_step(&robot, tick, 3U, true, commands) && !zero_output(commands));
    rmec_robot_stop_input(&input, ports);
    CHECK(!NVIC_GetEnableIRQ(DBUS_LINE) && !NVIC_GetEnableIRQ(REFEREE_LINE));
    CHECK(!(DBUS_CLOCKS & DBUS_GATE) && !(RCC->APB2ENR & REFEREE_GATE));
    return 0;
}

static int test_late_gap_recovery(void)
{
    CHECK(rmec_wheeled_robot_create_task());
    input = (rmec_robot_input_t){0};
    stats = (rmec_robot_input_stats_t){0};
#ifndef STM32F407xx
    uart_dmmc02_acknowledge_configured_rx(true);
#endif
    tick = 100U;
    rmec_robot_start_input(&input, ports, &stats);
    CHECK(stats.dbus_start == RMEC_OK && stats.referee_start == RMEC_OK);
    /* A GAP before the first snapshot has not yet invalidated any cycle. */
    inject(DBUS, ORE, 0);
    inject(REFEREE, ORE, 0);
    inject(DBUS, IDLE, 0);
    dbus_frame(remote, sizeof remote);
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    consume(false);
    CHECK(input.dbus.reject && input.referee.reject && stats.stream_gaps == 1U);
    CHECK(!robot.topic.sequence && robot.referee_status.state != RMEC_LINK_ONLINE);
    ++tick;
    inject(DBUS, IDLE, 0);
    dbus_frame(remote, sizeof remote);
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    data(REFEREE, status, sizeof status - 1U);
    consume(false);
    CHECK(robot.topic.sequence == 1U && robot.referee_status.last_ms == tick);
    CHECK(input.referee_parser.used == sizeof status - 1U);
    rmec_can_frame_t commands[2];
    uint32_t arm = 1U;
    rmec_robot_tx_t tx = {.groups = 1U};
    CHECK(motor_feedback());
    rmec_robot_poll(&robot, tick, false);
    CHECK(rmec_robot_step(&robot, tick, 3U, true, commands) && !zero_output(commands));

    /* Both IRQs arrive after the last short drain. Commit must retire the old inputs. */
    ++tick;
    dbus_frame(remote, sizeof remote);
    inject(REFEREE, DATA, status[sizeof status - 1U]);
    batches_until_gap = 1U;
    rmec_robot_read_input(&input, ports, tick, false, &stats);
    CHECK(input.referee_accepted == RMEC_REFEREE_STATE && input.dbus_ready);
    inject(DBUS, ORE, 0);
    rmec_robot_commit_input(&robot, &input, ports, tick, false, &stats);
    CHECK(input.dbus.reject && input.referee.reject && stats.stream_gaps == 2U);
    CHECK(robot.remote.state == RMEC_LINK_OFFLINE && robot.topic.sequence == 1U);
    CHECK(robot.referee_status.state == RMEC_LINK_OFFLINE && robot.referee_status.last_ms == tick - 1U);
    CHECK(robot.referee_power.state == RMEC_LINK_OFFLINE && !input.referee_parser.used);
    const bool armed = rmec_robot_step(&robot, tick, 3U, arm == 1U, commands);
    CHECK(!armed && zero_output(commands));
    rmec_robot_tx_update_arm(&tx, &arm, true, armed);
    CHECK(arm == 0U && tx.faulted && tx.pending_zero == tx.groups);

    /* The pending GAP describes the loss already rejected. Keep only complete new frames. */
    ++tick;
    inject(DBUS, IDLE, 0);
    dbus_frame(remote, sizeof remote);
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    consume(false);
    CHECK(!input.referee.reject && !input.dbus.reject && stats.stream_gaps == 2U);
    CHECK(robot.referee_status.last_ms == tick && robot.referee_power.last_ms == tick);
    CHECK(robot.remote.last_ms == tick && robot.topic.sequence == 2U);
    CHECK(motor_feedback());
    rmec_robot_poll(&robot, tick, false);
    CHECK(!rmec_robot_step(&robot, tick, 3U, arm == 1U, commands) && zero_output(commands));
    CHECK(rmec_robot_step(&robot, tick, 3U, true, commands) && !zero_output(commands));

    /* A new fault coalesced into that same queue slot still invalidates a new cycle. */
    ++tick;
    rmec_robot_read_input(&input, ports, tick, false, &stats);
    inject(REFEREE, ORE, 0);
    rmec_robot_commit_input(&robot, &input, ports, tick, false, &stats);
    ++tick;
    inject(REFEREE, ORE, 0);
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    consume(false);
    CHECK(input.referee.reject && stats.stream_gaps == 4U);
    CHECK(robot.referee_status.state == RMEC_LINK_OFFLINE && robot.referee_power.state == RMEC_LINK_OFFLINE);
    rmec_robot_stop_input(&input, ports);
    return 0;
}

static int test_silent_requalification(void)
{
    CHECK(rmec_wheeled_robot_create_task());
    input = (rmec_robot_input_t){0};
    stats = (rmec_robot_input_stats_t){0};
#ifndef STM32F407xx
    uart_dmmc02_acknowledge_configured_rx(true);
#endif
    tick = UINT32_MAX;
    rmec_robot_start_input(&input, ports, &stats);
    CHECK(stats.dbus_start == RMEC_OK && stats.referee_start == RMEC_OK);
    consume(true);
    CHECK(input.dbus.discard_before && input.referee.discard_before);
    /* Even an empty queue at the cutoff must reject later IRQs in that millisecond. */
    inject(DBUS, IDLE, 0);
    dbus_frame(remote, sizeof remote);
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    ++tick;
    consume(false);
    CHECK(robot.topic.sequence == 0U && robot.referee_status.state != RMEC_LINK_ONLINE &&
          robot.referee_power.state != RMEC_LINK_ONLINE);
    CHECK(!input.dbus.discard_before && !input.referee.discard_before);
    /* The task kept running with empty ports for more than half a clock cycle. */
    tick += UINT32_C(0x80000000);
    inject(DBUS, IDLE, 0);
    dbus_frame(remote, sizeof remote);
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    consume(false);
    CHECK(robot.topic.sequence == 1U && robot.remote.last_ms == tick);
    CHECK(robot.referee_status.state == RMEC_LINK_ONLINE && robot.referee_status.last_ms == tick);
    CHECK(robot.referee_power.state == RMEC_LINK_ONLINE && robot.referee_power.last_ms == tick);
    rmec_robot_stop_input(&input, ports);
    return 0;
}

static int test_disarm_in_dbus_batch(void)
{
    CHECK(rmec_wheeled_robot_create_task());
    input = (rmec_robot_input_t){0};
    stats = (rmec_robot_input_stats_t){0};
#ifndef STM32F407xx
    uart_dmmc02_acknowledge_configured_rx(true);
#endif
    tick = UINT32_MAX - 2U;
    rmec_robot_start_input(&input, ports, &stats);
    CHECK(stats.dbus_start == RMEC_OK && stats.referee_start == RMEC_OK);
    inject(DBUS, IDLE, 0);
    dbus_frame(remote, sizeof remote);
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    consume(false);
    CHECK(motor_feedback());
    rmec_robot_poll(&robot, tick, false);
    rmec_can_frame_t commands[2];
    CHECK(rmec_robot_step(&robot, tick, 3U, true, commands) && !zero_output(commands));

    uint8_t disarm[sizeof remote];
    memcpy(disarm, remote, sizeof disarm);
    disarm[5] = (uint8_t)((disarm[5] & 0x3fU) | 0x80U);
    ++tick;
    dbus_frame(disarm, sizeof disarm);
    tick = 0U;
    dbus_frame(remote, sizeof remote);
    rmec_robot_poll(&robot, tick, false);
    consume(false);
    CHECK(robot.remote.state == RMEC_LINK_ONLINE && robot.remote.last_ms == tick);
    CHECK(!rmec_robot_step(&robot, tick, 3U, true, commands) && zero_output(commands));

    ++tick;
    rmec_robot_poll(&robot, tick, false);
    consume(false);
    CHECK(!rmec_robot_step(&robot, tick, 3U, false, commands) && zero_output(commands));
    CHECK(rmec_robot_step(&robot, tick, 3U, true, commands) && !zero_output(commands));

    ++tick;
    /* A lone delimiter without a candidate cannot close a stop frame. */
    rmec_robot_poll(&robot, tick, false);
    rmec_robot_read_input(&input, ports, tick, false, &stats);
    inject(DBUS, IDLE, 0);
    rmec_robot_commit_input(&robot, &input, ports, tick, false, &stats);
    CHECK(rmec_robot_step(&robot, tick, 3U, true, commands) && !zero_output(commands));
    consume(false);

    /* 63 events exactly, with the stop frame's IDLE arriving before commit. */
    for (unsigned int i = 0; i < 26U; ++i) { inject(DBUS, IDLE, 0); }
    dbus_frame(remote, sizeof remote);
    data(DBUS, disarm, sizeof disarm);
    rmec_robot_poll(&robot, tick, false);
    rmec_robot_read_input(&input, ports, tick, false, &stats);
    CHECK(input.dbus_used == sizeof disarm && input.dbus_ready);
    inject(DBUS, IDLE, 0);
    rmec_robot_commit_input(&robot, &input, ports, tick, false, &stats);
    CHECK(!rmec_robot_step(&robot, tick, 3U, true, commands) && zero_output(commands));
    ++tick;
    rmec_robot_poll(&robot, tick, false);
    consume(false);
    CHECK(input.dbus_disarm_seen);
    CHECK(!rmec_robot_step(&robot, tick, 3U, true, commands) && zero_output(commands));

    /* A fully drained budget alone must not prevent explicit rearming. */
    ++tick;
    for (unsigned int i = 0; i < 44U; ++i) { inject(DBUS, IDLE, 0); }
    dbus_frame(remote, sizeof remote);
    rmec_robot_poll(&robot, tick, false);
    consume(false);
    CHECK(!rmec_robot_step(&robot, tick, 3U, false, commands) && zero_output(commands));
    CHECK(rmec_robot_step(&robot, tick, 3U, true, commands) && !zero_output(commands));

    ++tick;
    disarm[12] = 2U; /* Invalid mouse flag must not be recognized as a stop command. */
    dbus_frame(disarm, sizeof disarm);
    dbus_frame(remote, sizeof remote);
    rmec_robot_poll(&robot, tick, false);
    consume(false);
    CHECK(rmec_robot_step(&robot, tick, 3U, true, commands) && !zero_output(commands));
    rmec_robot_stop_input(&input, ports);
    return 0;
}

static int test_referee_constraints_survive_resync(void)
{
    CHECK(rmec_wheeled_robot_create_task());
    input = (rmec_robot_input_t){0};
    stats = (rmec_robot_input_stats_t){0};
#ifndef STM32F407xx
    uart_dmmc02_acknowledge_configured_rx(true);
#endif
    tick = UINT32_MAX - 1U;
    rmec_robot_start_input(&input, ports, &stats);
    CHECK(stats.dbus_start == RMEC_OK && stats.referee_start == RMEC_OK);
    inject(DBUS, IDLE, 0);
    dbus_frame(remote, sizeof remote);
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    consume(false);
    CHECK(motor_feedback());
    rmec_robot_poll(&robot, tick, false);
    rmec_can_frame_t commands[2];
    CHECK(rmec_robot_step(&robot, tick, 3U, true, commands) && !zero_output(commands));

    /* A bad outer CRC exposes both complete inner frames on the final byte. */
    const uint8_t state_header[] = {0xa5, 0x2a, 0, 0, 0x3d};
    const uint8_t disabled[] = {
        0xa5, 13, 0, 1, 0x8d, 1, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 80, 0, 0, 0x67, 0xd9
    };
    /* Exactly one budget is safe. A queued disable beyond it must block this cycle. */
    for (size_t i = 0; i < RMEC_ROBOT_REFEREE_DRAIN_LIMIT; ++i) { inject(REFEREE, DATA, 0); }
    rmec_robot_poll(&robot, tick, false);
    time_reads = 0;
    consume(false);
    CHECK(stats.drain_limit_hits == 1U && stats.drain_limit_checked == 1U);
    CHECK(stats.drain_pending_hits == 0U && stats.drain_fifo_hits == 0U);
#ifdef RMEC_DMMC02_REFEREE_921600
    /* Each referee batch samples the arrival clock and probes RX service once. */
    CHECK(time_reads == 16U);
#else
    CHECK(time_reads == 48U);
#endif
    CHECK(rmec_robot_step(&robot, tick, 3U, true, commands) && !zero_output(commands));
    for (size_t i = 0; i < RMEC_ROBOT_REFEREE_DRAIN_LIMIT; ++i) { inject(REFEREE, DATA, 0); }
    data(REFEREE, disabled, sizeof disabled);
    rmec_robot_poll(&robot, tick, false);
    consume(false);
    CHECK(robot.referee.enabled && stats.drain_limit_hits == 2U);
    CHECK(stats.drain_limit_checked == 2U && stats.drain_pending_hits == 1U && stats.drain_fifo_hits == 0U);
    CHECK(!rmec_robot_step(&robot, tick, 3U, true, commands) && zero_output(commands));
    rmec_robot_poll(&robot, tick, false);
    consume(false);
    CHECK(!robot.referee.enabled);
    CHECK(!rmec_robot_step(&robot, tick, 3U, true, commands) && zero_output(commands));
    data(REFEREE, status, sizeof status);
    rmec_robot_poll(&robot, tick, false);
    consume(false);
    CHECK(rmec_robot_step(&robot, tick, 3U, true, commands) && !zero_output(commands));

    /* A disable can arrive after the last drain but before the decision snapshot. */
    for (size_t i = 0; i < RMEC_ROBOT_REFEREE_DRAIN_LIMIT; ++i) { inject(REFEREE, DATA, 0); }
    rmec_robot_poll(&robot, tick, false);
    rmec_robot_read_input(&input, ports, tick, false, &stats);
    CHECK(stats.drain_limit_checked == 2U && stats.drain_pending_hits == 1U);
    data(REFEREE, disabled, sizeof disabled);
    rmec_robot_commit_input(&robot, &input, ports, tick, false, &stats);
    CHECK(robot.referee.enabled && stats.drain_limit_hits == 3U);
    CHECK(stats.drain_limit_checked == 3U && stats.drain_pending_hits == 2U && stats.drain_fifo_hits == 0U);
    CHECK(!rmec_robot_step(&robot, tick, 3U, true, commands) && zero_output(commands));
    rmec_robot_poll(&robot, tick, false);
    consume(false);
    CHECK(!robot.referee.enabled);
    CHECK(!rmec_robot_step(&robot, tick, 3U, true, commands) && zero_output(commands));
    data(REFEREE, status, sizeof status);
    rmec_robot_poll(&robot, tick, false);
    consume(false);
    CHECK(rmec_robot_step(&robot, tick, 3U, true, commands) && !zero_output(commands));

#ifdef RMEC_DMMC02_REFEREE_921600
    /* The last CRC byte is in the FIFO below the IRQ threshold at commit. */
    for (size_t i = 0; i < RMEC_ROBOT_REFEREE_DRAIN_LIMIT - (sizeof disabled - 1U); ++i) {
        inject(REFEREE, DATA, 0);
    }
    data(REFEREE, disabled, sizeof disabled - 1U);
    rmec_robot_poll(&robot, tick, false);
    rmec_robot_read_input(&input, ports, tick, false, &stats);
    CHECK(input.referee_budget_exhausted && stats.drain_limit_hits == 4U);
    REFEREE->RDR = disabled[sizeof disabled - 1U];
    REFEREE->ISR = USART_ISR_REACK | DATA;
    rmec_uart_async_status_t pending;
    CHECK(rmec_uart_async_get_status(ports->referee, &pending) == RMEC_OK);
    CHECK(pending.rx_pending_bytes == 0U && pending.rx_fifo_pending && !pending.rx_idle_pending);
    rmec_robot_commit_input(&robot, &input, ports, tick, false, &stats);
    CHECK(robot.referee.enabled && (REFEREE->ISR & DATA) != 0U);
    CHECK(stats.drain_limit_checked == 4U && stats.drain_pending_hits == 3U && stats.drain_fifo_hits == 1U);
    CHECK(!rmec_robot_step(&robot, tick, 3U, true, commands) && zero_output(commands));
    REFEREE->ISR |= IDLE;
    REFEREE_VECTOR();
    CHECK(rmec_uart_async_get_status(ports->referee, &pending) == RMEC_OK);
    CHECK(pending.rx_pending_bytes == 1U && !pending.rx_fifo_pending && !pending.rx_idle_pending);
    rmec_robot_poll(&robot, tick, false);
    consume(false);
    CHECK(!robot.referee.enabled);
    CHECK(!rmec_robot_step(&robot, tick, 3U, true, commands) && zero_output(commands));
    data(REFEREE, status, sizeof status);
    rmec_robot_poll(&robot, tick, false);
    consume(false);
    CHECK(rmec_robot_step(&robot, tick, 3U, true, commands) && !zero_output(commands));
#endif

    const uint8_t state_footer[] = {0xf5, 0x7c};
    ++tick;
    data(REFEREE, state_header, sizeof state_header);
    data(REFEREE, disabled, sizeof disabled);
    ++tick;
    data(REFEREE, status, sizeof status);
    ++tick;
    data(REFEREE, state_footer, sizeof state_footer);
    rmec_robot_poll(&robot, tick, false);
    consume(false);
    CHECK(robot.referee.enabled && robot.referee_status.last_ms == tick - 1U);
    CHECK(input.referee_parser.rejected == 1U);
    CHECK(!rmec_robot_step(&robot, tick, 3U, true, commands) && zero_output(commands));

    ++tick;
    rmec_robot_poll(&robot, tick, false);
    consume(false);
    CHECK(!rmec_robot_step(&robot, tick, 3U, false, commands) && zero_output(commands));
    CHECK(rmec_robot_step(&robot, tick, 3U, true, commands) && !zero_output(commands));

    const uint8_t power_header[] = {0xa5, 0x30, 0, 0, 0x1d};
    const uint8_t empty_buffer[] = {
        0xa5, 16, 0, 1, 0xd7, 2, 2, 0, 0, 0, 0, 0, 0, 0xb4, 0x42, 0, 0, 0, 0, 0, 0, 0, 0, 0x59, 0xfa
    };
    const uint8_t power_footer[] = {0x84, 0x7a};
    ++tick;
    data(REFEREE, power_header, sizeof power_header);
    data(REFEREE, empty_buffer, sizeof empty_buffer);
    data(REFEREE, power, sizeof power);
    data(REFEREE, power_footer, sizeof power_footer);
    rmec_robot_poll(&robot, tick, false);
    consume(false);
    CHECK(robot.referee.buffer_j == 10U && robot.referee_power.last_ms == tick);
    CHECK(input.referee_parser.rejected == 2U);
    CHECK(!rmec_robot_step(&robot, tick, 3U, true, commands) && zero_output(commands));
    rmec_robot_stop_input(&input, ports);
    return 0;
}

static int test_silent_loss_before_commit(bool rerouted)
{
    CHECK(rmec_wheeled_robot_create_task());
    input = (rmec_robot_input_t){0};
    stats = (rmec_robot_input_stats_t){0};
#ifndef STM32F407xx
    uart_dmmc02_acknowledge_configured_rx(true);
#endif
    rmec_robot_start_input(&input, ports, &stats);
    CHECK(stats.dbus_start == RMEC_OK && stats.referee_start == RMEC_OK);
    ++tick;
    inject(DBUS, IDLE, 0);
    dbus_frame(remote, sizeof remote);
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    consume(false);
    CHECK(robot.topic.sequence == 1U && robot.remote.state == RMEC_LINK_ONLINE);
    CHECK(robot.referee_status.state == RMEC_LINK_ONLINE && robot.referee_power.state == RMEC_LINK_ONLINE);
    ++tick;
    dbus_frame(remote, sizeof remote);
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    if (rerouted) {
        for (size_t i = sizeof status + sizeof power; i < RMEC_ROBOT_REFEREE_DRAIN_LIMIT; ++i) {
            inject(REFEREE, DATA, 0);
        }
    }
    rmec_robot_read_input(&input, ports, tick, false, &stats);
    CHECK(input.dbus_ready && input.referee_accepted == (RMEC_REFEREE_STATE | RMEC_REFEREE_POWER));

    /* No IRQ arrives between parsing and publication to report either loss. */
    if (rerouted) {
#ifdef STM32F407xx
        GPIOC->AFR[1] ^= 1U << 12U;
        GPIOG->MODER &= ~(3U << 18U);
#else
        GPIOD->AFR[0] ^= 1U << 8U;
        GPIOA->MODER &= ~(3U << 20U);
#endif
    } else {
        NVIC_DisableIRQ(DBUS_LINE);
        RCC->APB2ENR &= ~REFEREE_GATE;
    }
    rmec_robot_commit_input(&robot, &input, ports, tick, false, &stats);
    CHECK(robot.topic.sequence == 1U && robot.remote.state == RMEC_LINK_OFFLINE);
    CHECK(robot.referee_status.state == RMEC_LINK_OFFLINE && robot.referee_power.state == RMEC_LINK_OFFLINE);
    CHECK(input.dbus.state == RMEC_UART_ASYNC_FAULTED && input.referee.state == RMEC_UART_ASYNC_FAULTED);
    CHECK(stats.stream_gaps == 1U && !check_inhibited());
    RCC->APB2ENR |= REFEREE_GATE;
    CHECK(stats.drain_limit_hits == (rerouted ? 1U : 0U) && stats.drain_limit_checked == 0U);
    CHECK(stats.drain_pending_hits == 0U && stats.drain_fifo_hits == 0U);
    rmec_robot_recover_input(&input, ports, &stats);
    CHECK(stats.dbus_recovery.restarts == 1U && stats.referee_recovery.restarts == 1U);
    /* An overrun may precede the first task observation after recovery. */
    inject(REFEREE, ORE, 0);
    consume(false);
    CHECK(stats.referee_rx_gaps == 1U && stats.stream_gaps == 2U);
    CHECK(!check_inhibited());
    ++tick;
    rmec_robot_read_input(&input, ports, tick, false, &stats);
    CHECK(stats.stream_gaps == 2U);
    /* A healthy commit must leave newly arrived input for the next cycle. */
    inject(DBUS, IDLE, 0);
    dbus_frame(remote, sizeof remote);
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    rmec_robot_commit_input(&robot, &input, ports, tick, false, &stats);
    CHECK(robot.topic.sequence == 1U && robot.referee_status.state == RMEC_LINK_OFFLINE);
    consume(false);
    CHECK(robot.topic.sequence == 2U && robot.remote.state == RMEC_LINK_ONLINE);
    CHECK(robot.referee_status.state == RMEC_LINK_ONLINE && robot.referee_power.state == RMEC_LINK_ONLINE);
    rmec_robot_stop_input(&input, ports);
    return 0;
}

#ifndef STM32F407xx
static int test_runtime_mux_recovery(void)
{
    CHECK(rmec_wheeled_robot_create_task());
    input = (rmec_robot_input_t){0};
    stats = (rmec_robot_input_stats_t){0};
    uart_dmmc02_acknowledge_configured_rx(true);
    rmec_robot_start_input(&input, ports, &stats);
    CHECK(stats.dbus_start == RMEC_OK && stats.referee_start == RMEC_OK);
    ++tick;
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    consume(false);
    CHECK(robot.referee_status.state == RMEC_LINK_ONLINE);

    RCC->D2CCIP2R = 1U << 3;
    consume(false);
    CHECK(input.referee.state == RMEC_UART_ASYNC_FAULTED && !check_inhibited());
    rmec_robot_recover_input(&input, ports, &stats);
    CHECK(stats.referee_recovery.last_result == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(RCC->D2CCIP2R == (1U << 3) && !NVIC_GetEnableIRQ(REFEREE_LINE));
    scheduler_tick += 100U;
    consume(false);
    rmec_robot_recover_input(&input, ports, &stats);
    CHECK(stats.referee_recovery.attempts == 2U && !check_inhibited());
    RCC->D2CCIP2R = 0U;
    scheduler_tick += 99U;
    rmec_robot_recover_input(&input, ports, &stats);
    CHECK(!NVIC_GetEnableIRQ(REFEREE_LINE));
    ++scheduler_tick;
    rmec_robot_recover_input(&input, ports, &stats);
    CHECK(stats.referee_recovery.restarts == 1U && NVIC_GetEnableIRQ(REFEREE_LINE));
    CHECK(!stats.dbus_recovery.attempts && NVIC_GetEnableIRQ(DBUS_LINE));
    consume(false);
    CHECK(robot.referee_status.state == RMEC_LINK_OFFLINE && !check_inhibited());
    ++tick;
    data(REFEREE, status, sizeof status);
    data(REFEREE, power, sizeof power);
    consume(false);
    CHECK(robot.referee_status.state == RMEC_LINK_ONLINE && robot.referee_power.state == RMEC_LINK_ONLINE);
    rmec_robot_stop_input(&input, ports);
    return 0;
}
#endif

static int test_foreign_claim(void)
{
    CHECK(rmec_wheeled_robot_create_task());
    input = (rmec_robot_input_t){0};
    stats = (rmec_robot_input_stats_t){0};
#ifndef STM32F407xx
    uart_dmmc02_acknowledge_configured_rx(true);
#endif
    CHECK(rmec_uart_async_init(ports->dbus, &ports->dbus_profile) == RMEC_OK);
    CHECK(rmec_uart_async_init(ports->referee, &ports->referee_profile) == RMEC_OK);
    CHECK(rmec_uart_async_start(ports->referee) == RMEC_OK);
    rmec_robot_start_input(&input, ports, &stats);
    CHECK(stats.dbus_start == RMEC_ERROR_BUSY && stats.referee_start == RMEC_ERROR_BUSY);
    data(REFEREE, status, sizeof status);
    consume(false);
    CHECK(robot.referee_status.state != RMEC_LINK_ONLINE && robot.inhibit);
    scheduler_tick += 100U;
    rmec_robot_recover_input(&input, ports, &stats);
    CHECK(!stats.dbus_recovery.restarts && !stats.referee_recovery.restarts);
    CHECK(!NVIC_GetEnableIRQ(DBUS_LINE));
    rmec_robot_input_t other = {0};
    rmec_robot_input_stats_t other_stats = {0};
    rmec_robot_start_input(&other, ports, &other_stats);
    rmec_robot_stop_input(&other, ports);
    CHECK(!other.dbus.recovery_pending && !other.referee.recovery_pending);
    rmec_uart_async_event_t events[sizeof status];
    size_t count;
    CHECK(rmec_uart_async_rx_drain(ports->referee, events, sizeof status, &count) == RMEC_OK);
    CHECK(count == sizeof status);
    for (size_t i = 0U; i < count; ++i) { CHECK(events[i].byte == status[i]); }
#ifndef STM32F407xx
    REFEREE->ISR = DBUS->ISR = 0U; /* Model RX disable acknowledgment. */
#endif
    CHECK(rmec_uart_async_deinit(ports->dbus) == RMEC_OK);
    CHECK(rmec_uart_async_stop(ports->referee) == RMEC_OK);
    CHECK(rmec_uart_async_deinit(ports->referee) == RMEC_OK);
#ifndef STM32F407xx
    uart_dmmc02_acknowledge_configured_rx(true);
#endif
    scheduler_tick += 100U;
    rmec_robot_recover_input(&input, ports, &stats);
    CHECK(stats.dbus_recovery.restarts == 1U && stats.referee_recovery.restarts == 1U);
    CHECK(input.require_fresh_pair);
#ifndef STM32F407xx
    RCC->APB1LENR &= ~RCC_APB1LENR_UART5EN;
    REFEREE->ISR = 0U;
    rmec_robot_stop_input(&input, ports);
    CHECK(input.dbus.owned && !input.referee.owned);
    RCC->APB1LENR |= RCC_APB1LENR_UART5EN;
    DBUS->ISR = 0U;
    scheduler_tick += 100U;
    consume(false);
    rmec_robot_recover_input(&input, ports, &stats);
    CHECK(input.dbus.owned && !NVIC_GetEnableIRQ(DBUS_LINE));
    CHECK(stats.dbus_recovery.restarts == 1U && stats.dbus_recovery.attempts == 2U);
    uart_dmmc02_acknowledge_configured_rx(true);
    rmec_robot_start_input(&input, ports, &stats);
    CHECK(stats.dbus_start == RMEC_OK && stats.referee_start == RMEC_OK);
    CHECK(input.dbus.owned && input.referee.owned && NVIC_GetEnableIRQ(DBUS_LINE));
    REFEREE->ISR = DBUS->ISR = 0U;
#endif
    rmec_robot_stop_input(&input, ports);
    CHECK(!input.dbus.owned && !input.referee.owned);
    return 0;
}

static int test_permanent_startup_error(void)
{
    CHECK(rmec_wheeled_robot_create_task());
    rmec_robot_ports_t invalid = *ports;
    invalid.dbus_profile.baud_rate = 9600U;
    input = (rmec_robot_input_t){0};
    stats = (rmec_robot_input_stats_t){0};
    rmec_robot_start_input(&input, &invalid, &stats);
    CHECK(stats.dbus_start == RMEC_ERROR_NOT_SUPPORTED && stats.referee_start == RMEC_OK);
    for (unsigned int retry = 0; retry < 4U; ++retry) {
        scheduler_tick += 100U;
        consume(false);
        rmec_robot_recover_input(&input, &invalid, &stats);
        CHECK(!check_inhibited());
    }
    CHECK(stats.dbus_recovery.attempts == 0U && !NVIC_GetEnableIRQ(DBUS_LINE));
    CHECK(!(DBUS_CLOCKS & DBUS_GATE) && NVIC_GetEnableIRQ(REFEREE_LINE));
    rmec_robot_stop_input(&input, ports);
    return 0;
}

int main(void)
{
    if (test_profiles_and_dbus() || test_referee_gaps() || test_referee_vectors_and_backlog() ||
        test_runtime_recovery() || test_stop_and_restart()) { return 1; }
    rmec_robot_stop_input(&input, ports);
#ifndef STM32F407xx
    if (test_runtime_mux_recovery()) { return 1; }
#endif
    return test_late_gap_recovery() || test_silent_requalification() || test_disarm_in_dbus_batch() ||
           test_referee_constraints_survive_resync() ||
           test_startup_retries(1U, false) || test_startup_retries(2U, false) ||
           test_startup_retries(3U, false) || test_startup_retries(0U, true) ||
           test_silent_loss_before_commit(false) || test_silent_loss_before_commit(true) ||
           test_foreign_claim() || test_permanent_startup_error();
}
