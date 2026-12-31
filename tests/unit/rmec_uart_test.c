#include "rmec_uart_backend.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                        \
            exit(EXIT_FAILURE);                                                                    \
        }                                                                                          \
    } while (0)

typedef struct {
    rmec_status_t configure_status;
    rmec_status_t stop_status;
    rmec_status_t time_status;
    unsigned frozen_waits;
    unsigned configs;
    bool reconfigured;
    bool stopped_faulted;
    uint32_t now;
    uint32_t probe_cost;
    size_t ready;
    size_t used;
    rmec_status_t empty_status;
    uint8_t bytes[RMEC_UART_MAX_TRANSFER_BYTES];
} fixture_t;

static rmec_status_t setup_context;
static rmec_status_t transfer_context;
static unsigned waits;
static fixture_t *clock_fixture;

static rmec_status_t context_status(bool transfer)
{
    return transfer ? transfer_context : setup_context;
}

static rmec_status_t configure(const void *binding, const rmec_uart_config_t *config,
                               bool reconfigure)
{
    fixture_t *fixture = (fixture_t *)binding;
    ++fixture->configs;
    fixture->reconfigured = reconfigure;
    CHECK(config->baud_rate != 0U);
    return fixture->configure_status;
}

static rmec_status_t stop(const void *binding, bool faulted)
{
    fixture_t *fixture = (fixture_t *)binding;
    fixture->stopped_faulted = faulted;
    return fixture->stop_status;
}

static rmec_status_t now_us(const void *binding, uint32_t *now)
{
    clock_fixture = (fixture_t *)binding;
    *now = clock_fixture->now;
    return clock_fixture->time_status;
}

static void wait_for_poll(void)
{
    ++waits;
    if (clock_fixture->frozen_waits != 0U) {
        --clock_fixture->frozen_waits;
    } else {
        clock_fixture->now += 1000U;
    }
}

static rmec_status_t try_write(const void *binding, uint8_t value)
{
    fixture_t *fixture = (fixture_t *)binding;
    fixture->now += fixture->probe_cost;
    if (fixture->used == fixture->ready) {
        return fixture->empty_status;
    }
    fixture->bytes[fixture->used++] = value;
    return RMEC_OK;
}

static rmec_status_t try_read(const void *binding, uint8_t *value, uint32_t *faults)
{
    fixture_t *fixture = (fixture_t *)binding;
    fixture->now += fixture->probe_cost;
    if (fixture->used == fixture->ready) {
        if (fixture->empty_status == RMEC_ERROR_HARDWARE) {
            *faults = RMEC_UART_RX_OVERRUN | RMEC_UART_RX_FRAMING;
        }
        return fixture->empty_status;
    }
    *value = fixture->bytes[fixture->used++];
    return RMEC_OK;
}

static const rmec_uart_backend_t backend = {
    .context_status = context_status,
    .configure = configure,
    .stop = stop,
    .now_us = now_us,
    .wait_for_poll = wait_for_poll,
    .stalled_wait_limit = 3U,
    .try_write = try_write,
    .try_read = try_read,
};

static const rmec_uart_config_t config = {
    .baud_rate = 115200U,
    .data_bits = 8U,
    .stop_bits = 1U,
    .parity = RMEC_UART_PARITY_NONE,
    .tx_enabled = true,
    .rx_enabled = true,
};

static rmec_uart_t fixture_uart(fixture_t *fixture)
{
    fixture->empty_status = RMEC_ERROR_BUSY;
    return (rmec_uart_t){.backend = &backend, .binding = fixture};
}

