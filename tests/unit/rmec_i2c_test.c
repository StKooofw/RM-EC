#include "rmec_i2c_backend.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

typedef struct {
    char events[2U * RMEC_I2C_MAX_PHASE_BYTES + 12U];
    size_t count;
    size_t tx_count;
    uint8_t tx[RMEC_I2C_MAX_PHASE_BYTES];
    uint8_t address;
    uint8_t read_value;
    rmec_i2c_step_t blocked_step;
    unsigned int blocked_polls;
    rmec_i2c_step_t error_step;
    rmec_i2c_reason_t injected_error;
    unsigned int delay_per_poll;
    unsigned int abort_wait;
    unsigned int abort_calls;
    bool abort_force;
    bool abort_fail;
    bool configure_fail;
    bool configured;
    bool isr;
    bool reenter;
    bool stop;
} mock_t;

static mock_t mock;
static uint32_t ticks;
static rmec_i2c_t bus;
static const rmec_i2c_config_t config = { .scl_hz = 400000U };
static const uint8_t pointer = 0x00U;

static uint32_t now_ms(void)
{
    return ticks;
}

static const rmec_time_source_t time_source = { .now_ms = now_ms };

static void event(char symbol)
{
    CHECK(mock.count + 1U < sizeof mock.events);
    mock.events[mock.count++] = symbol;
}

static rmec_status_t context_status(bool transfer)
{
    (void)transfer;
    return mock.isr ? RMEC_ERROR_NOT_SUPPORTED : RMEC_OK;
}

static rmec_status_t configure(const void *binding, const rmec_i2c_config_t *cfg)
{
    CHECK(binding == &mock && !mock.configured);
    if (cfg->scl_hz != config.scl_hz) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    mock.configured = true;
    if (mock.configure_fail) {
        mock.configured = false;
        return RMEC_ERROR_HARDWARE;
    }
    return RMEC_OK;
}

static void release(const void *binding)
{
    CHECK(binding == &mock && mock.configured);
    mock.configured = false;
}

static rmec_status_t poll(const void *binding, rmec_i2c_step_t step, rmec_i2c_io_t *io,
                          rmec_i2c_reason_t *reason)
{
    CHECK(binding == &mock && mock.configured);
    ticks += mock.delay_per_poll;
    if (step == mock.blocked_step && mock.blocked_polls != 0U) {
        --mock.blocked_polls;
        return RMEC_ERROR_BUSY;
    }
    if (step == mock.error_step && mock.injected_error != RMEC_I2C_REASON_NONE) {
        *reason = mock.injected_error;
        return RMEC_ERROR_HARDWARE;
    }
    if (mock.reenter) {
        mock.reenter = false;
        CHECK(rmec_i2c_init(&bus, &config) == RMEC_ERROR_BUSY);
        CHECK(rmec_i2c_deinit(&bus) == RMEC_ERROR_BUSY);
        CHECK(rmec_i2c_transfer(&bus, 0x0EU, &pointer, 1U, NULL, 0U, 10U, NULL) == RMEC_ERROR_BUSY);
    }
    mock.address = io->address_7bit;
    switch (step) {
    case RMEC_I2C_IDLE:
        mock.stop = false;
        event('I');
        break;
    case RMEC_I2C_START_WRITE:
    case RMEC_I2C_START_READ:
        CHECK(!mock.stop);
        event(io->started ? 's' : 'S');
        io->started = true;
        break;
    case RMEC_I2C_ADDRESS_WRITE: event('W'); break;
    case RMEC_I2C_ADDRESS_READ: event('R'); break;
    case RMEC_I2C_WRITE:
        CHECK(mock.tx_count < sizeof mock.tx);
        mock.tx[mock.tx_count++] = io->tx_byte;
        event('T');
        break;
    case RMEC_I2C_WRITE_DONE:
        if (!io->restart) {
            mock.stop = true;
            event('P');
        }
        break;
    case RMEC_I2C_READ:
        CHECK(io->rx_remaining > 0U && !mock.stop);
        if (io->rx_remaining == 2U) {
            io->rx[0] = mock.read_value++;
            io->rx[1] = mock.read_value++;
            io->received = 2U;
            event('A');
            event('N');
            mock.stop = true;
            event('P');
            break;
        }
        io->rx[0] = mock.read_value++;
        io->received = 1U;
        if (io->rx_remaining == 1U) {
            event('N');
            mock.stop = true;
            event('P');
        } else {
            event('A');
        }
        break;
    case RMEC_I2C_FINISH:
        CHECK(mock.stop);
        event('F');
        break;
    }
    return RMEC_OK;
}

