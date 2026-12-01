#include "rmec_motor_supervision.h"
#include "custom_motor.h"
#include "rmec_can_rx.h"
#include "rmec_dm_motor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #x); exit(1); } } while (0)

static void expect(const rmec_motor_supervision_t *service, uint16_t owner, uint16_t device,
                   rmec_motor_supervision_state_t state, rmec_motor_supervision_reason_t reason,
                   uint32_t sampled, uint32_t changed, uint32_t transitions)
{
    rmec_motor_supervision_snapshot_t snap;
    CHECK(rmec_motor_supervision_snapshot(service, owner, device, &snap) == RMEC_OK);
    CHECK(snap.owner_key == owner && snap.device_key == device && snap.state == state && snap.reason == reason);
    CHECK(snap.last_valid_sample_ms == sampled && snap.changed_ms == changed && snap.transitions == transitions);
}

static void reject_feedback(rmec_motor_supervision_t *service, uint16_t owner, uint16_t device,
                            uint32_t sample, uint32_t now, rmec_status_t expected)
{
    unsigned char before[sizeof *service];
    memcpy(before, service, sizeof before);
    bool event = true;
    CHECK(rmec_motor_supervision_note_feedback(service, owner, device, sample, now, &event) == expected);
    CHECK(event && memcmp(before, service, sizeof before) == 0);
}