static void configuration(void)
{
    fixture_t fixture = {0};
    rmec_uart_t uart = fixture_uart(&fixture);
    rmec_uart_config_t bad = config;
    CHECK(rmec_uart_init(&uart, NULL) == RMEC_ERROR_INVALID_PARAM);
    bad.baud_rate = 0U;
    CHECK(rmec_uart_init(&uart, &bad) == RMEC_ERROR_INVALID_PARAM);
    bad = config;
    bad.data_bits = 6U;
    CHECK(rmec_uart_init(&uart, &bad) == RMEC_ERROR_INVALID_PARAM);
    bad.data_bits = 9U;
    CHECK(rmec_uart_init(&uart, &bad) == RMEC_ERROR_NOT_SUPPORTED);
    bad = config;
    bad.parity = (rmec_uart_parity_t)9;
    CHECK(rmec_uart_init(&uart, &bad) == RMEC_ERROR_INVALID_PARAM);
    bad = config;
    bad.stop_bits = 3U;
    CHECK(rmec_uart_init(&uart, &bad) == RMEC_ERROR_INVALID_PARAM);
    bad = config;
    bad.tx_enabled = false;
    bad.rx_enabled = false;
    CHECK(rmec_uart_init(&uart, &bad) == RMEC_ERROR_INVALID_PARAM);
    CHECK(fixture.configs == 0U);
    CHECK(rmec_uart_init(&uart, &config) == RMEC_OK);
    rmec_uart_config_t rx_only = {
        .baud_rate = 9600U,
        .data_bits = 7U,
        .stop_bits = 2U,
        .parity = RMEC_UART_PARITY_ODD,
        .rx_enabled = true,
    };
    CHECK(rmec_uart_configure(&uart, &rx_only) == RMEC_OK);
    CHECK(fixture.reconfigured && fixture.configs == 2U);
    uint8_t byte = 0;
    size_t done = 9;
    CHECK(rmec_uart_write(&uart, &byte, 1U, 0U, &done) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(done == 0U);
    rx_only.tx_enabled = true;
    rx_only.rx_enabled = false;
    CHECK(rmec_uart_configure(&uart, &rx_only) == RMEC_OK);
    CHECK(rmec_uart_read(&uart, &byte, 1U, 0U, &done) == RMEC_ERROR_NOT_SUPPORTED);
    byte = 0xff;
    fixture.ready = 1;
    CHECK(rmec_uart_write(&uart, &byte, 1U, 0U, &done) == RMEC_OK);
    CHECK(done == 1U && fixture.bytes[0] == 0x7fU);
    rx_only.rx_enabled = true;
    CHECK(rmec_uart_configure(&uart, &rx_only) == RMEC_OK);
    fixture.used = 0;
    fixture.bytes[0] = 0xffU;
    CHECK(rmec_uart_read(&uart, &byte, 1U, 0U, &done) == RMEC_OK && byte == 0x7fU);
}

static void state(void)
{
    fixture_t fixture = {0};
    rmec_uart_t uart = fixture_uart(&fixture);
    rmec_uart_status_t status;
    CHECK(rmec_uart_get_status(&uart, &status) == RMEC_OK);
    CHECK(status.state == RMEC_UART_UNINITIALIZED);
    CHECK(rmec_uart_configure(&uart, &config) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_uart_deinit(&uart) == RMEC_ERROR_NOT_INITIALIZED);
    fixture.configure_status = RMEC_ERROR_HARDWARE;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_uart_get_status(&uart, &status) == RMEC_OK);
    CHECK(status.state == RMEC_UART_FAULTED);
    CHECK(rmec_uart_init(&uart, &config) == RMEC_ERROR_BUSY);
    CHECK(rmec_uart_configure(&uart, &config) == RMEC_ERROR_HARDWARE);
    CHECK(fixture.configs == 1U);
    CHECK(rmec_uart_deinit(&uart) == RMEC_OK && fixture.stopped_faulted);
    fixture.configure_status = RMEC_OK;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_OK);
    CHECK(rmec_uart_init(&uart, &config) == RMEC_ERROR_BUSY);
    fixture.stop_status = RMEC_ERROR_BUSY;
    CHECK(rmec_uart_deinit(&uart) == RMEC_ERROR_BUSY);
    fixture.configure_status = RMEC_ERROR_BUSY;
    CHECK(rmec_uart_configure(&uart, &config) == RMEC_ERROR_BUSY);
    CHECK(rmec_uart_get_status(&uart, &status) == RMEC_OK && status.state == RMEC_UART_READY);
    fixture.stop_status = RMEC_OK;
    CHECK(rmec_uart_deinit(&uart) == RMEC_OK);
    fixture.configure_status = RMEC_OK;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_OK);
    fixture.configure_status = RMEC_ERROR_HARDWARE;
    CHECK(rmec_uart_configure(&uart, &config) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_uart_get_status(&uart, &status) == RMEC_OK && status.state == RMEC_UART_FAULTED);
}

static void tx(void)
{
    fixture_t fixture = {.ready = 3};
    rmec_uart_t uart = fixture_uart(&fixture);
    size_t done = 9;
    const uint8_t data[] = {0, 0xff, 0xa5};
    CHECK(rmec_uart_init(&uart, &config) == RMEC_OK);
    CHECK(rmec_uart_write(&uart, NULL, 0U, 0U, &done) == RMEC_OK && done == 0U);
    CHECK(rmec_uart_write(&uart, NULL, 1U, 0U, &done) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_uart_write(&uart, data, 1U, 0U, NULL) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_uart_write(&uart, data, 257U, 0U, &done) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_uart_write(&uart, data, sizeof(data), 0U, &done) == RMEC_OK);
    CHECK(done == sizeof(data) && memcmp(fixture.bytes, data, sizeof(data)) == 0);
    fixture.used = 0;
    fixture.ready = 2;
    CHECK(rmec_uart_write(&uart, data, sizeof(data), 0U, &done) == RMEC_ERROR_TIMEOUT);
    CHECK(done == 2U && waits == 0U);
    fixture.used = 0;
    fixture.empty_status = RMEC_ERROR_HARDWARE;
    CHECK(rmec_uart_write(&uart, data, sizeof(data), 10U, &done) == RMEC_ERROR_HARDWARE);
    CHECK(done == 2U);
}

