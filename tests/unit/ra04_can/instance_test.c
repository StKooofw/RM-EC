#include "check.h"
#include "rmec_can_backend.h"

typedef struct {
    rmec_status_t start_result, enqueue_result;
    rmec_can_hw_tx_t tx, on_abort;
    unsigned int events, starts, stops, posts, aborts;
    bool quiet, rx_ready;
    rmec_can_frame_t rx, posted;
} mock_t;

static rmec_status_t start(void *ctx, const rmec_can_config_t *config)
{
    mock_t *mock = ctx;
    CHECK(config->filter_mask == 0x7f0U);
    ++mock->starts;
    return mock->start_result;
}

static bool quiesce(void *ctx)
{
    mock_t *mock = ctx;
    ++mock->stops;
    if (mock->quiet) { mock->rx_ready = false; }
    return mock->quiet;
}

static unsigned int events(void *ctx)
{
    mock_t *mock = ctx;
    const unsigned int result = mock->events;
    mock->events = 0;
    return result;
}

static rmec_status_t receive(void *ctx, rmec_can_frame_t *frame)
{
    mock_t *mock = ctx;
    if (!mock->rx_ready) { return RMEC_ERROR_BUSY; }
    *frame = mock->rx;
    mock->rx_ready = false;
    return RMEC_OK;
}

static rmec_status_t enqueue(void *ctx, const rmec_can_frame_t *frame)
{
    mock_t *mock = ctx;
    if (mock->enqueue_result != RMEC_OK) { return mock->enqueue_result; }
    ++mock->posts;
    mock->posted = *frame;
    mock->tx = RMEC_CAN_HW_PENDING;
    return RMEC_OK;
}

static rmec_can_hw_tx_t tx_state(void *ctx) { return ((mock_t *)ctx)->tx; }

static void abort_tx(void *ctx)
{
    mock_t *mock = ctx;
    ++mock->aborts;
    mock->tx = mock->on_abort;
}

static const rmec_can_backend_t ops = {start, quiesce, events, receive, enqueue, tx_state, abort_tx};
static const rmec_can_config_t active = {.filter_id = 0x200, .filter_mask = 0x7f0, .mode = RMEC_CAN_ACTIVE};
static const rmec_can_config_t silent = {.filter_id = 0x200, .filter_mask = 0x7f0};

static rmec_can_tx_result_t take(rmec_can_instance_t *dev, rmec_can_ticket_t ticket)
{
    rmec_can_tx_result_t result;
    CHECK(rmec_can_instance_take_tx(dev, &result) == RMEC_OK);
    CHECK(result.ticket.generation == ticket.generation && result.ticket.request == ticket.request);
    CHECK(rmec_can_instance_take_tx(dev, &result) == RMEC_ERROR_BUSY);
    return result;
}