static void states(void)
{
    rmec_motor_supervision_t service = {0};
    rmec_motor_supervision_config_t entries[17] = {{1, 1, 10}, {2, 1, 20}, {1, 2, 10}};
    uint32_t mask = UINT32_MAX;
    bool event = true;
    CHECK(rmec_motor_supervision_deinit(&service) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_motor_supervision_poll(&service, 1, 100, false, &mask) == RMEC_ERROR_NOT_INITIALIZED && mask == UINT32_MAX);
    reject_feedback(&service, 1, 1, 100, 100, RMEC_ERROR_NOT_INITIALIZED);
    unsigned char before[sizeof service];
    memcpy(before, &service, sizeof before);
    CHECK(rmec_motor_supervision_init(&service, entries, 17, 100) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_motor_supervision_init(&service, entries, 0, 100) == RMEC_ERROR_INVALID_PARAM);
    entries[2] = entries[0];
    CHECK(rmec_motor_supervision_init(&service, entries, 3, 100) == RMEC_ERROR_INVALID_PARAM);
    entries[2] = (rmec_motor_supervision_config_t){1, 0, 10};
    CHECK(rmec_motor_supervision_init(&service, entries, 3, 100) == RMEC_ERROR_INVALID_PARAM);
    entries[2] = (rmec_motor_supervision_config_t){0, 2, 10};
    CHECK(rmec_motor_supervision_init(&service, entries, 3, 100) == RMEC_ERROR_INVALID_PARAM);
    entries[2] = (rmec_motor_supervision_config_t){1, 2, (uint32_t)INT32_MAX + 1U};
    CHECK(rmec_motor_supervision_init(&service, entries, 3, 100) == RMEC_ERROR_INVALID_PARAM);
    entries[2].feedback_timeout_ms = 0;
    CHECK(rmec_motor_supervision_init(&service, entries, 3, 100) == RMEC_ERROR_INVALID_PARAM);
    CHECK(memcmp(before, &service, sizeof before) == 0);
    entries[2] = (rmec_motor_supervision_config_t){1, 2, 10};
    CHECK(rmec_motor_supervision_init(&service, entries, 3, 100) == RMEC_OK);
    memcpy(before, &service, sizeof before);
    CHECK(rmec_motor_supervision_init(&service, entries, 3, 100) == RMEC_ERROR_BUSY);
    CHECK(rmec_motor_supervision_invalidate(&service, 1, 1, RMEC_MOTOR_SUPERVISION_NO_FEEDBACK,
                                            100, &event) == RMEC_ERROR_INVALID_PARAM && event);
    CHECK(rmec_motor_supervision_poll(&service, 9, 100, true, &mask) == RMEC_ERROR_INVALID_PARAM && mask == UINT32_MAX);
    rmec_motor_supervision_snapshot_t missing = {.owner_key = 99};
    CHECK(rmec_motor_supervision_snapshot(&service, 9, 1, &missing) == RMEC_ERROR_INVALID_PARAM && missing.owner_key == 99);
    CHECK(memcmp(before, &service, sizeof before) == 0);
    reject_feedback(&service, 1, 9, 100, 100, RMEC_ERROR_INVALID_PARAM);
    entries[0].feedback_timeout_ms = 1;
    expect(&service, 1, 1, RMEC_MOTOR_SUPERVISION_WAITING, RMEC_MOTOR_SUPERVISION_REASON_NONE, 0, 100, 0);
    CHECK(rmec_motor_supervision_note_feedback(&service, 1, 1, 101, 102, &event) == RMEC_OK && event);
    CHECK(rmec_motor_supervision_note_feedback(&service, 2, 1, 102, 102, &event) == RMEC_OK && event);
    CHECK(rmec_motor_supervision_poll(&service, 1, 115, false, &mask) == RMEC_OK && mask == 5U);
    expect(&service, 1, 1, RMEC_MOTOR_SUPERVISION_OFFLINE, RMEC_MOTOR_SUPERVISION_FEEDBACK_TIMEOUT, 101, 111, 2);
    expect(&service, 1, 2, RMEC_MOTOR_SUPERVISION_OFFLINE, RMEC_MOTOR_SUPERVISION_NO_FEEDBACK, 0, 110, 1);
    expect(&service, 2, 1, RMEC_MOTOR_SUPERVISION_ONLINE, RMEC_MOTOR_SUPERVISION_REASON_NONE, 102, 102, 1);
    reject_feedback(&service, 1, 1, 111, 115, RMEC_ERROR_TIMEOUT);
    CHECK(rmec_motor_supervision_note_feedback(&service, 1, 1, 112, 115, &event) == RMEC_OK && event);
    CHECK(rmec_motor_supervision_poll(&service, 1, 116, true, &mask) == RMEC_OK && mask == 5U);
    CHECK(rmec_motor_supervision_invalidate(&service, 1, 1, RMEC_MOTOR_SUPERVISION_DEVICE_FAULT,
                                            117, &event) == RMEC_OK && !event);
    expect(&service, 1, 1, RMEC_MOTOR_SUPERVISION_OFFLINE, RMEC_MOTOR_SUPERVISION_TRANSPORT_LOST, 112, 116, 4);
    reject_feedback(&service, 1, 1, 118, 118, RMEC_ERROR_BUSY);
    CHECK(rmec_motor_supervision_poll(&service, 1, 118, true, &mask) == RMEC_OK && mask == 0U);
    CHECK(rmec_motor_supervision_poll(&service, 1, 119, false, &mask) == RMEC_OK && mask == 0U);
    reject_feedback(&service, 1, 1, 119, 120, RMEC_ERROR_TIMEOUT);
    CHECK(rmec_motor_supervision_note_feedback(&service, 1, 1, 120, 120, &event) == RMEC_OK && event);
    CHECK(rmec_motor_supervision_note_feedback(&service, 1, 1, 121, 121, &event) == RMEC_OK && !event);
    service.snapshots[0].transitions = UINT32_MAX;
    CHECK(rmec_motor_supervision_invalidate(&service, 1, 1, RMEC_MOTOR_SUPERVISION_INVALID_FEEDBACK,
                                            122, &event) == RMEC_OK && event);
    CHECK(rmec_motor_supervision_invalidate(&service, 1, 1, RMEC_MOTOR_SUPERVISION_INVALID_FEEDBACK,
                                            123, &event) == RMEC_OK && !event);
    expect(&service, 1, 1, RMEC_MOTOR_SUPERVISION_OFFLINE, RMEC_MOTOR_SUPERVISION_INVALID_FEEDBACK, 121, 122, UINT32_MAX);
    reject_feedback(&service, 1, 1, 123, 123, RMEC_ERROR_TIMEOUT);
    CHECK(rmec_motor_supervision_deinit(&service) == RMEC_OK && !service.initialized && service.count == 0);
    for (uint16_t i = 0; i < 16; ++i) { entries[i] = (rmec_motor_supervision_config_t){1, (uint16_t)(i + 1), INT32_MAX}; }
    CHECK(rmec_motor_supervision_init(&service, entries, 16, 124) == RMEC_OK);
    CHECK(rmec_motor_supervision_poll(&service, 1, 124, true, &mask) == RMEC_OK && mask == 0xffffU);
}