static void rx(void)
{
    fixture_t fixture = {.ready = 2, .bytes = {0x00, 0xff}};
    rmec_uart_t uart = fixture_uart(&fixture);
    uint8_t data[] = {0x55, 0x55, 0x55};
    size_t done;
    rmec_uart_status_t status;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_OK);
    CHECK(rmec_uart_read(&uart, NULL, 0U, 0U, &done) == RMEC_OK && done == 0U);
    CHECK(rmec_uart_read(&uart, NULL, 1U, 0U, &done) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_uart_read(&uart, data, 2U, 1U, &done) == RMEC_OK && done == 2U);
    CHECK(data[0] == 0 && data[1] == 0xff && data[2] == 0x55);
    fixture.used = 0;
    CHECK(rmec_uart_read(&uart, data, sizeof(data), 1U, &done) == RMEC_ERROR_TIMEOUT);
    CHECK(done == 2U && data[2] == 0x55 && waits == 1U);
    fixture.used = 0;
    fixture.empty_status = RMEC_ERROR_HARDWARE;
    CHECK(rmec_uart_read(&uart, data, sizeof(data), 0U, &done) == RMEC_ERROR_HARDWARE);
    CHECK(done == 2U && data[2] == 0x55);
    CHECK(rmec_uart_get_status(&uart, &status) == RMEC_OK);
    CHECK(status.state == RMEC_UART_READY && status.last_io_status == RMEC_ERROR_HARDWARE);
    CHECK(status.last_rx_faults == (RMEC_UART_RX_OVERRUN | RMEC_UART_RX_FRAMING));
    fixture.used = 0;
    CHECK(rmec_uart_read(&uart, data, 1U, 0U, &done) == RMEC_OK && done == 1U);
    CHECK(rmec_uart_get_status(&uart, &status) == RMEC_OK && status.last_rx_faults == 0U);
}

static void deadline(void)
{
    fixture_t fixture = {.ready = 4, .now = UINT32_MAX - 500U, .probe_cost = 600U};
    rmec_uart_t uart = fixture_uart(&fixture);
    const uint8_t bytes[] = {0, 1, 2, 3};
    size_t done;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_OK);
    CHECK(rmec_uart_write(&uart, bytes, 4U, UINT32_MAX, &done) == RMEC_ERROR_INVALID_PARAM);
    CHECK(done == 0U && fixture.used == 0U);
    CHECK(rmec_uart_write(&uart, bytes, 4U, 1U, &done) == RMEC_ERROR_TIMEOUT);
    CHECK(done == 2U && fixture.now == 699U && waits == 0U);
    fixture.ready = fixture.used;
    CHECK(rmec_uart_write(&uart, bytes, 1U, 10U, &done) == RMEC_ERROR_TIMEOUT);
    CHECK(done == 0U && waits > 0U);
    fixture.time_status = RMEC_ERROR_HARDWARE;
    CHECK(rmec_uart_write(&uart, bytes, 1U, 10U, &done) == RMEC_ERROR_HARDWARE);
    CHECK(done == 0U);

    fixture.time_status = RMEC_OK;
    fixture.probe_cost = 0U;
    const uint32_t start = fixture.now;
    CHECK(rmec_uart_write(&uart, bytes, 1U, RMEC_UART_MAX_TIMEOUT_MS, &done) == RMEC_ERROR_TIMEOUT);
    CHECK(done == 0U && fixture.now - start == RMEC_UART_MAX_TIMEOUT_MS * 1000U);
    fixture.frozen_waits = 2U;
    CHECK(rmec_uart_write(&uart, bytes, 1U, 2U, &done) == RMEC_ERROR_TIMEOUT);
    CHECK(done == 0U && fixture.frozen_waits == 0U);
    fixture.frozen_waits = 3U;
    fixture.ready = fixture.used + 1U;
    CHECK(rmec_uart_write(&uart, bytes, 2U, 1U, &done) == RMEC_ERROR_HARDWARE);
    CHECK(done == 1U && fixture.frozen_waits == 0U);
    rmec_uart_status_t status;
    CHECK(rmec_uart_get_status(&uart, &status) == RMEC_OK && status.last_io_status == RMEC_ERROR_HARDWARE);
    CHECK(rmec_uart_write(&uart, bytes, 1U, 0U, &done) == RMEC_ERROR_TIMEOUT);
    CHECK(done == 0U);
}