static void copied_instance_cannot_control_owner(void)
{
    rmec_can_instance_t dev = {0}, rival = {0};
    rmec_can_claim_t owner = {0};
    mock_t mock = {.quiet = true};
    const rmec_can_binding_t binding = {&owner, &ops, &mock};
    const rmec_can_frame_t frame = {.id = 0x200, .length = 1};
    rmec_can_ticket_t ticket;
    rmec_can_rx_result_t rx;
    rmec_can_tx_result_t result;

    CHECK(rmec_can_instance_init(&dev, &binding) == RMEC_OK);
    rmec_can_instance_t stale = dev;
    rmec_can_diagnostics_t diagnostics = {.generation = 99U};
    CHECK(rmec_can_instance_deinit(&stale) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_can_instance_init(&rival, &binding) == RMEC_ERROR_BUSY);
    CHECK(rmec_can_instance_start(&stale, &active) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_can_instance_diagnostics(&stale, &diagnostics) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(diagnostics.generation == 99U && mock.starts == 0U);
    CHECK(rmec_can_instance_start(&dev, &active) == RMEC_OK);
    rmec_can_instance_t copy = dev;
    CHECK(rmec_can_instance_submit(&copy, &frame, 0U, 10U, &ticket) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_can_instance_submit(&dev, &frame, 0U, 10U, &ticket) == RMEC_OK);
    copy = dev;
    mock.rx_ready = true;
    CHECK(rmec_can_instance_receive(&copy, &rx) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_can_instance_service(&copy, 1U) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_can_instance_cancel(&copy, ticket, 1U) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_can_instance_stop(&copy) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(mock.rx_ready && !mock.posts && !mock.stops && !mock.aborts);
    CHECK(rmec_can_instance_receive(&dev, &rx) == RMEC_OK);
    CHECK(rmec_can_instance_service(&dev, 1U) == RMEC_OK && mock.posts == 1U);
    mock.tx = RMEC_CAN_HW_SENT;
    CHECK(rmec_can_instance_service(&dev, 2U) == RMEC_OK);
    copy = dev;
    CHECK(rmec_can_instance_take_tx(&copy, &result) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(take(&dev, ticket).link_ack);
    CHECK(rmec_can_instance_stop(&dev) == RMEC_OK);
    CHECK(rmec_can_instance_deinit(&dev) == RMEC_OK);
    CHECK(rmec_can_instance_init(&rival, &binding) == RMEC_OK);
    CHECK(rmec_can_instance_deinit(&stale) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_can_claim_owned(&owner, &rival));
    CHECK(rmec_can_instance_deinit(&rival) == RMEC_OK);
}

static void lifecycle_and_isolation(void)
{
    rmec_can_instance_t a = {0}, b = {0}, conflict = {0};
    rmec_can_claim_t owners[2] = {0};
    mock_t physical[2] = {{.quiet = true, .start_result = RMEC_ERROR_TIMEOUT}, {.quiet = true}};
    const rmec_can_binding_t first = {&owners[0], &ops, &physical[0]};
    const rmec_can_binding_t alias = {&owners[0], &ops, &physical[0]};
    const rmec_can_binding_t second = {&owners[1], &ops, &physical[1]};
    rmec_can_frame_t frame = {.id = 0x201, .length = 8, .data = {0x41}};
    rmec_can_diagnostics_t diag;
    rmec_can_ticket_t one, two;
    rmec_can_rx_result_t rx;
    CHECK(rmec_can_instance_init(&a, &first) == RMEC_OK);
    CHECK(rmec_can_instance_init(&conflict, &alias) == RMEC_ERROR_BUSY && physical[0].starts == 0);
    CHECK(rmec_can_instance_start(&a, &active) == RMEC_ERROR_TIMEOUT && physical[0].stops == 1);
    CHECK(rmec_can_instance_diagnostics(&a, &diag) == RMEC_OK);
    CHECK(diag.state == RMEC_CAN_STOPPED && diag.last_fault == RMEC_CAN_START_FAILED && diag.generation == 0);
    physical[0].start_result = RMEC_OK;
    CHECK(rmec_can_instance_start(&a, &active) == RMEC_OK);
    CHECK(rmec_can_instance_start(&a, &silent) == RMEC_ERROR_BUSY && physical[0].starts == 2);
    CHECK(rmec_can_instance_init(&b, &second) == RMEC_OK && rmec_can_instance_start(&b, &active) == RMEC_OK);
    CHECK(rmec_can_instance_submit(&a, &frame, 1, 20, &one) == RMEC_OK && physical[0].posts == 0);
    frame.data[0] = 0xaa;
    CHECK(rmec_can_instance_submit(&a, &frame, 1, 20, &two) == RMEC_ERROR_BUSY);
    CHECK(rmec_can_instance_submit(&b, &frame, 1, 20, &two) == RMEC_OK);
    CHECK(rmec_can_instance_service(&a, 2) == RMEC_OK);
    CHECK(physical[0].posted.data[0] == 0x41 && physical[1].posts == 0);
    CHECK(rmec_can_instance_service(&b, 2) == RMEC_OK && physical[1].posted.data[0] == 0xaa);
    physical[0].tx = RMEC_CAN_HW_SENT;
    CHECK(rmec_can_instance_cancel(&a, one, 3) == RMEC_ERROR_NOT_INITIALIZED && physical[0].aborts == 0);
    CHECK(rmec_can_instance_stop(&a) == RMEC_OK && rmec_can_instance_stop(&a) == RMEC_OK && physical[0].stops == 2);
    CHECK(rmec_can_instance_start(&a, &silent) == RMEC_ERROR_BUSY && rmec_can_instance_deinit(&a) == RMEC_ERROR_BUSY);
    const rmec_can_tx_result_t result = take(&a, one);
    CHECK(result.outcome == RMEC_CAN_TX_SENT && result.controller_enqueued && result.controller_terminal && result.link_ack);
    CHECK(rmec_can_instance_take_tx(&b, &(rmec_can_tx_result_t){0}) == RMEC_ERROR_BUSY);
    physical[1].rx = frame;
    physical[1].rx_ready = true;
    CHECK(rmec_can_instance_receive(&a, &rx) == RMEC_ERROR_NOT_INITIALIZED && physical[1].rx_ready);
    CHECK(rmec_can_instance_receive(&b, &rx) == RMEC_OK && rx.frame.data[0] == 0xaa && rx.generation == two.generation);
    CHECK(rmec_can_instance_start(&a, &silent) == RMEC_OK);
    CHECK(rmec_can_instance_submit(&a, &frame, 4, 20, &two) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(rmec_can_instance_stop(&a) == RMEC_OK && rmec_can_instance_deinit(&a) == RMEC_OK);
    CHECK(rmec_can_instance_init(&conflict, &alias) == RMEC_OK && rmec_can_instance_deinit(&conflict) == RMEC_OK);
    CHECK(rmec_can_instance_stop(&b) == RMEC_OK);
    CHECK(take(&b, two).outcome == RMEC_CAN_TX_UNCONFIRMED && rmec_can_instance_deinit(&b) == RMEC_OK);
}

static void deadlines_and_recovery(void)
{
    rmec_can_instance_t dev = {0}, second = {0};
    rmec_can_claim_t owner = {0};
    mock_t mock = {.quiet = true, .enqueue_result = RMEC_ERROR_BUSY};
    const rmec_can_binding_t binding = {&owner, &ops, &mock};
    const rmec_can_frame_t frame = {.id = 0x7ff, .length = 0};
    rmec_can_ticket_t ticket;
    rmec_can_diagnostics_t diag;
    rmec_can_tx_result_t result;
    CHECK(rmec_can_instance_init(&dev, &binding) == RMEC_OK && rmec_can_instance_start(&dev, &active) == RMEC_OK);
    CHECK(rmec_can_instance_submit(&dev, &frame, 0, 0, &ticket) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_can_instance_submit(&dev, &frame, 0, (uint32_t)INT32_MAX + 1U, &ticket) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_can_instance_submit(&dev, &frame, UINT32_MAX - 2U, 4, &ticket) == RMEC_OK);
    CHECK(rmec_can_instance_service(&dev, 0) == RMEC_OK && mock.posts == 0);
    CHECK(rmec_can_instance_take_tx(&dev, &result) == RMEC_ERROR_BUSY);
    CHECK(rmec_can_instance_service(&dev, 1) == RMEC_OK);
    result = take(&dev, ticket);
    CHECK(result.stop_reason == RMEC_CAN_TX_TIMEOUT && result.outcome == RMEC_CAN_TX_CANCELLED && !result.controller_enqueued);
    mock.enqueue_result = RMEC_OK;
    mock.on_abort = RMEC_CAN_HW_SENT;
    CHECK(rmec_can_instance_submit(&dev, &frame, 2, 2, &ticket) == RMEC_OK);
    CHECK(rmec_can_instance_service(&dev, 2) == RMEC_OK && mock.posts == 1);
    CHECK(rmec_can_instance_service(&dev, 4) == RMEC_OK && mock.aborts == 1);
    result = take(&dev, ticket);
    CHECK(result.stop_reason == RMEC_CAN_TX_TIMEOUT && result.outcome == RMEC_CAN_TX_SENT && result.link_ack);
    mock.on_abort = RMEC_CAN_HW_PENDING;
    CHECK(rmec_can_instance_submit(&dev, &frame, 5, 50, &ticket) == RMEC_OK);
    CHECK(rmec_can_instance_service(&dev, 6) == RMEC_OK && mock.posts == 2);
    CHECK(rmec_can_instance_cancel(&dev, ticket, 7) == RMEC_OK);
    CHECK(rmec_can_instance_cancel(&dev, ticket, 8) == RMEC_ERROR_BUSY && mock.aborts == 2);
    CHECK(rmec_can_instance_service(&dev, 16) == RMEC_OK);
    mock.quiet = false;
    CHECK(rmec_can_instance_service(&dev, 17) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_can_instance_diagnostics(&dev, &diag) == RMEC_OK && diag.last_fault == RMEC_CAN_ABORT_EXPIRED);
    CHECK(rmec_can_instance_init(&second, &binding) == RMEC_ERROR_BUSY);
    CHECK(rmec_can_instance_stop(&dev) == RMEC_ERROR_HARDWARE);
    mock.quiet = true;
    CHECK(rmec_can_instance_stop(&dev) == RMEC_OK && rmec_can_instance_deinit(&dev) == RMEC_ERROR_BUSY);
    result = take(&dev, ticket);
    CHECK(result.outcome == RMEC_CAN_TX_FAULT && result.stop_reason == RMEC_CAN_TX_USER_CANCEL && !result.controller_terminal);
    CHECK(rmec_can_instance_start(&dev, &active) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_can_instance_deinit(&dev) == RMEC_OK && rmec_can_instance_init(&dev, &binding) == RMEC_OK);
    CHECK(rmec_can_instance_start(&dev, &active) == RMEC_OK && rmec_can_instance_service(&dev, 18) == RMEC_OK);
    CHECK(mock.posts == 2 && rmec_can_instance_diagnostics(&dev, &diag) == RMEC_OK && diag.generation != ticket.generation);
    CHECK(rmec_can_instance_stop(&dev) == RMEC_OK && rmec_can_instance_deinit(&dev) == RMEC_OK);
}

static void enqueue_error(void)
{
    rmec_can_instance_t dev = {0}, rival = {0};
    rmec_can_claim_t owner = {0};
    mock_t mock = {.quiet = true, .enqueue_result = RMEC_ERROR_HARDWARE};
    const rmec_can_binding_t binding = {&owner, &ops, &mock};
    const rmec_can_frame_t frame = {.id = 0x200, .length = 8};
    rmec_can_ticket_t ticket;
    rmec_can_diagnostics_t diag;
    CHECK(rmec_can_instance_init(&dev, &binding) == RMEC_OK && rmec_can_instance_start(&dev, &active) == RMEC_OK);
    CHECK(rmec_can_instance_submit(&dev, &frame, 1, 20, &ticket) == RMEC_OK);
    CHECK(rmec_can_instance_service(&dev, 2) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_can_instance_diagnostics(&dev, &diag) == RMEC_OK);
    CHECK(diag.state == RMEC_CAN_FAULTED && diag.last_fault == RMEC_CAN_TX_BACKEND_ERROR);
    CHECK(mock.posts == 0U && mock.aborts == 0U && mock.stops == 1U);
    CHECK(rmec_can_instance_init(&rival, &binding) == RMEC_ERROR_BUSY);
    CHECK(rmec_can_instance_service(&dev, 3) == RMEC_ERROR_HARDWARE);
    const rmec_can_tx_result_t result = take(&dev, ticket);
    CHECK(result.outcome == RMEC_CAN_TX_FAULT && result.stop_reason == RMEC_CAN_TX_NO_STOP_REQUEST);
    CHECK(!result.controller_enqueued && !result.controller_terminal && !result.link_ack);
    CHECK(rmec_can_instance_stop(&dev) == RMEC_OK && rmec_can_instance_deinit(&dev) == RMEC_OK);
}

static void busy_submit_at_deadline(void)
{
    rmec_can_instance_t dev = {0};
    rmec_can_claim_t owner = {0};
    mock_t mock = {.quiet = true, .on_abort = RMEC_CAN_HW_CANCELLED};
    const rmec_can_binding_t binding = {&owner, &ops, &mock};
    const rmec_can_frame_t frame = {.id = 0x200U, .length = 8U};
    rmec_can_ticket_t first;
    rmec_can_ticket_t rejected = {.generation = 12U, .request = 34U};
    rmec_can_tx_result_t result;

    CHECK(rmec_can_instance_init(&dev, &binding) == RMEC_OK);
    CHECK(rmec_can_instance_start(&dev, &active) == RMEC_OK);
    CHECK(rmec_can_instance_submit(&dev, &frame, UINT32_MAX - 2U, 4U, &first) == RMEC_OK);
    CHECK(rmec_can_instance_service(&dev, 0U) == RMEC_OK && mock.posts == 1U);

    CHECK(rmec_can_instance_submit(&dev, &frame, 1U, 20U, &rejected) == RMEC_ERROR_BUSY);
    CHECK(rejected.generation == 12U && rejected.request == 34U);
    CHECK(mock.posts == 1U && mock.aborts == 0U && mock.tx == RMEC_CAN_HW_PENDING);
    CHECK(rmec_can_instance_take_tx(&dev, &result) == RMEC_ERROR_BUSY);

    CHECK(rmec_can_instance_service(&dev, 1U) == RMEC_OK && mock.aborts == 1U);
    CHECK(rmec_can_instance_submit(&dev, &frame, 1U, 20U, &rejected) == RMEC_ERROR_BUSY);
    CHECK(rejected.generation == 12U && rejected.request == 34U);
    result = take(&dev, first);
    CHECK(result.outcome == RMEC_CAN_TX_CANCELLED && result.stop_reason == RMEC_CAN_TX_TIMEOUT);
    CHECK(result.controller_enqueued && result.controller_terminal && !result.link_ack);
    CHECK(rmec_can_instance_stop(&dev) == RMEC_OK && rmec_can_instance_deinit(&dev) == RMEC_OK);
}

static void stale_cancel_preserves_overrun(void)
{
    rmec_can_instance_t dev = {0};
    rmec_can_claim_t owner = {0};
    mock_t mock = {.quiet = true};
    const rmec_can_binding_t binding = {&owner, &ops, &mock};
    const rmec_can_frame_t frame = {.id = 0x200U, .length = 8U};
    rmec_can_ticket_t old, current;
    CHECK(rmec_can_instance_init(&dev, &binding) == RMEC_OK);
    CHECK(rmec_can_instance_start(&dev, &active) == RMEC_OK);
    CHECK(rmec_can_instance_submit(&dev, &frame, 1U, 20U, &old) == RMEC_OK);
    CHECK(rmec_can_instance_cancel(&dev, old, 2U) == RMEC_OK);
    CHECK(take(&dev, old).outcome == RMEC_CAN_TX_CANCELLED);
    CHECK(rmec_can_instance_stop(&dev) == RMEC_OK);
    CHECK(rmec_can_instance_start(&dev, &active) == RMEC_OK);
    CHECK(rmec_can_instance_submit(&dev, &frame, 3U, 20U, &current) == RMEC_OK);
    CHECK(current.generation != old.generation && current.request != old.request);
    mock.events = RMEC_CAN_HW_RX_OVERRUN;
    const rmec_can_ticket_t wrong_run = {old.generation, current.request};
    const rmec_can_ticket_t wrong_request = {current.generation, old.request};
    CHECK(rmec_can_instance_cancel(&dev, wrong_run, 4U) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_can_instance_cancel(&dev, wrong_request, 4U) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_can_instance_service(&dev, 5U) == RMEC_ERROR_HARDWARE && mock.posts == 0U);
    CHECK(rmec_can_instance_cancel(&dev, current, 6U) == RMEC_OK);
    CHECK(take(&dev, current).stop_reason == RMEC_CAN_TX_USER_CANCEL);
    CHECK(rmec_can_instance_stop(&dev) == RMEC_OK);
    CHECK(rmec_can_instance_deinit(&dev) == RMEC_OK);
}

static void cancel_during_rx_overrun(void)
{
    rmec_can_instance_t dev = {0};
    rmec_can_claim_t owner = {0};
    mock_t mock = {.quiet = true, .on_abort = RMEC_CAN_HW_CANCELLED};
    const rmec_can_binding_t binding = {&owner, &ops, &mock};
    const rmec_can_frame_t frame = {.id = 0x200U, .length = 8U};
    rmec_can_ticket_t ticket;
    rmec_can_diagnostics_t diag;
    rmec_can_rx_result_t rx;

    CHECK(rmec_can_instance_init(&dev, &binding) == RMEC_OK);
    CHECK(rmec_can_instance_start(&dev, &active) == RMEC_OK);
    CHECK(rmec_can_instance_submit(&dev, &frame, 1U, 20U, &ticket) == RMEC_OK);
    mock.events = RMEC_CAN_HW_RX_OVERRUN;
    CHECK(rmec_can_instance_service(&dev, 2U) == RMEC_ERROR_HARDWARE && mock.posts == 0U);
    mock.events = RMEC_CAN_HW_RX_OVERRUN;
    CHECK(rmec_can_instance_cancel(&dev, ticket, 3U) == RMEC_OK);
    const rmec_can_tx_result_t queued = take(&dev, ticket);
    CHECK(queued.outcome == RMEC_CAN_TX_CANCELLED && queued.stop_reason == RMEC_CAN_TX_USER_CANCEL);
    CHECK(!queued.controller_enqueued && mock.posts == 0U && mock.aborts == 0U);

    CHECK(rmec_can_instance_submit(&dev, &frame, 4U, 20U, &ticket) == RMEC_OK);
    CHECK(rmec_can_instance_service(&dev, 5U) == RMEC_OK && mock.posts == 1U);
    mock.events = RMEC_CAN_HW_RX_OVERRUN;
    CHECK(rmec_can_instance_cancel(&dev, ticket, 6U) == RMEC_OK && mock.aborts == 1U);
    const rmec_can_tx_result_t posted = take(&dev, ticket);
    CHECK(posted.outcome == RMEC_CAN_TX_CANCELLED && posted.stop_reason == RMEC_CAN_TX_USER_CANCEL);
    CHECK(posted.controller_enqueued && posted.controller_terminal && !posted.link_ack);
    CHECK(rmec_can_instance_diagnostics(&dev, &diag) == RMEC_OK);
    CHECK(diag.state == RMEC_CAN_RUNNING && diag.last_fault == RMEC_CAN_RX_OVERRUN && diag.rx_overrun_events == 3U);
    mock.rx_ready = true;
    CHECK(rmec_can_instance_receive(&dev, &rx) == RMEC_ERROR_NOT_INITIALIZED && !mock.rx_ready);
    CHECK(rmec_can_instance_receive(&dev, &rx) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_can_instance_receive(&dev, &rx) == RMEC_ERROR_BUSY);
    CHECK(rmec_can_instance_stop(&dev) == RMEC_OK && rmec_can_instance_deinit(&dev) == RMEC_OK);
}

int main(void)
{
    copied_instance_cannot_control_owner();
    lifecycle_and_isolation();
    deadlines_and_recovery();
    enqueue_error();
    busy_submit_at_deadline();
    stale_cancel_preserves_overrun();
    cancel_during_rx_overrun();
    return 0;
}