static void time_boundaries(void)
{
    rmec_motor_supervision_t service = {0};
    const rmec_motor_supervision_config_t config = {1, 1, 6};
    bool event = false;
    uint32_t mask;
    CHECK(rmec_motor_supervision_init(&service, &config, 1, UINT32_MAX - 1U) == RMEC_OK);
    reject_feedback(&service, 1, 1, UINT32_MAX - 2U, 0, RMEC_ERROR_TIMEOUT);
    reject_feedback(&service, 1, 1, 1, 0, RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_motor_supervision_note_feedback(&service, 1, 1, UINT32_MAX - 1U, 0, &event) == RMEC_OK && event);
    reject_feedback(&service, 1, 1, UINT32_MAX - 1U, 1, RMEC_ERROR_TIMEOUT);
    reject_feedback(&service, 1, 1, UINT32_MAX - 2U, 1, RMEC_ERROR_TIMEOUT);
    reject_feedback(&service, 1, 1, UINT32_MAX, 5, RMEC_ERROR_TIMEOUT);
    CHECK(rmec_motor_supervision_poll(&service, 1, 5, false, &mask) == RMEC_OK && mask == 1);
    expect(&service, 1, 1, RMEC_MOTOR_SUPERVISION_OFFLINE, RMEC_MOTOR_SUPERVISION_FEEDBACK_TIMEOUT, UINT32_MAX - 1U, 4, 2);
    reject_feedback(&service, 1, 1, 4, 5, RMEC_ERROR_TIMEOUT);
    CHECK(rmec_motor_supervision_note_feedback(&service, 1, 1, 5, 5, &event) == RMEC_OK && event);
    CHECK(rmec_motor_supervision_deinit(&service) == RMEC_OK);
    CHECK(rmec_motor_supervision_init(&service, &config, 1, 6) == RMEC_OK);
    reject_feedback(&service, 1, 1, 5, 6, RMEC_ERROR_TIMEOUT);
    CHECK(rmec_motor_supervision_invalidate(&service, 1, 1, RMEC_MOTOR_SUPERVISION_DEVICE_FAULT,
                                            6, &event) == RMEC_OK && event);
    reject_feedback(&service, 1, 1, 6, 7, RMEC_ERROR_TIMEOUT);
    expect(&service, 1, 1, RMEC_MOTOR_SUPERVISION_OFFLINE, RMEC_MOTOR_SUPERVISION_DEVICE_FAULT, 0, 6, 1);
    CHECK(rmec_motor_supervision_note_feedback(&service, 1, 1, 7, 7, &event) == RMEC_OK && event);
}

static rmec_can_frame_t pending_rx, queued_tx;
static bool rx_available, rx_fault, tx_busy, tx_queued;
static struct {
    rmec_can_frame_t frame;
    rmec_status_t status;
    bool cancelled;
} tx_trace[16];
static size_t tx_count;

static rmec_status_t receive(rmec_can_frame_t *frame)
{
    if (rx_fault) { return RMEC_ERROR_HARDWARE; }
    if (!rx_available) { return RMEC_ERROR_BUSY; }
    *frame = pending_rx;
    rx_available = false;
    return RMEC_OK;
}