static void transfer_limit(void)
{
    fixture_t fixture = {.ready = RMEC_UART_MAX_TRANSFER_BYTES};
    rmec_uart_t uart = fixture_uart(&fixture);
    uint8_t data[RMEC_UART_MAX_TRANSFER_BYTES + 2];
    size_t done;

    for (size_t i = 0; i < RMEC_UART_MAX_TRANSFER_BYTES; ++i) {
        data[i + 1] = (uint8_t)i;
    }
    CHECK(rmec_uart_init(&uart, &config) == RMEC_OK);
    CHECK(rmec_uart_write(&uart, data + 1, RMEC_UART_MAX_TRANSFER_BYTES, 0U, &done) == RMEC_OK);
    CHECK(done == RMEC_UART_MAX_TRANSFER_BYTES);
    CHECK(memcmp(fixture.bytes, data + 1, done) == 0);

    fixture.used = 0;
    memset(data, 0xaa, sizeof(data));
    CHECK(rmec_uart_read(&uart, data + 1, RMEC_UART_MAX_TRANSFER_BYTES, 0U, &done) == RMEC_OK);
    CHECK(done == RMEC_UART_MAX_TRANSFER_BYTES);
    CHECK(memcmp(fixture.bytes, data + 1, done) == 0);
    CHECK(data[0] == 0xaa && data[sizeof(data) - 1] == 0xaa);
}

static void context(void)
{
    fixture_t fixture = {.ready = 1};
    rmec_uart_t uart = fixture_uart(&fixture);
    size_t done;
    uint8_t byte = 0;
    rmec_uart_status_t status;
    CHECK(rmec_uart_write(&uart, &byte, 1U, 0U, &done) == RMEC_ERROR_NOT_INITIALIZED);
    setup_context = RMEC_ERROR_NOT_SUPPORTED;
    transfer_context = RMEC_ERROR_NOT_SUPPORTED;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(rmec_uart_get_status(&uart, &status) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(rmec_uart_deinit(&uart) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(rmec_uart_read(&uart, &byte, 1U, 0U, &done) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(fixture.configs == 0U && fixture.used == 0U);
    setup_context = RMEC_OK;
    CHECK(rmec_uart_init(&uart, &config) == RMEC_OK);
    transfer_context = RMEC_ERROR_NOT_INITIALIZED;
    CHECK(rmec_uart_write(&uart, &byte, 1U, 1U, &done) == RMEC_ERROR_NOT_INITIALIZED);
    transfer_context = RMEC_ERROR_BUSY;
    CHECK(rmec_uart_write(&uart, &byte, 1U, 1U, &done) == RMEC_ERROR_BUSY);
    transfer_context = RMEC_OK;
    CHECK(rmec_uart_write(&uart, &byte, 1U, 1U, &done) == RMEC_OK && done == 1U);
}

static void ownership(void)
{
    fixture_t first = {.ready = 1};
    fixture_t second = {.ready = 1};
    rmec_uart_t a = fixture_uart(&first);
    rmec_uart_t b = fixture_uart(&second);
    const uint8_t a_value = 0x55;
    const uint8_t b_value = 0xaa;
    size_t done;
    CHECK(rmec_uart_init(&a, &config) == RMEC_OK);
    CHECK(rmec_uart_init(&b, &config) == RMEC_OK);
    CHECK(rmec_uart_write(&a, &a_value, 1U, 0U, &done) == RMEC_OK && done == 1U);
    CHECK(rmec_uart_write(&b, &b_value, 1U, 0U, &done) == RMEC_OK && done == 1U);
    CHECK(first.bytes[0] == a_value && second.bytes[0] == b_value);
    CHECK(rmec_uart_deinit(&a) == RMEC_OK);
    CHECK(rmec_uart_write(&b, &b_value, 1U, 0U, &done) == RMEC_ERROR_TIMEOUT);
}

int main(int argc, char **argv)
{
    static const struct {
        const char *name;
        void (*run)(void);
    } suites[] = {
        {"configuration", configuration},
        {"state", state},
        {"tx", tx},
        {"rx", rx},
        {"deadline", deadline},
        {"context", context},
        {"ownership", ownership},
        {"transfer_limit", transfer_limit},
    };
    CHECK(argc == 2);
    for (size_t i = 0; i < sizeof(suites) / sizeof(suites[0]); ++i) {
        if (strcmp(argv[1], suites[i].name) == 0) {
            suites[i].run();
            printf("PASS: UART %s\n", argv[1]);
            return EXIT_SUCCESS;
        }
    }
    return EXIT_FAILURE;
}
