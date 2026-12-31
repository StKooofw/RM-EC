#include "check.h"
#include "rmec_rs485_backend.h"

typedef struct {
    bool claimed;
    bool fail_claim;
    bool fail_start;
    bool fail_isolation;
    bool running;
    rmec_rs485_sample_t sample;
    uint8_t bytes[RMEC_RS485_TX_CAPACITY];
    size_t count;
    rmec_rs485_rx_event_t rx;
    bool rx_ready;
} fake_t;

typedef struct { fake_t *device; } hardware_t;

static fake_t *device(const void *hardware)
{
    return ((const hardware_t *)hardware)->device;
}

static rmec_status_t claim(const void *hardware)
{
    fake_t *hw = device(hardware);
    if (hw->fail_claim) { return RMEC_ERROR_HARDWARE; }
    if (hw->claimed) { return RMEC_ERROR_BUSY; }
    hw->claimed = true;
    return RMEC_OK;
}

static void release(const void *hardware) { device(hardware)->claimed = false; }

static rmec_status_t start(const void *hardware, bool enable_tx, bool *rolled_back)
{
    fake_t *hw = device(hardware);
    if (hw->fail_start) {
        *rolled_back = !hw->fail_isolation;
        return RMEC_ERROR_HARDWARE;
    }
    hw->sample = (rmec_rs485_sample_t){.link = {RMEC_RS485_DE_LOW, true},
                                      .tx_ready = enable_tx, .tc = true};
    hw->running = true;
    return RMEC_OK;
}

static rmec_status_t quiesce(const void *hardware, rmec_rs485_link_t *link)
{
    fake_t *hw = device(hardware);
    *link = (rmec_rs485_link_t){.de = hw->fail_isolation ? RMEC_RS485_DE_HIGH : RMEC_RS485_DE_LOW};
    if (hw->fail_isolation) { return RMEC_ERROR_HARDWARE; }
    hw->running = false;
    hw->rx_ready = false;
    return RMEC_OK;
}

static rmec_rs485_sample_t sample(const void *hardware) { return device(hardware)->sample; }

static uint32_t write_byte(const void *hardware, uint8_t byte, bool flush_rx)
{
    fake_t *hw = device(hardware);
    CHECK(hw->running && hw->count < sizeof(hw->bytes));
    if (flush_rx) { hw->rx_ready = false; }
    hw->bytes[hw->count++] = byte;
    hw->sample.tc = false;
    hw->sample.link.de = RMEC_RS485_DE_HIGH;
    return 0U;
}

static rmec_status_t receive(const void *hardware, bool tx_enabled, rmec_rs485_rx_event_t *event)
{
    (void)tx_enabled;
    fake_t *hw = device(hardware);
    if (!hw->rx_ready) { return RMEC_ERROR_BUSY; }
    event->gap = hw->rx.gap;
    event->byte = hw->rx.byte;
    hw->rx_ready = false;
    return RMEC_OK;
}

static const rmec_rs485_backend_t ops = {claim, release, start, quiesce, sample, write_byte, receive};

static void finish_wire(fake_t *hw)
{
    hw->sample.tc = true;
    hw->sample.link.de = RMEC_RS485_DE_LOW;
}

static void check_gap(rmec_rs485_async_t *port, uint32_t gap, uint32_t generation)
{
    rmec_rs485_rx_event_t event;
    CHECK(rmec_rs485_async_receive(port, &event) == RMEC_OK);
    CHECK(event.gap == gap && event.generation == generation);
}