static rmec_status_t send(const rmec_can_frame_t *frame)
{
    CHECK(tx_count < sizeof tx_trace / sizeof tx_trace[0]);
    const rmec_status_t status = tx_busy ? RMEC_ERROR_BUSY : RMEC_OK;
    tx_trace[tx_count].frame = *frame;
    tx_trace[tx_count++].status = status;
    if (status == RMEC_OK) {
        CHECK(!tx_queued);
        queued_tx = *frame;
        tx_queued = true;
    }
    return status;
}

static void cancel_tx(void)
{
    CHECK(tx_count < sizeof tx_trace / sizeof tx_trace[0]);
    tx_trace[tx_count].frame = queued_tx;
    tx_trace[tx_count].status = tx_queued ? RMEC_OK : RMEC_ERROR_NOT_INITIALIZED;
    tx_trace[tx_count++].cancelled = true;
    tx_queued = false;
}

static void expect_tx(size_t i, bool cancelled, rmec_status_t status, uint8_t code)
{
    CHECK(i < tx_count && tx_trace[i].cancelled == cancelled && tx_trace[i].status == status);
    const rmec_can_frame_t *frame = &tx_trace[i].frame;
    CHECK(frame->id == 0x31 && frame->length == 8);
    if (code == 0) {
        const uint8_t torque_header[] = {0x7f, 0xff, 0x7f, 0xf0, 0, 0};
        CHECK(memcmp(frame->data, torque_header, sizeof torque_header) == 0);
    } else {
        const uint8_t mode_header[] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
        CHECK(memcmp(frame->data, mode_header, sizeof mode_header) == 0 && frame->data[7] == code);
    }
}

static void damiao_stop(rmec_dm_motor_t *motor, const rmec_can_port_t *can, bool *requested)
{
    *requested = false;
    can->cancel_tx();
    (void)rmec_dm_disable(motor, can);
}

static void damiao_cycle(rmec_motor_supervision_t *service, rmec_dm_motor_t *motor,
                         rmec_can_rx_t *rx, const rmec_can_port_t *can, uint32_t now,
                         bool *requested)
{
    uint32_t mask;
    CHECK(rmec_motor_supervision_poll(service, 1, now, !rx->empty_seen, &mask) == RMEC_OK);
    if (mask) { damiao_stop(motor, can, requested); }
    rmec_can_rx_batch_t batch;
    const rmec_status_t status = rmec_can_rx_collect(rx, can, now, 20, &batch);
    if (status != RMEC_OK) {
        CHECK(rmec_motor_supervision_poll(service, 1, now, true, &mask) == RMEC_OK);
        if (mask) { damiao_stop(motor, can, requested); }
        if (status == RMEC_ERROR_NOT_INITIALIZED && rx->empty_seen) {
            CHECK(rmec_motor_supervision_poll(service, 1, now, false, &mask) == RMEC_OK);
        }
    } else {
        for (unsigned int i = 0; i < batch.count; ++i) {
            rmec_dm_motor_t candidate = *motor;
            bool changed;
            if (rmec_dm_receive(&candidate, &batch.frames[i], batch.stamp) == RMEC_OK &&
                rmec_motor_supervision_note_feedback(service, 1, 1, batch.stamp, now, &changed) == RMEC_OK) {
                *motor = candidate;
            }
        }
    }
    if (motor->disable_pending) { (void)rmec_dm_poll(motor, can, now); }
    if (*requested) { CHECK(rmec_dm_torque(motor, can, now, 1.0f) == RMEC_OK); }
}