static rmec_status_t abort_transfer(const void *binding, rmec_i2c_reason_t reason, bool force)
{
    CHECK(binding == &mock && mock.configured && reason != RMEC_I2C_REASON_NONE);
    ++mock.abort_calls;
    ticks += mock.delay_per_poll;
    mock.abort_force = force;
    if (force || mock.abort_fail) {
        return RMEC_ERROR_HARDWARE;
    }
    if (mock.abort_wait != 0U) {
        --mock.abort_wait;
        return RMEC_ERROR_BUSY;
    }
    return RMEC_OK;
}

static const rmec_i2c_backend_t backend = { context_status, configure, release, poll, abort_transfer };

static void setup(void)
{
    mock = (mock_t){ .read_value = 0x10U };
    ticks = 0U;
    bus.backend = &backend;
    bus.binding = &mock;
    bus.time = &time_source;
    atomic_init(&bus.state, 0U);
}

static rmec_status_t who_am_i(uint8_t *id, uint32_t timeout, rmec_i2c_result_t *result)
{
    return rmec_i2c_transfer(&bus, 0x0EU, &pointer, 1U, id, 1U, timeout, result);
}

static void lifecycle(void)
{
    uint8_t id;
    rmec_i2c_result_t result;
    CHECK(who_am_i(&id, 10U, &result) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(result.reason == RMEC_I2C_REASON_NONE && !result.needs_reinit);
    CHECK(rmec_i2c_deinit(&bus) == RMEC_ERROR_NOT_INITIALIZED);
    mock.configure_fail = true;
    CHECK(rmec_i2c_init(&bus, &config) == RMEC_ERROR_HARDWARE && !mock.configured);
    mock.configure_fail = false;
    CHECK(rmec_i2c_init(&bus, &config) == RMEC_OK && mock.configured);
    CHECK(rmec_i2c_init(&bus, &config) == RMEC_ERROR_BUSY);
    CHECK(rmec_i2c_deinit(&bus) == RMEC_OK && !mock.configured);
    CHECK(who_am_i(&id, 10U, NULL) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_i2c_deinit(&bus) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_i2c_init(&bus, &config) == RMEC_OK);
}

static void validation(void)
{
    uint8_t data;
    rmec_i2c_result_t result = { RMEC_I2C_REASON_BUS_ERROR, true };
    const rmec_i2c_config_t invalid = {0};
    const rmec_i2c_config_t unsupported = {100000U};
    CHECK(rmec_i2c_init(NULL, &config) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_i2c_init(&bus, NULL) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_i2c_init(&bus, &invalid) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_i2c_init(&bus, &unsupported) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(rmec_i2c_deinit(NULL) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_i2c_init(&bus, &config) == RMEC_OK);
    CHECK(rmec_i2c_transfer(NULL, 0x0EU, &pointer, 1U, &data, 1U, 1U, &result) ==
          RMEC_ERROR_INVALID_PARAM);
    CHECK(result.reason == RMEC_I2C_REASON_NONE && !result.needs_reinit);
    const uint8_t invalid_addresses[] = {0U, 7U, 0x78U, 0x80U, 0xFFU};
    for (size_t i = 0U; i < sizeof invalid_addresses; ++i) {
        CHECK(rmec_i2c_transfer(&bus, invalid_addresses[i], NULL, 0U, &data, 1U, 1U, NULL) ==
              RMEC_ERROR_INVALID_PARAM);
    }
    CHECK(rmec_i2c_transfer(&bus, 8U, NULL, 1U, &data, 1U, 1U, NULL) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_i2c_transfer(&bus, 8U, &pointer, 1U, NULL, 1U, 1U, NULL) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_i2c_transfer(&bus, 8U, &pointer, 0U, &data, 0U, 1U, NULL) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_i2c_transfer(&bus, 8U, &pointer, 256U, &data, 1U, 1U, NULL) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_i2c_transfer(&bus, 8U, &pointer, 1U, &data, 256U, 1U, NULL) == RMEC_ERROR_INVALID_PARAM);
    CHECK(who_am_i(&data, 0U, NULL) == RMEC_ERROR_INVALID_PARAM);
    CHECK(who_am_i(&data, 1001U, NULL) == RMEC_ERROR_INVALID_PARAM);
    CHECK(mock.count == 0U);
    CHECK(rmec_i2c_transfer(&bus, 8U, &pointer, 0U, &data, 1U, 1U, NULL) == RMEC_OK);
    CHECK(mock.address == 8U);
    CHECK(rmec_i2c_transfer(&bus, 0x77U, &pointer, 1U, &data, 0U, 1000U, NULL) == RMEC_OK);
    CHECK(mock.address == 0x77U);
}

static void transaction(void)
{
    uint8_t data[3] = {0U};
    rmec_i2c_result_t result;
    CHECK(rmec_i2c_init(&bus, &config) == RMEC_OK);
    CHECK(who_am_i(data, 10U, &result) == RMEC_OK);
    CHECK(mock.address == 0x0EU && mock.tx_count == 1U && mock.tx[0] == 0x00U && data[0] == 0x10U);
    CHECK(result.reason == RMEC_I2C_REASON_NONE && !result.needs_reinit);
    CHECK(rmec_i2c_transfer(&bus, 0x0EU, NULL, 0U, data, 3U, 10U, NULL) == RMEC_OK);
    CHECK(data[0] == 0x11U && data[1] == 0x12U && data[2] == 0x13U);
    const uint8_t tx[] = {0x12U, 0xA4U};
    CHECK(rmec_i2c_transfer(&bus, 0x0EU, tx, sizeof tx, NULL, 0U, 10U, NULL) == RMEC_OK);
    CHECK(strcmp(mock.events, "ISWTsRNPFISRAANPFISWTTPF") == 0);
    CHECK(mock.tx_count == 3U && memcmp(mock.tx + 1U, tx, sizeof tx) == 0);
}

static void limits(void)
{
    uint8_t tx[RMEC_I2C_MAX_PHASE_BYTES];
    uint8_t rx[RMEC_I2C_MAX_PHASE_BYTES + 2U] = {0};
    for (size_t i = 0; i < sizeof tx; ++i) {
        tx[i] = (uint8_t)(i ^ 0xAAU);
    }
    CHECK(rmec_i2c_init(&bus, &config) == RMEC_OK);
    CHECK(rmec_i2c_transfer(&bus, 0x0EU, tx, sizeof tx, rx + 1U, sizeof tx, 10U, NULL) == RMEC_OK);
    CHECK(mock.tx_count == sizeof tx && memcmp(mock.tx, tx, sizeof tx) == 0);
    for (size_t i = 0; i < sizeof tx; ++i) {
        CHECK(rx[i + 1U] == (uint8_t)(0x10U + i));
    }
    CHECK(rx[0] == 0U && rx[sizeof rx - 1U] == 0U);
}

static void deadline(void)
{
    uint8_t id;
    rmec_i2c_result_t result;
    CHECK(rmec_i2c_init(&bus, &config) == RMEC_OK);
    mock.delay_per_poll = 1U;
    mock.blocked_polls = 10U;
    CHECK(who_am_i(&id, 3U, &result) == RMEC_ERROR_TIMEOUT);
    CHECK(result.reason == RMEC_I2C_REASON_BUS_BUSY && !result.needs_reinit);
    CHECK(mock.abort_calls == 0U && mock.count == 0U && ticks == 3U);

    const rmec_i2c_step_t stages[] = {
        RMEC_I2C_ADDRESS_WRITE, RMEC_I2C_WRITE, RMEC_I2C_READ, RMEC_I2C_FINISH,
    };
    for (size_t i = 0U; i < sizeof stages / sizeof stages[0]; ++i) {
        mock = (mock_t){ .configured = true, .delay_per_poll = 1U, .blocked_step = stages[i],
                         .blocked_polls = 50U, .abort_wait = 10U };
        ticks = UINT32_MAX - 3U;
        CHECK(who_am_i(&id, 9U, &result) == RMEC_ERROR_TIMEOUT);
        CHECK(result.reason == RMEC_I2C_REASON_TIMEOUT && result.needs_reinit);
        CHECK(mock.abort_force && mock.abort_calls == 3U && ticks == 8U);
        CHECK(rmec_i2c_deinit(&bus) == RMEC_OK);
        CHECK(rmec_i2c_init(&bus, &config) == RMEC_OK);
    }
    mock = (mock_t){ .configured = true, .delay_per_poll = 1U };
    CHECK(who_am_i(&id, 8U, &result) == RMEC_ERROR_TIMEOUT);
    CHECK(strcmp(mock.events, "ISWTsRNP") == 0 && !mock.abort_force && !result.needs_reinit);
    CHECK(mock.abort_calls == 1U);
    CHECK(who_am_i(&id, 10U, &result) == RMEC_OK);
    mock = (mock_t){ .configured = true, .blocked_step = RMEC_I2C_READ, .blocked_polls = UINT32_MAX,
                     .abort_wait = UINT32_MAX };
    CHECK(who_am_i(&id, 10U, &result) == RMEC_ERROR_HARDWARE);
    CHECK(result.reason == RMEC_I2C_REASON_OTHER_HARDWARE && result.needs_reinit && mock.abort_force);
}

static void recovery(void)
{
    uint8_t id = 0U;
    rmec_i2c_result_t result;
    const rmec_i2c_reason_t errors[] = {
        RMEC_I2C_REASON_ADDRESS_NACK, RMEC_I2C_REASON_DATA_NACK,
        RMEC_I2C_REASON_ARBITRATION_LOST, RMEC_I2C_REASON_BUS_ERROR, RMEC_I2C_REASON_OVERRUN,
    };
    CHECK(rmec_i2c_init(&bus, &config) == RMEC_OK);
    for (size_t i = 0; i < sizeof errors / sizeof errors[0]; ++i) {
        mock = (mock_t){ .configured = true, .read_value = 0x10U, .abort_wait = 1U,
                         .error_step = i == 0U ? RMEC_I2C_ADDRESS_READ : RMEC_I2C_WRITE_DONE,
                         .injected_error = errors[i], .abort_fail = i >= 3U };
        CHECK(who_am_i(&id, 10U, &result) == RMEC_ERROR_HARDWARE);
        CHECK(result.reason == errors[i] && result.needs_reinit == (i >= 3U));
        CHECK(mock.abort_calls == (i >= 3U ? 1U : 2U) && !mock.abort_force);
        mock.injected_error = RMEC_I2C_REASON_NONE;
        if (i >= 3U) {
            const size_t events = mock.count;
            CHECK(who_am_i(&id, 10U, &result) == RMEC_ERROR_HARDWARE && result.needs_reinit);
            CHECK(mock.count == events);
            CHECK(rmec_i2c_deinit(&bus) == RMEC_OK && rmec_i2c_init(&bus, &config) == RMEC_OK);
        }
        CHECK(who_am_i(&id, 10U, &result) == RMEC_OK && id == 0x10U);
    }
    mock = (mock_t){ .configured = true, .error_step = RMEC_I2C_ADDRESS_WRITE,
                     .injected_error = RMEC_I2C_REASON_ADDRESS_NACK,
                     .delay_per_poll = 1U, .abort_wait = 10U };
    CHECK(who_am_i(&id, 5U, &result) == RMEC_ERROR_HARDWARE);
    CHECK(result.reason == RMEC_I2C_REASON_ADDRESS_NACK && result.needs_reinit);
    CHECK(mock.abort_calls == 3U && mock.abort_force && ticks == 6U);
}

static void ownership(void)
{
    uint8_t id;
    mock.isr = true;
    CHECK(rmec_i2c_init(&bus, &config) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(rmec_i2c_deinit(&bus) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(who_am_i(&id, 10U, NULL) == RMEC_ERROR_NOT_SUPPORTED);
    mock.isr = false;
    CHECK(rmec_i2c_init(&bus, &config) == RMEC_OK);
    mock.reenter = true;
    CHECK(who_am_i(&id, 10U, NULL) == RMEC_OK);
    CHECK(!mock.reenter && id == 0x10U);
}

int main(int argc, char **argv)
{
    static const struct { const char *name; void (*run)(void); } tests[] = {
        {"lifecycle", lifecycle}, {"validation", validation}, {"transaction", transaction},
        {"limits", limits}, {"deadline", deadline}, {"recovery", recovery}, {"ownership", ownership},
    };
    CHECK(argc == 2);
    for (size_t i = 0U; i < sizeof tests / sizeof tests[0]; ++i) {
        if (strcmp(tests[i].name, argv[1]) == 0) {
            setup();
            tests[i].run();
            return EXIT_SUCCESS;
        }
    }
    return EXIT_FAILURE;
}
