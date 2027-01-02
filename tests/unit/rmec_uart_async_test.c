#include "rmec_uart_async_backend.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expression)                                                                          \
    do {                                                                                           \
        if (!(expression)) {                                                                       \
            fprintf(stderr, "line %d: %s\n", __LINE__, #expression);                                 \
            exit(EXIT_FAILURE);                                                                    \
        }                                                                                          \
    } while (0)

typedef struct {
    rmec_uart_async_t *uart;
    rmec_status_t configure_result;
    rmec_status_t prepare_result;
    rmec_status_t stop_result;
    rmec_status_t release_result;
    uint32_t now;
    unsigned int phases;
    bool irq_enabled;
    bool fault_on_enable;
    bool fault_before_stop_mask;
} mock_hw_t;

enum {
    CONFIGURED = 1U << 0,
    PREPARED = 1U << 1,
    ENABLED = 1U << 2,
    STOPPED = 1U << 3,
    RELEASED = 1U << 4,
};

static bool in_isr;
static bool scheduler_active = true;
static bool scheduler_paused;
static uintptr_t interrupt_mask;
static void (*after_unlock)(void);

static rmec_status_t context_status(bool needs_active_scheduler)
{
    if (in_isr || interrupt_mask != 0U || scheduler_paused ||
        (needs_active_scheduler && !scheduler_active)) {
        return RMEC_ERROR_BUSY;
    }
    return RMEC_OK;
}

static uintptr_t enter_critical(void)
{
    const uintptr_t previous = interrupt_mask;
    interrupt_mask = 1;
    return previous;
}

static void exit_critical(uintptr_t previous)
{
    CHECK(interrupt_mask == 1U);
    interrupt_mask = previous;
    if (interrupt_mask == 0U && after_unlock != NULL) {
        void (*irq)(void) = after_unlock;
        after_unlock = NULL;
        in_isr = true;
        irq();
        in_isr = false;
    }
}

static uint32_t now_ms(const void *hardware)
{
    const mock_hw_t *hw = hardware;
    return hw->now;
}

/* The callback's binding is immutable. The mock peripheral lives in mutable storage. */
static rmec_status_t configure(const void *hardware, const rmec_uart_async_profile_t *profile)
{
    mock_hw_t *hw = (mock_hw_t *)hardware;
    CHECK(!hw->irq_enabled && interrupt_mask == 0U && !in_isr);
    CHECK(profile->directions == RMEC_UART_ASYNC_RX);
    CHECK(hw->uart->binding->claim->owner == hw->uart);
    hw->phases |= CONFIGURED;
    return hw->configure_result;
}

static rmec_status_t prepare(const void *hardware)
{
    mock_hw_t *hw = (mock_hw_t *)hardware;
    CHECK(!hw->irq_enabled && interrupt_mask == 0U && !in_isr);
    CHECK((hw->phases & CONFIGURED) != 0U);
    hw->phases |= PREPARED;
    return hw->prepare_result;
}

static void enable_irq(const void *hardware)
{
    mock_hw_t *hw = (mock_hw_t *)hardware;
    CHECK(!hw->irq_enabled && interrupt_mask == 0U && !in_isr);
    CHECK((hw->phases & PREPARED) != 0U);
    hw->phases |= ENABLED;
    hw->irq_enabled = true;
    if (hw->fault_on_enable) {
        hw->irq_enabled = false;
        in_isr = true;
        rmec_uart_async_isr_fault(hw->uart, RMEC_UART_ASYNC_GAP_NOISE, 1, true, hw->now);
        in_isr = false;
    }
}

static rmec_status_t stop(const void *hardware)
{
    mock_hw_t *hw = (mock_hw_t *)hardware;
    CHECK(interrupt_mask == 0U && !in_isr);
    if (hw->fault_before_stop_mask) {
        in_isr = true;
        hw->irq_enabled = false;
        rmec_uart_async_isr_fault(hw->uart, RMEC_UART_ASYNC_GAP_PARITY, 1, true, hw->now);
        in_isr = false;
    }
    hw->irq_enabled = false;
    hw->phases |= STOPPED;
    return hw->stop_result;
}

static rmec_status_t release(const void *hardware)
{
    mock_hw_t *hw = (mock_hw_t *)hardware;
    CHECK(!hw->irq_enabled && interrupt_mask == 0U && !in_isr);
    CHECK(hw->uart->binding->claim->owner == hw->uart);
    hw->phases |= RELEASED;
    return hw->release_result;
}

static const rmec_uart_async_backend_t backend = {
    .context_status = context_status,
    .enter_critical = enter_critical,
    .exit_critical = exit_critical,
    .now_ms = now_ms,
    .configure = configure,
    .prepare_rx = prepare,
    .enable_irq = enable_irq,
    .stop = stop,
    .release = release,
};

static const rmec_uart_async_profile_t profile = {
    .baud_rate = 100000,
    .directions = RMEC_UART_ASYNC_RX,
    .data_bits = 8,
    .stop_bits = 2,
    .parity = RMEC_UART_PARITY_EVEN,
    .rx_idle = true,
};

static rmec_uart_async_claim_t claim_a;
static rmec_uart_async_claim_t claim_b;
static rmec_uart_async_t a;
static rmec_uart_async_t b;
static rmec_uart_async_t alias;
static mock_hw_t hw_a = {.uart = &a};
static mock_hw_t hw_b = {.uart = &b};
static mock_hw_t hw_alias = {.uart = &alias};
static rmec_uart_async_rx_slot_t slots_a[4];
static rmec_uart_async_rx_slot_t slots_b[511];
static rmec_uart_async_rx_slot_t slots_alias[1];
static const rmec_uart_async_binding_t bind_a = {
    &backend, &hw_a, &claim_a, {RMEC_UART_ASYNC_RX, true},
};
static const rmec_uart_async_binding_t bind_b = {
    &backend, &hw_b, &claim_b, {RMEC_UART_ASYNC_RX, false},
};
static const rmec_uart_async_binding_t bind_alias = {
    &backend, &hw_alias, &claim_a, {RMEC_UART_ASYNC_RX, true},
};
static rmec_uart_async_t a = {.binding = &bind_a, .rx_slots = slots_a, .rx_capacity = 4};
static rmec_uart_async_t b = {.binding = &bind_b, .rx_slots = slots_b, .rx_capacity = 511};
static rmec_uart_async_t alias = {
    .binding = &bind_alias,
    .rx_slots = slots_alias,
    .rx_capacity = 1,
};

static rmec_uart_async_status_t status_of(rmec_uart_async_t *uart)
{
    rmec_uart_async_status_t status;
    CHECK(rmec_uart_async_get_status(uart, &status) == RMEC_OK);
    CHECK(interrupt_mask == 0U);
    return status;
}

static void open_rx(rmec_uart_async_t *uart, const rmec_uart_async_profile_t *config)
{
    CHECK(rmec_uart_async_init(uart, config) == RMEC_OK);
    CHECK(rmec_uart_async_start(uart) == RMEC_OK);
}

static void data(rmec_uart_async_t *uart, uint8_t byte, uint32_t timestamp_ms)
{
    in_isr = true;
    rmec_uart_async_isr_data(uart, byte, timestamp_ms);
    in_isr = false;
}

static void idle(rmec_uart_async_t *uart, uint32_t timestamp_ms)
{
    in_isr = true;
    rmec_uart_async_isr_idle(uart, timestamp_ms);
    in_isr = false;
}

static void gap(rmec_uart_async_t *uart, uint32_t reasons, uint32_t dropped, bool unknown_loss,
                uint32_t timestamp_ms)
{
    in_isr = true;
    rmec_uart_async_isr_gap(uart, reasons, dropped, unknown_loss, timestamp_ms);
    in_isr = false;
}

static void check_event(const rmec_uart_async_event_t *event, rmec_uart_async_event_type_t type,
                        uint32_t time, uint32_t generation, uint8_t byte)
{
    CHECK(event->type == type && event->timestamp_ms == time);
    CHECK(event->rx_generation == generation && event->byte == byte);
    if (type != RMEC_UART_ASYNC_GAP) {
        CHECK(event->gap_reasons == 0U && event->known_dropped == 0U && !event->unknown_loss);
    }
}

static void lifecycle(void)
{
    size_t count = 99;
    rmec_uart_async_status_t status = status_of(&a);
    CHECK(status.state == RMEC_UART_ASYNC_UNINITIALIZED);
    CHECK(status.capabilities.directions == RMEC_UART_ASYNC_RX && status.capabilities.rx_idle);
    CHECK(status.configured_directions == 0U && status.rx_generation == 0U);
    CHECK(rmec_uart_async_start(&a) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_uart_async_stop(&a) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_uart_async_deinit(&a) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_uart_async_rx_drain(&a, NULL, 0, &count) == RMEC_ERROR_NOT_INITIALIZED && count == 0);

    scheduler_active = false;
    CHECK(rmec_uart_async_init(&a, &profile) == RMEC_OK);
    CHECK(hw_a.phases == CONFIGURED && !hw_a.irq_enabled);
    CHECK(rmec_uart_async_start(&a) == RMEC_ERROR_BUSY);
    scheduler_active = true;
    CHECK(rmec_uart_async_init(&a, &profile) == RMEC_ERROR_BUSY);
    CHECK(rmec_uart_async_stop(&a) == RMEC_OK && hw_a.phases == CONFIGURED);
    data(&a, 0x11, 10);
    CHECK(rmec_uart_async_start(&a) == RMEC_OK);
    CHECK(hw_a.phases == (CONFIGURED | PREPARED | ENABLED) && hw_a.irq_enabled);
    status = status_of(&a);
    CHECK(status.state == RMEC_UART_ASYNC_RUNNING);
    CHECK(status.configured_directions == RMEC_UART_ASYNC_RX);
    CHECK(status.run_generation == 1U && status.rx_generation == 1U);
    rmec_uart_async_event_t event;
    CHECK(rmec_uart_async_rx_drain(&a, &event, 1, &count) == RMEC_OK && count == 0);
    CHECK(rmec_uart_async_start(&a) == RMEC_ERROR_BUSY);
    CHECK(rmec_uart_async_deinit(&a) == RMEC_ERROR_BUSY);

    data(&a, 0x22, 11);
    CHECK(rmec_uart_async_stop(&a) == RMEC_OK);
    CHECK(rmec_uart_async_stop(&a) == RMEC_OK);
    CHECK(!hw_a.irq_enabled && claim_a.owner == &a);
    CHECK(rmec_uart_async_rx_drain(&a, &event, 1, &count) == RMEC_ERROR_NOT_INITIALIZED && count == 0);
    status = status_of(&a);
    CHECK(status.state == RMEC_UART_ASYNC_STOPPED && status.rx_generation == 2U);
    CHECK(status.rx_known_dropped == 1U && status.rx_gaps == 0U);
    data(&a, 0x33, 12);
    CHECK(rmec_uart_async_start(&a) == RMEC_OK);
    CHECK(rmec_uart_async_rx_drain(&a, &event, 1, &count) == RMEC_OK && count == 0);
    status = status_of(&a);
    CHECK(status.run_generation == 2U && status.rx_generation == 3U);
    CHECK(rmec_uart_async_stop(&a) == RMEC_OK);
    CHECK(rmec_uart_async_deinit(&a) == RMEC_OK);
    CHECK(claim_a.owner == NULL && (hw_a.phases & RELEASED) != 0U);
    status = status_of(&a);
    CHECK(status.state == RMEC_UART_ASYNC_UNINITIALIZED);
    CHECK(status.run_generation == 2U && status.rx_generation == 4U);
    CHECK(status.rx_known_dropped == 0U && status.rx_high_water == 0U);
}

static void claims(void)
{
    rmec_uart_async_profile_t config = profile;
    config.directions = 0;
    CHECK(rmec_uart_async_init(&a, &config) == RMEC_ERROR_INVALID_PARAM);
    config.directions = 4;
    CHECK(rmec_uart_async_init(&a, &config) == RMEC_ERROR_INVALID_PARAM);
    config = profile;
    config.baud_rate = 0;
    CHECK(rmec_uart_async_init(&a, &config) == RMEC_ERROR_INVALID_PARAM);
    config = profile;
    config.stop_bits = 3;
    CHECK(rmec_uart_async_init(&a, &config) == RMEC_ERROR_INVALID_PARAM);
    config = profile;
    config.parity = (rmec_uart_parity_t)3;
    CHECK(rmec_uart_async_init(&a, &config) == RMEC_ERROR_INVALID_PARAM);
    config = profile;
    config.data_bits = 9;
    CHECK(rmec_uart_async_init(&a, &config) == RMEC_ERROR_NOT_SUPPORTED);
    config.data_bits = 6;
    CHECK(rmec_uart_async_init(&a, &config) == RMEC_ERROR_INVALID_PARAM);
    config = profile;
    config.directions = RMEC_UART_ASYNC_RX | RMEC_UART_ASYNC_TX;
    CHECK(rmec_uart_async_init(&a, &config) == RMEC_ERROR_NOT_SUPPORTED);
    config.directions = RMEC_UART_ASYNC_TX;
    config.rx_idle = false;
    CHECK(rmec_uart_async_init(&alias, &config) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(rmec_uart_async_init(&b, &profile) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(hw_a.phases == 0U && hw_b.phases == 0U && hw_alias.phases == 0U);

    hw_a.configure_result = RMEC_ERROR_TIMEOUT;
    CHECK(rmec_uart_async_init(&a, &profile) == RMEC_ERROR_TIMEOUT && claim_a.owner == NULL);
    hw_a.configure_result = RMEC_OK;
    open_rx(&a, &profile);
    CHECK(rmec_uart_async_init(&alias, &config) == RMEC_ERROR_BUSY);
    CHECK(rmec_uart_async_init(&alias, &profile) == RMEC_ERROR_BUSY);
    CHECK(hw_alias.phases == 0U && claim_a.owner == &a && hw_a.irq_enabled);
    rmec_uart_async_t copy = a;
    data(&a, 0x42, 7);
    data(&copy, 0x99, 8);
    rmec_uart_async_event_t event;
    size_t received = 99;
    CHECK(rmec_uart_async_rx_drain(&a, &event, 1, &received) == RMEC_OK && received == 1U);
    CHECK(event.byte == 0x42);
    CHECK(rmec_uart_async_rx_drain(&copy, &event, 1, &received) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(received == 0U);
    rmec_uart_async_status_t snapshot;
    CHECK(rmec_uart_async_get_status(&copy, &snapshot) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_uart_async_stop(&copy) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(hw_a.irq_enabled && claim_a.owner == &a);
    config = profile;
    config.rx_idle = false;
    config.baud_rate = 921600;
    config.data_bits = 7;
    config.stop_bits = 1;
    config.parity = RMEC_UART_PARITY_NONE;
    open_rx(&b, &config);
    CHECK(claim_b.owner == &b && !status_of(&b).capabilities.rx_idle);
    data(&a, 0xff, 10);
    data(&b, 0xff, 20);
    idle(&b, 21);
    gap(&a, RMEC_UART_ASYNC_GAP_OVERRUN, 1, true, 11);
    rmec_uart_async_event_t out[2];
    size_t count;
    CHECK(rmec_uart_async_rx_drain(&b, out, 2, &count) == RMEC_OK && count == 1);
    check_event(&out[0], RMEC_UART_ASYNC_DATA, 20, 1, 0x7f);
    CHECK(rmec_uart_async_rx_drain(&a, out, 2, &count) == RMEC_OK && count == 1);
    check_event(&out[0], RMEC_UART_ASYNC_GAP, 11, 2, 0);
    CHECK(out[0].known_dropped == 2U && out[0].unknown_loss);
    CHECK(status_of(&b).rx_gaps == 0U && hw_b.irq_enabled);
    CHECK(rmec_uart_async_stop(&a) == RMEC_OK);
    CHECK(rmec_uart_async_init(&alias, &profile) == RMEC_ERROR_BUSY);
    copy = a;
    CHECK(rmec_uart_async_start(&copy) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_uart_async_deinit(&copy) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(claim_a.owner == &a);
    CHECK(rmec_uart_async_deinit(&a) == RMEC_OK);
    CHECK(rmec_uart_async_init(&copy, &profile) == RMEC_ERROR_NOT_INITIALIZED);
    open_rx(&alias, &profile);
    CHECK(rmec_uart_async_deinit(&copy) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_uart_async_init(&copy, &profile) == RMEC_ERROR_BUSY);
    CHECK(claim_a.owner == &alias && hw_b.irq_enabled);
}

static void stream(void)
{
    open_rx(&a, &profile);
    data(&a, 0x80, UINT32_MAX);
    data(&a, 0x81, 0);
    idle(&a, 1);
    rmec_uart_async_event_t out[5];
    memset(out, 0x79, sizeof(out));
    uint8_t sentinel[sizeof(out[0])];
    memcpy(sentinel, &out[1], sizeof(sentinel));
    size_t count;
    CHECK(rmec_uart_async_rx_drain(&a, NULL, 0, &count) == RMEC_OK && count == 0);
    CHECK(rmec_uart_async_rx_drain(&a, out, 1, &count) == RMEC_OK && count == 1);
    check_event(&out[0], RMEC_UART_ASYNC_DATA, UINT32_MAX, 1, 0x80);
    CHECK(status_of(&a).rx_pending_bytes == 1U);
    CHECK(status_of(&a).rx_idle_pending == true);
    CHECK(memcmp(&out[1], sentinel, sizeof(sentinel)) == 0);
    data(&a, 0x82, 2);
    data(&a, 0x83, 3);
    CHECK(rmec_uart_async_rx_drain(&a, out, 5, &count) == RMEC_OK && count == 4);
    check_event(&out[0], RMEC_UART_ASYNC_DATA, 0, 1, 0x81);
    CHECK(out[0].timestamp_ms - UINT32_MAX == 1U);
    check_event(&out[1], RMEC_UART_ASYNC_IDLE, 1, 1, 0);
    check_event(&out[2], RMEC_UART_ASYNC_DATA, 2, 1, 0x82);
    check_event(&out[3], RMEC_UART_ASYNC_DATA, 3, 1, 0x83);
    CHECK(memcmp(&out[4], sentinel, sizeof(sentinel)) == 0);
    CHECK(status_of(&a).rx_high_water == 3U);
    CHECK(status_of(&a).rx_pending_bytes == 0U);
    CHECK(status_of(&a).rx_idle_pending == false);

    gap(&a, RMEC_UART_ASYNC_GAP_FRAMING, 1, false, 4);
    CHECK(rmec_uart_async_rx_drain(&a, NULL, 0, &count) == RMEC_OK && count == 0);
    data(&a, 1, 5);
    idle(&a, 6);
    gap(&a, RMEC_UART_ASYNC_GAP_NOISE | RMEC_UART_ASYNC_GAP_PARITY |
                RMEC_UART_ASYNC_GAP_AMBIGUOUS,
        0, true, 7);
    data(&a, 2, 8);
    idle(&a, 9);
    CHECK(rmec_uart_async_rx_drain(&a, out, 5, &count) == RMEC_OK && count == 3);
    check_event(&out[0], RMEC_UART_ASYNC_GAP, 7, 3, 0);
    CHECK(out[0].gap_reasons == (RMEC_UART_ASYNC_GAP_FRAMING | RMEC_UART_ASYNC_GAP_NOISE |
                                RMEC_UART_ASYNC_GAP_PARITY | RMEC_UART_ASYNC_GAP_AMBIGUOUS));
    CHECK(out[0].known_dropped == 2U && out[0].unknown_loss);
    check_event(&out[1], RMEC_UART_ASYNC_DATA, 8, 3, 2);
    check_event(&out[2], RMEC_UART_ASYNC_IDLE, 9, 3, 0);
    const rmec_uart_async_status_t status = status_of(&a);
    CHECK(status.rx_gaps == 2U && status.rx_known_dropped == 2U);
    CHECK(status.gap_counts.framing == 1U && status.gap_counts.noise == 1U);
    CHECK(status.gap_counts.parity == 1U && status.gap_counts.ambiguous == 1U);
    CHECK(status.rx_unknown_loss_events == 1U);
}

static void overflow(void)
{
    rmec_uart_async_profile_t config = profile;
    config.rx_idle = false;
    open_rx(&b, &config);
    for (uint32_t index = 0; index < 512U; ++index) {
        data(&b, (uint8_t)index, index);
    }
    rmec_uart_async_status_t status = status_of(&b);
    CHECK(status.rx_high_water == 511U && status.rx_known_dropped == 512U);
    CHECK(status.rx_gaps == 1U && status.gap_counts.overflow == 1U);
    rmec_uart_async_event_t out[2];
    size_t count;
    CHECK(rmec_uart_async_rx_drain(&b, out, 2, &count) == RMEC_OK && count == 1);
    check_event(&out[0], RMEC_UART_ASYNC_GAP, 511, 2, 0);
    CHECK(out[0].gap_reasons == RMEC_UART_ASYNC_GAP_OVERFLOW);
    CHECK(out[0].known_dropped == 512U && !out[0].unknown_loss);
    data(&b, 9, 512);
    CHECK(rmec_uart_async_rx_drain(&b, out, 2, &count) == RMEC_OK && count == 1);
    check_event(&out[0], RMEC_UART_ASYNC_DATA, 512, 2, 9);

    for (uint32_t index = 0; index < 511U; ++index) {
        data(&b, (uint8_t)index, 513U + index);
    }
    static rmec_uart_async_event_t batch[384];
    CHECK(rmec_uart_async_rx_drain(&b, batch, 384, &count) == RMEC_OK && count == 384);
    for (uint32_t index = 0; index < 384U; ++index) {
        check_event(&batch[index], RMEC_UART_ASYNC_DATA, 513U + index, 2, (uint8_t)index);
    }
    CHECK(rmec_uart_async_rx_drain(&b, batch, 384, &count) == RMEC_OK && count == 127);
    for (uint32_t index = 0; index < 127U; ++index) {
        check_event(&batch[index], RMEC_UART_ASYNC_DATA, 897U + index, 2, (uint8_t)(384U + index));
    }

    open_rx(&alias, &profile);
    data(&alias, 8, 1);
    idle(&alias, 2);
    CHECK(rmec_uart_async_rx_drain(&alias, out, 2, &count) == RMEC_OK && count == 1);
    CHECK(out[0].type == RMEC_UART_ASYNC_GAP && out[0].known_dropped == 1U);
    CHECK(status_of(&alias).rx_high_water == 1U);
}

static void inject_gap(void)
{
    rmec_uart_async_isr_gap(&a, RMEC_UART_ASYNC_GAP_OVERRUN, 1, true, 22);
    rmec_uart_async_isr_data(&a, 0x23, 23);
}

static void inject_terminal_fault(void)
{
    hw_a.irq_enabled = false;
    rmec_uart_async_isr_fault(&a, 0, 0, true, 24);
    rmec_uart_async_isr_fault(&a, RMEC_UART_ASYNC_GAP_NOISE, 4, false, 25);
    rmec_uart_async_isr_data(&a, 0x26, 26);
}

static void lose_claim(void)
{
    claim_a.owner = &alias;
}

static void replace_single_slot(void)
{
    rmec_uart_async_isr_gap(&alias, RMEC_UART_ASYNC_GAP_FRAMING, 1U, false, 31U);
    rmec_uart_async_isr_data(&alias, 0x32U, 32U);
}

static void interleave(void)
{
    /* An IRQ can reuse a one-slot ring before the caller sees the last event. */
    open_rx(&alias, &profile);
    idle(&alias, 30U);
    rmec_uart_async_event_t out[4];
    out[0] = (rmec_uart_async_event_t){.gap_reasons = 9U, .known_dropped = 3U, .unknown_loss = true};
    out[1].timestamp_ms = 99U;
    size_t count = 99;
    after_unlock = replace_single_slot;
    CHECK(rmec_uart_async_rx_drain(&alias, out, 1, &count) == RMEC_OK && count == 1);
    check_event(&out[0], RMEC_UART_ASYNC_IDLE, 30, 1, 0);
    CHECK(out[1].timestamp_ms == 99U && status_of(&alias).rx_generation == 2U);
    CHECK(rmec_uart_async_rx_drain(&alias, out, 4, &count) == RMEC_OK && count == 2);
    check_event(&out[0], RMEC_UART_ASYNC_GAP, 31, 2, 0);
    CHECK(out[0].gap_reasons == RMEC_UART_ASYNC_GAP_FRAMING && out[0].known_dropped == 1U);
    check_event(&out[1], RMEC_UART_ASYNC_DATA, 32, 2, 0x32);
    CHECK(rmec_uart_async_stop(&alias) == RMEC_OK);
    CHECK(rmec_uart_async_deinit(&alias) == RMEC_OK);

    /* A claim lost between two pops must leave the second slot untouched. */
    open_rx(&a, &profile);
    data(&a, 0x18, 18);
    data(&a, 0x19, 19);
    out[1].timestamp_ms = 99U;
    after_unlock = lose_claim;
    CHECK(rmec_uart_async_rx_drain(&a, out, 4, &count) == RMEC_ERROR_NOT_INITIALIZED && count == 1);
    check_event(&out[0], RMEC_UART_ASYNC_DATA, 18, 1, 0x18);
    CHECK(out[1].timestamp_ms == 99U);
    claim_a.owner = &a;
    CHECK(rmec_uart_async_rx_drain(&a, out, 4, &count) == RMEC_OK && count == 1);
    check_event(&out[0], RMEC_UART_ASYNC_DATA, 19, 1, 0x19);

    data(&a, 0x20, 20);
    data(&a, 0x21, 21);
    after_unlock = inject_gap;
    CHECK(rmec_uart_async_rx_drain(&a, out, 4, &count) == RMEC_OK && count == 3);
    check_event(&out[0], RMEC_UART_ASYNC_DATA, 20, 1, 0x20);
    check_event(&out[1], RMEC_UART_ASYNC_GAP, 22, 2, 0);
    CHECK(out[1].known_dropped == 2U && out[1].unknown_loss);
    check_event(&out[2], RMEC_UART_ASYNC_DATA, 23, 2, 0x23);

    data(&a, 0x23, 23);
    after_unlock = inject_terminal_fault;
    CHECK(rmec_uart_async_rx_drain(&a, out, 1, &count) == RMEC_OK && count == 1);
    check_event(&out[0], RMEC_UART_ASYNC_DATA, 23, 2, 0x23);
    rmec_uart_async_status_t status = status_of(&a);
    CHECK(status.state == RMEC_UART_ASYNC_FAULTED && status.rx_generation == 3U);
    CHECK(status.fault_status == RMEC_ERROR_HARDWARE && status.gap_counts.hardware == 1U);
    CHECK(status.gap_counts.noise == 0U);
    CHECK(rmec_uart_async_rx_drain(&a, NULL, 0, &count) == RMEC_OK && count == 0);
    CHECK(rmec_uart_async_rx_drain(&a, out, 4, &count) == RMEC_ERROR_HARDWARE && count == 1);
    check_event(&out[0], RMEC_UART_ASYNC_GAP, 24, 3, 0);
    CHECK(out[0].gap_reasons == RMEC_UART_ASYNC_GAP_HARDWARE);
    CHECK(rmec_uart_async_rx_drain(&a, out, 4, &count) == RMEC_ERROR_HARDWARE && count == 0);

    CHECK(rmec_uart_async_stop(&a) == RMEC_OK);
    CHECK(rmec_uart_async_deinit(&a) == RMEC_OK);
    open_rx(&a, &profile);
    data(&a, 0x23, 23);
    after_unlock = inject_terminal_fault;
    CHECK(rmec_uart_async_rx_drain(&a, out, 4, &count) == RMEC_ERROR_HARDWARE && count == 2);
    check_event(&out[0], RMEC_UART_ASYNC_DATA, 23, 4, 0x23);
    check_event(&out[1], RMEC_UART_ASYNC_GAP, 24, 5, 0);

    in_isr = true;
    CHECK(rmec_uart_async_get_status(&a, &status) == RMEC_ERROR_BUSY);
    CHECK(rmec_uart_async_stop(&a) == RMEC_ERROR_BUSY);
    CHECK(rmec_uart_async_rx_drain(&a, out, 4, &count) == RMEC_ERROR_BUSY && count == 0);
    in_isr = false;
    scheduler_paused = true;
    CHECK(rmec_uart_async_deinit(&a) == RMEC_ERROR_BUSY);
    scheduler_paused = false;
    interrupt_mask = 1;
    CHECK(rmec_uart_async_init(&a, &profile) == RMEC_ERROR_BUSY);
    data(&a, 0, 0);
    CHECK(interrupt_mask == 1U);
    interrupt_mask = 0;
    CHECK(rmec_uart_async_rx_drain(&a, NULL, 1, &count) == RMEC_ERROR_INVALID_PARAM && count == 0);
    CHECK(rmec_uart_async_rx_drain(&a, out, 4, NULL) == RMEC_ERROR_INVALID_PARAM);
}

static void recovery(void)
{
    hw_a.configure_result = RMEC_ERROR_HARDWARE;
    CHECK(rmec_uart_async_init(&a, &profile) == RMEC_ERROR_HARDWARE);
    CHECK(status_of(&a).state == RMEC_UART_ASYNC_FAULTED && claim_a.owner == &a);
    CHECK(rmec_uart_async_init(&alias, &profile) == RMEC_ERROR_BUSY);
    CHECK(rmec_uart_async_init(&a, &profile) == RMEC_ERROR_BUSY);
    CHECK(claim_a.owner == &a && status_of(&a).fault_status == RMEC_ERROR_HARDWARE);
    CHECK(rmec_uart_async_stop(&a) == RMEC_OK);
    CHECK(rmec_uart_async_deinit(&a) == RMEC_OK);

    hw_a.configure_result = RMEC_OK;
    CHECK(rmec_uart_async_init(&a, &profile) == RMEC_OK);
    hw_a.prepare_result = RMEC_ERROR_TIMEOUT;
    CHECK(rmec_uart_async_start(&a) == RMEC_ERROR_TIMEOUT && !hw_a.irq_enabled);
    CHECK(status_of(&a).state == RMEC_UART_ASYNC_STOPPED && status_of(&a).run_generation == 0U);
    hw_a.prepare_result = RMEC_ERROR_HARDWARE;
    CHECK(rmec_uart_async_start(&a) == RMEC_ERROR_HARDWARE && !hw_a.irq_enabled);
    CHECK(status_of(&a).state == RMEC_UART_ASYNC_FAULTED && status_of(&a).run_generation == 0U);
    CHECK(rmec_uart_async_start(&a) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_uart_async_stop(&a) == RMEC_OK);
    hw_a.release_result = RMEC_ERROR_TIMEOUT;
    CHECK(rmec_uart_async_deinit(&a) == RMEC_ERROR_TIMEOUT);
    CHECK(claim_a.owner == &a && status_of(&a).fault_status == RMEC_ERROR_HARDWARE);
    CHECK(rmec_uart_async_init(&alias, &profile) == RMEC_ERROR_BUSY);
    hw_a.release_result = RMEC_OK;
    CHECK(rmec_uart_async_deinit(&a) == RMEC_OK && claim_a.owner == NULL);

    hw_a.prepare_result = RMEC_OK;
    hw_a.now = UINT32_MAX;
    hw_a.fault_on_enable = true;
    open_rx(&a, &profile);
    rmec_uart_async_event_t event;
    size_t count;
    CHECK(rmec_uart_async_rx_drain(&a, &event, 1, &count) == RMEC_ERROR_HARDWARE && count == 1);
    check_event(&event, RMEC_UART_ASYNC_GAP, UINT32_MAX, 2, 0);
    CHECK(event.gap_reasons == (RMEC_UART_ASYNC_GAP_HARDWARE | RMEC_UART_ASYNC_GAP_NOISE));
    CHECK(event.known_dropped == 1U);
    CHECK(rmec_uart_async_stop(&a) == RMEC_OK);
    CHECK(rmec_uart_async_deinit(&a) == RMEC_OK);

    hw_a.fault_on_enable = false;
    hw_a.now = 0;
    open_rx(&a, &profile);
    data(&a, 3, 0);
    hw_a.stop_result = RMEC_ERROR_TIMEOUT;
    CHECK(rmec_uart_async_stop(&a) == RMEC_ERROR_TIMEOUT && claim_a.owner == &a);
    CHECK(status_of(&a).fault_status == RMEC_ERROR_TIMEOUT);
    CHECK(rmec_uart_async_start(&a) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_uart_async_rx_drain(&a, &event, 1, &count) == RMEC_ERROR_HARDWARE && count == 1);
    check_event(&event, RMEC_UART_ASYNC_GAP, 0, 4, 0);
    CHECK(event.known_dropped == 1U && event.unknown_loss);
    hw_a.stop_result = RMEC_OK;
    CHECK(rmec_uart_async_stop(&a) == RMEC_OK);
    CHECK(rmec_uart_async_deinit(&a) == RMEC_OK);

    open_rx(&a, &profile);
    hw_a.fault_before_stop_mask = true;
    CHECK(rmec_uart_async_stop(&a) == RMEC_OK);
    CHECK(status_of(&a).state == RMEC_UART_ASYNC_FAULTED);
    CHECK(rmec_uart_async_rx_drain(&a, &event, 1, &count) == RMEC_ERROR_HARDWARE && count == 1);
    check_event(&event, RMEC_UART_ASYNC_GAP, 0, 6, 0);
    CHECK(event.gap_reasons == (RMEC_UART_ASYNC_GAP_HARDWARE | RMEC_UART_ASYNC_GAP_PARITY));
    hw_a.fault_before_stop_mask = false;
    CHECK(rmec_uart_async_stop(&a) == RMEC_OK);
    CHECK(rmec_uart_async_deinit(&a) == RMEC_OK);

    CHECK(rmec_uart_async_init(&a, &profile) == RMEC_OK);
    hw_a.release_result = RMEC_ERROR_TIMEOUT;
    CHECK(rmec_uart_async_deinit(&a) == RMEC_ERROR_TIMEOUT);
    CHECK(status_of(&a).state == RMEC_UART_ASYNC_FAULTED);
    CHECK(status_of(&a).fault_status == RMEC_ERROR_TIMEOUT && claim_a.owner == &a);
    hw_a.release_result = RMEC_OK;
    CHECK(rmec_uart_async_deinit(&a) == RMEC_OK);
    open_rx(&alias, &profile);
}

int main(int argc, char *argv[])
{
    static const struct {
        const char *name;
        void (*test)(void);
    } suites[] = {
        {"lifecycle", lifecycle}, {"claims", claims},         {"stream", stream},
        {"overflow", overflow},   {"interleave", interleave}, {"recovery", recovery},
    };
    CHECK(argc == 2);
    for (size_t index = 0; index < sizeof(suites) / sizeof(suites[0]); ++index) {
        if (strcmp(argv[1], suites[index].name) == 0) {
            suites[index].test();
            return EXIT_SUCCESS;
        }
    }
    return EXIT_FAILURE;
}