static void damiao(void)
{
    rmec_motor_supervision_t service = {0};
    const rmec_motor_supervision_config_t entry = {1, 1, 20};
    const rmec_dm_config_t config = {0x31, 0x19, 12.5f, 45.0f, 18.0f, 20};
    const rmec_can_port_t can = {.receive = receive, .send = send, .cancel_tx = cancel_tx};
    rmec_can_rx_t rx = {.empty_ms = 100, .empty_seen = true};
    rmec_dm_motor_t motor;
    bool requested = false;
    CHECK(rmec_dm_init(&motor, &config) == RMEC_OK);
    CHECK(rmec_motor_supervision_init(&service, &entry, 1, 100) == RMEC_OK);
    pending_rx = (rmec_can_frame_t){.id = 0x19, .length = 8, .data = {1}};
    rx_available = true;
    damiao_cycle(&service, &motor, &rx, &can, 101, &requested);
    CHECK(motor.feedback.time_ms == 100 && motor.feedback.header_raw == 1 && tx_count == 0);
    CHECK(rmec_dm_enable(&motor, &can, 102) == RMEC_OK);
    expect_tx(0, false, RMEC_OK, 0xfc);
    tx_queued = false; /* Complete setup in the mock before testing a queued torque. */
    requested = true;
    damiao_cycle(&service, &motor, &rx, &can, 102, &requested);
    expect_tx(1, false, RMEC_OK, 0);
    CHECK(tx_queued);
    const size_t fault_cycle = tx_count;
    rx_fault = tx_busy = true;
    damiao_cycle(&service, &motor, &rx, &can, 103, &requested);
    /* Check every attempt, including BUSY. Later disables must not hide a torque attempt. */
    expect_tx(fault_cycle, true, RMEC_OK, 0);
    CHECK(memcmp(tx_trace[fault_cycle].frame.data, tx_trace[1].frame.data, 8) == 0);
    expect_tx(fault_cycle + 1, false, RMEC_ERROR_BUSY, 0xfd);
    expect_tx(fault_cycle + 2, false, RMEC_ERROR_BUSY, 0xfd);
    CHECK(tx_count == fault_cycle + 3 && !tx_queued);
    CHECK(!requested && !motor.enabled && motor.disable_pending);
    expect(&service, 1, 1, RMEC_MOTOR_SUPERVISION_OFFLINE, RMEC_MOTOR_SUPERVISION_TRANSPORT_LOST, 100, 103, 2);
    rx_fault = tx_busy = false;
    pending_rx.data[0] = 2;
    rx_available = true;
    damiao_cycle(&service, &motor, &rx, &can, 104, &requested);
    expect_tx(fault_cycle + 3, false, RMEC_OK, 0xfd);
    CHECK(tx_count == fault_cycle + 4 && tx_queued);
    CHECK(!requested && !motor.enabled && !motor.disable_pending);
    CHECK(motor.feedback.time_ms == 100 && motor.feedback.header_raw == 1);
    tx_queued = false; /* The mock retires the accepted disable before explicit re-enable. */
    const size_t before = tx_count;
    pending_rx.data[0] = 3;
    rx_available = true;
    damiao_cycle(&service, &motor, &rx, &can, 105, &requested);
    CHECK(motor.feedback.time_ms == 100 && motor.feedback.header_raw == 1 && tx_count == before);
    pending_rx.data[0] = 4;
    rx_available = true;
    damiao_cycle(&service, &motor, &rx, &can, 106, &requested);
    expect(&service, 1, 1, RMEC_MOTOR_SUPERVISION_ONLINE, RMEC_MOTOR_SUPERVISION_REASON_NONE, 105, 106, 3);
    CHECK(motor.feedback.time_ms == 105 && motor.feedback.header_raw == 4 && !motor.enabled && tx_count == before);
    CHECK(rmec_dm_enable(&motor, &can, 106) == RMEC_OK);
    expect_tx(before, false, RMEC_OK, 0xfc);
    tx_queued = false;
    CHECK(rmec_dm_torque(&motor, &can, 106, 2.0f) == RMEC_OK);
    expect_tx(before + 1, false, RMEC_OK, 0);
    CHECK(tx_count == before + 2 && memcmp(tx_trace[before + 1].frame.data, tx_trace[1].frame.data, 8) != 0);
}