static void lifecycle_and_isolation(void)
{
    fake_t a = {0}, b = {0};
    hardware_t hw_a = {&a}, alias_a = {&a}, hw_b = {&b};
    const rmec_rs485_binding_t bind_a = {&ops, &hw_a, 2U};
    const rmec_rs485_binding_t bind_alias = {&ops, &alias_a, 2U};
    const rmec_rs485_binding_t bind_b = {&ops, &hw_b, 2U};
    const rmec_rs485_binding_t invalid = {&ops, &hw_a, 0U};
    rmec_rs485_async_t one = {0}, two = {0}, conflict = {0};
    rmec_rs485_ticket_t first, second;
    uint8_t data[] = {0xa5, 0x5a};

    CHECK(rmec_rs485_async_init(&one, &invalid) == RMEC_ERROR_INVALID_PARAM);
    a.fail_claim = true;
    CHECK(rmec_rs485_async_init(&one, &bind_a) == RMEC_ERROR_HARDWARE);
    CHECK(one.state == RMEC_RS485_UNINITIALIZED && !a.claimed);
    a.fail_claim = false;
    CHECK(rmec_rs485_async_init(&one, &bind_a) == RMEC_OK);
    CHECK(rmec_rs485_async_init(&one, &bind_a) == RMEC_ERROR_BUSY);
    CHECK(rmec_rs485_async_init(&conflict, &bind_alias) == RMEC_ERROR_BUSY);
    CHECK(rmec_rs485_async_init(&two, &bind_b) == RMEC_OK);

    a.fail_start = true;
    CHECK(rmec_rs485_async_start(&one, true) == RMEC_ERROR_HARDWARE);
    CHECK(one.state == RMEC_RS485_STOPPED && a.claimed && one.generation == 0U);
    a.fail_start = false;
    CHECK(rmec_rs485_async_start(&one, false) == RMEC_OK);
    CHECK(rmec_rs485_async_start(&one, true) == RMEC_ERROR_BUSY);
    CHECK(rmec_rs485_async_submit(&one, data, sizeof(data), 0U, 10U, &first) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(rmec_rs485_async_stop(&one, 0U) == RMEC_OK);
    CHECK(rmec_rs485_async_stop(&one, 0U) == RMEC_OK);
    check_gap(&one, RMEC_RS485_GAP_START | RMEC_RS485_GAP_STOP, 1U);
    CHECK(rmec_rs485_async_init(&conflict, &bind_alias) == RMEC_ERROR_BUSY);
    CHECK(rmec_rs485_async_start(&one, true) == RMEC_OK);
    CHECK(rmec_rs485_async_start(&two, true) == RMEC_OK);
    check_gap(&one, RMEC_RS485_GAP_START, 2U);
    check_gap(&two, RMEC_RS485_GAP_START, 1U);

    CHECK(rmec_rs485_async_submit(&one, data, sizeof(data), 0U, INT32_MAX, &first) == RMEC_OK);
    data[0] = 0x42;
    CHECK(rmec_rs485_async_submit(&two, data, 1U, 0U, 15U, &second) == RMEC_OK);
    data[1] = 0x43;
    CHECK(rmec_rs485_async_submit(&one, data, 1U, 0U, 15U, &second) == RMEC_ERROR_BUSY);
    CHECK(rmec_rs485_async_submit(&two, data, 1U, 0U, UINT32_MAX, &second) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_rs485_async_service(&one, 0U) == RMEC_OK);
    CHECK(a.count == 1U && a.bytes[0] == 0xa5 && b.count == 0U);
    CHECK(rmec_rs485_async_service(&two, 0U) == RMEC_OK);
    CHECK(b.count == 1U && b.bytes[0] == 0x42);
    CHECK(rmec_rs485_async_service(&one, 0U) == RMEC_OK);
    CHECK(a.count == 2U && a.bytes[1] == 0x5a);

    rmec_rs485_tx_result_t result;
    CHECK(rmec_rs485_async_take_result(&one, &result) == RMEC_ERROR_BUSY);
    finish_wire(&a);
    CHECK(rmec_rs485_async_stop(&one, 1U) == RMEC_OK);
    CHECK(rmec_rs485_async_deinit(&one) == RMEC_ERROR_BUSY);
    CHECK(rmec_rs485_async_start(&one, true) == RMEC_ERROR_BUSY);
    CHECK(rmec_rs485_async_take_result(&one, &result) == RMEC_OK);
    CHECK(result.ticket.generation == first.generation && result.ticket.request == first.request);
    CHECK(result.outcome == RMEC_RS485_TX_COMPLETE && result.end_requested == RMEC_RS485_END_NONE);
    CHECK(result.loaded == 2U && result.tc_prefix == 2U && result.rx_turnaround_observed);
    CHECK(rmec_rs485_async_take_result(&one, &result) == RMEC_ERROR_BUSY);
    CHECK(b.running && b.claimed && rmec_rs485_async_take_result(&two, &result) == RMEC_ERROR_BUSY);
    CHECK(rmec_rs485_async_deinit(&one) == RMEC_OK);
    CHECK(rmec_rs485_async_init(&conflict, &bind_alias) == RMEC_OK);
    CHECK(rmec_rs485_async_deinit(&conflict) == RMEC_OK);
    finish_wire(&b);
    CHECK(rmec_rs485_async_cancel(&two, second, 1U) == RMEC_OK);
    CHECK(rmec_rs485_async_cancel(&two, second, 1U) == RMEC_ERROR_BUSY);
    CHECK(rmec_rs485_async_take_result(&two, &result) == RMEC_OK);
    CHECK(result.ticket.generation == second.generation && result.ticket.request == second.request);
    CHECK(result.outcome == RMEC_RS485_TX_COMPLETE && result.end_requested == RMEC_RS485_END_NONE);
    CHECK(rmec_rs485_async_cancel(&two, second, 1U) == RMEC_ERROR_INVALID_PARAM);
    check_gap(&two, RMEC_RS485_GAP_TX, 1U);
    b.rx = (rmec_rs485_rx_event_t){.byte = 0x19};
    b.rx_ready = true;
    rmec_rs485_rx_event_t event;
    CHECK(rmec_rs485_async_receive(&two, &event) == RMEC_OK && event.byte == 0x19 && event.gap == 0U);
    CHECK(rmec_rs485_async_stop(&two, 2U) == RMEC_OK);
    CHECK(rmec_rs485_async_deinit(&two) == RMEC_OK);
}

static void interruption_and_recovery(void)
{
    fake_t hw = {0};
    hardware_t hardware = {&hw};
    const rmec_rs485_binding_t binding = {&ops, &hardware, 2U};
    rmec_rs485_async_t port = {0}, conflict = {0};
    rmec_rs485_ticket_t ticket;
    rmec_rs485_tx_result_t result;
    const uint8_t bytes[] = {1U, 2U, 3U};
    CHECK(rmec_rs485_async_init(&port, &binding) == RMEC_OK);
    CHECK(rmec_rs485_async_start(&port, true) == RMEC_OK);
    check_gap(&port, RMEC_RS485_GAP_START, 1U);

    CHECK(rmec_rs485_async_submit(&port, bytes, 1U, UINT32_MAX - 2U, 1U, &ticket) == RMEC_OK);
    CHECK(rmec_rs485_async_service(&port, UINT32_MAX - 1U) == RMEC_OK);
    CHECK(rmec_rs485_async_take_result(&port, &result) == RMEC_OK);
    CHECK(result.outcome == RMEC_RS485_TX_INTERRUPTED && result.end_requested == RMEC_RS485_END_TIMEOUT);
    CHECK(result.loaded == 0U && result.tc_prefix == 0U && hw.count == 0U);

    CHECK(rmec_rs485_async_submit(&port, bytes, 1U, UINT32_MAX, 1U, &ticket) == RMEC_OK);
    CHECK(rmec_rs485_async_service(&port, UINT32_MAX) == RMEC_OK);
    CHECK(rmec_rs485_async_service(&port, 0U) == RMEC_OK);
    CHECK(rmec_rs485_async_take_result(&port, &result) == RMEC_ERROR_BUSY);
    hw.sample.tc = true;
    CHECK(rmec_rs485_async_service(&port, 1U) == RMEC_OK);
    CHECK(rmec_rs485_async_take_result(&port, &result) == RMEC_ERROR_BUSY);
    finish_wire(&hw);
    CHECK(rmec_rs485_async_service(&port, 2U) == RMEC_OK);
    CHECK(rmec_rs485_async_take_result(&port, &result) == RMEC_OK);
    CHECK(result.outcome == RMEC_RS485_TX_COMPLETE && result.end_requested == RMEC_RS485_END_TIMEOUT);
    CHECK(result.loaded == 1U && result.tc_prefix == 1U && result.rx_turnaround_observed);
    check_gap(&port, RMEC_RS485_GAP_TX, 1U);

    CHECK(rmec_rs485_async_submit(&port, bytes, sizeof(bytes), 4U, 10U, &ticket) == RMEC_OK);
    CHECK(rmec_rs485_async_service(&port, 4U) == RMEC_OK);
    CHECK(rmec_rs485_async_cancel(&port, ticket, 4U) == RMEC_OK);
    CHECK(rmec_rs485_async_service(&port, 5U) == RMEC_OK);
    CHECK(hw.count == 2U);
    finish_wire(&hw);
    CHECK(rmec_rs485_async_service(&port, 5U) == RMEC_OK);
    CHECK(rmec_rs485_async_take_result(&port, &result) == RMEC_OK);
    CHECK(result.outcome == RMEC_RS485_TX_INTERRUPTED && result.end_requested == RMEC_RS485_END_CANCEL);
    CHECK(result.loaded == 1U && result.tc_prefix == 1U && result.rx_turnaround_observed);
    check_gap(&port, RMEC_RS485_GAP_TX, 1U);

    CHECK(rmec_rs485_async_submit(&port, bytes, sizeof(bytes), 6U, 10U, &ticket) == RMEC_OK);
    CHECK(rmec_rs485_async_service(&port, 6U) == RMEC_OK);
    finish_wire(&hw);
    CHECK(rmec_rs485_async_service(&port, 6U) == RMEC_OK);
    CHECK(rmec_rs485_async_stop(&port, 7U) == RMEC_ERROR_BUSY);
    check_gap(&port, RMEC_RS485_GAP_TX | RMEC_RS485_GAP_STOP, 1U);
    CHECK(rmec_rs485_async_stop(&port, 8U) == RMEC_ERROR_BUSY);
    rmec_rs485_rx_event_t event;
    CHECK(rmec_rs485_async_receive(&port, &event) == RMEC_ERROR_NOT_INITIALIZED);
    hw.fail_isolation = true;
    CHECK(rmec_rs485_async_service(&port, 9U) == RMEC_ERROR_HARDWARE);
    CHECK(port.state == RMEC_RS485_FAULTED);
    CHECK(rmec_rs485_async_init(&conflict, &binding) == RMEC_ERROR_BUSY);
    CHECK(rmec_rs485_async_deinit(&port) == RMEC_ERROR_BUSY);
    CHECK(rmec_rs485_async_take_result(&port, &result) == RMEC_OK);
    CHECK(result.outcome == RMEC_RS485_TX_FAULT && result.end_requested == RMEC_RS485_END_STOP);
    CHECK(result.loaded == 2U && result.tc_prefix == 1U && !result.isolation_confirmed);
    CHECK(result.link.de == RMEC_RS485_DE_HIGH && !result.rx_turnaround_observed);
    CHECK(rmec_rs485_async_take_result(&port, &result) == RMEC_ERROR_BUSY);
    check_gap(&port, RMEC_RS485_GAP_FAULT, 1U);
    CHECK(rmec_rs485_async_deinit(&port) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_rs485_async_recover_quiesce(&port) == RMEC_ERROR_HARDWARE);
    hw.fail_isolation = false;
    CHECK(rmec_rs485_async_recover_quiesce(&port) == RMEC_OK);
    CHECK(rmec_rs485_async_start(&port, true) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_rs485_async_deinit(&port) == RMEC_OK);

    CHECK(rmec_rs485_async_init(&port, &binding) == RMEC_OK);
    hw.fail_start = true;
    hw.fail_isolation = true;
    CHECK(rmec_rs485_async_start(&port, true) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_rs485_async_init(&conflict, &binding) == RMEC_ERROR_BUSY);
    check_gap(&port, RMEC_RS485_GAP_FAULT, 1U);
    hw.fail_start = false;
    hw.fail_isolation = false;
    CHECK(rmec_rs485_async_recover_quiesce(&port) == RMEC_OK);
    CHECK(rmec_rs485_async_deinit(&port) == RMEC_OK);
    CHECK(rmec_rs485_async_init(&port, &binding) == RMEC_OK);
    CHECK(rmec_rs485_async_start(&port, true) == RMEC_OK);
    CHECK(rmec_rs485_async_service(&port, 10U) == RMEC_OK && hw.count == 4U);
    CHECK(rmec_rs485_async_take_result(&port, &result) == RMEC_ERROR_BUSY);
    check_gap(&port, RMEC_RS485_GAP_START, 2U);
    CHECK(rmec_rs485_async_stop(&port, 10U) == RMEC_OK);
    CHECK(rmec_rs485_async_deinit(&port) == RMEC_OK);
}

static void stale_cancel(void)
{
    fake_t hw = {0};
    hardware_t hardware = {&hw};
    const rmec_rs485_binding_t binding = {&ops, &hardware, 2U};
    rmec_rs485_async_t port = {0};
    rmec_rs485_ticket_t old, current;
    rmec_rs485_tx_result_t result;
    const uint8_t byte = 0x56U;

    CHECK(rmec_rs485_async_init(&port, &binding) == RMEC_OK);
    CHECK(rmec_rs485_async_start(&port, true) == RMEC_OK);
    CHECK(rmec_rs485_async_submit(&port, &byte, 1U, 0U, 5U, &old) == RMEC_OK);
    rmec_rs485_async_t copy = port;
    CHECK(rmec_rs485_async_service(&copy, 0U) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_rs485_async_cancel(&copy, old, 0U) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(hw.count == 0U && hw.running);
    CHECK(rmec_rs485_async_cancel(&port, old, 0U) == RMEC_OK);
    copy = port;
    CHECK(rmec_rs485_async_take_result(&copy, &result) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_rs485_async_cancel(&port, old, 0U) == RMEC_ERROR_BUSY);
    CHECK(rmec_rs485_async_take_result(&port, &result) == RMEC_OK);
    CHECK(result.end_requested == RMEC_RS485_END_CANCEL && result.loaded == 0U);
    CHECK(rmec_rs485_async_cancel(&port, old, 0U) == RMEC_ERROR_INVALID_PARAM);

    CHECK(rmec_rs485_async_submit(&port, &byte, 1U, 1U, 5U, &current) == RMEC_OK);
    CHECK(rmec_rs485_async_cancel(&port, old, 1U) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_rs485_async_cancel(&port, current, 1U) == RMEC_OK);
    CHECK(rmec_rs485_async_take_result(&port, &result) == RMEC_OK);
    CHECK(rmec_rs485_async_stop(&port, 1U) == RMEC_OK);
    old = current;

    CHECK(rmec_rs485_async_start(&port, true) == RMEC_OK);
    CHECK(rmec_rs485_async_submit(&port, &byte, 1U, 2U, 5U, &current) == RMEC_OK);
    CHECK(current.generation != old.generation);
    CHECK(rmec_rs485_async_cancel(&port, old, 2U) == RMEC_ERROR_INVALID_PARAM);
    old.request = current.request;
    CHECK(rmec_rs485_async_cancel(&port, old, 2U) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_rs485_async_service(&port, 2U) == RMEC_OK && hw.count == 1U);
    finish_wire(&hw);
    CHECK(rmec_rs485_async_cancel(&port, current, 2U) == RMEC_OK);
    CHECK(rmec_rs485_async_cancel(&port, current, 2U) == RMEC_ERROR_BUSY);
    CHECK(rmec_rs485_async_take_result(&port, &result) == RMEC_OK);
    CHECK(result.outcome == RMEC_RS485_TX_COMPLETE && result.end_requested == RMEC_RS485_END_NONE);
    CHECK(rmec_rs485_async_cancel(&port, current, 2U) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_rs485_async_stop(&port, 2U) == RMEC_OK);
    CHECK(rmec_rs485_async_deinit(&port) == RMEC_OK);
}

int main(void)
{
    lifecycle_and_isolation();
    interruption_and_recovery();
    stale_cancel();
    return EXIT_SUCCESS;
}