static rmec_status_t encoder_feedback(rmec_motor_supervision_t *service, rmec_motor_t *motor,
                                      uint16_t angle, uint32_t sample, uint32_t now)
{
    rmec_motor_t candidate = *motor;
    bool changed;
    rmec_status_t status = rmec_motor_feedback(&candidate, angle, 10, sample);
    if (status == RMEC_OK) { status = rmec_motor_supervision_note_feedback(service, 1, 1, sample, now, &changed); }
    if (status == RMEC_OK) { *motor = candidate; }
    return status;
}

typedef struct {
    float target_rpm;
    bool pending;
} encoder_request_t;

static custom_motor_pwm_t encoder_cycle(rmec_motor_t *motor, uint32_t now,
                                        const encoder_request_t *request)
{
    custom_motor_pwm_t pwm = {0};
    if (request->pending) {
        CHECK(custom_motor_step(motor, now, request->target_rpm, 0.001f, &pwm) == RMEC_OK);
    }
    return pwm;
}

static void encoder_pwm(void)
{
    rmec_motor_supervision_t service = {0};
    const rmec_motor_supervision_config_t entry = {1, 1, 50};
    rmec_motor_t motor;
    encoder_request_t request = {.target_rpm = 15, .pending = true};
    bool changed;
    uint32_t mask;
    CHECK(custom_motor_init(&motor, (rmec_pid_t){.kp = 10}) == RMEC_OK);
    CHECK(rmec_motor_supervision_init(&service, &entry, 1, 100) == RMEC_OK);
    CHECK(encoder_feedback(&service, &motor, 50, 100, 100) == RMEC_OK);
    CHECK(rmec_motor_enable(&motor, true) == RMEC_OK && rmec_motor_zero_position(&motor) == RMEC_OK);
    CHECK(encoder_cycle(&motor, 100, &request).duty_permille == 50);
    CHECK(rmec_motor_supervision_poll(&service, 1, 101, false, &mask) == RMEC_OK && mask == 0);
    CHECK(rmec_motor_supervision_invalidate(&service, 1, 1, RMEC_MOTOR_SUPERVISION_DEVICE_FAULT,
                                            101, &changed) == RMEC_OK && changed);
    rmec_motor_check_feedback(&motor, 101, true);
    request.pending = false;
    CHECK(!motor.online && !motor.enabled && !motor.position_valid && !motor.position_zeroed);
    CHECK(encoder_cycle(&motor, 101, &request).duty_permille == 0);
    CHECK(encoder_feedback(&service, &motor, 99, 101, 102) == RMEC_ERROR_TIMEOUT);
    CHECK(motor.feedback_ms == 100 && motor.angle == 50 && !motor.online && !motor.position_zeroed);
    CHECK(encoder_cycle(&motor, 102, &request).duty_permille == 0);
    CHECK(rmec_motor_supervision_deinit(&service) == RMEC_OK);
    CHECK(rmec_motor_supervision_init(&service, &entry, 1, 103) == RMEC_OK);
    CHECK(encoder_feedback(&service, &motor, 99, 102, 103) == RMEC_ERROR_TIMEOUT);
    CHECK(motor.feedback_ms == 100 && motor.angle == 50 && !motor.online && !motor.position_zeroed);
    CHECK(encoder_feedback(&service, &motor, 51, 103, 103) == RMEC_OK && motor.online);
    CHECK(!motor.enabled && encoder_cycle(&motor, 103, &request).duty_permille == 0);
    CHECK(rmec_motor_enable(&motor, true) == RMEC_OK);
    CHECK(encoder_cycle(&motor, 104, &request).duty_permille == 0);
    request = (encoder_request_t){.target_rpm = 12, .pending = true};
    CHECK(encoder_cycle(&motor, 105, &request).duty_permille == 20);
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    const struct { const char *name; void (*test)(void); } cases[] = {
        {"states", states}, {"time_boundaries", time_boundaries},
        {"damiao", damiao}, {"encoder_pwm", encoder_pwm},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        if (strcmp(argv[1], cases[i].name) == 0) { cases[i].test(); return 0; }
    }
    return EXIT_FAILURE;
}
