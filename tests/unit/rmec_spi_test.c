#include "rmec_spi_backend.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                            \
    do {                                                                                            \
        if (!(condition)) {                                                                         \
            fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #condition);                          \
            exit(EXIT_FAILURE);                                                                     \
        }                                                                                           \
    } while (0)

static uint32_t tick;
static rmec_status_t context_result;
static const rmec_spi_config_t config = {RMEC_SPI_MODE_3, 500000U};
static uint32_t now(void) { return tick; }
static const rmec_time_source_t time_source = {.now_ms = now};

typedef struct {
    rmec_status_t configure, begin, stop, abort;
    unsigned int configured, begun, stopped, aborted, finished, pending_polls;
    size_t length, tx_count, rx_count;
    uint8_t tx[RMEC_SPI_MAX_TRANSFER_BYTES];
    uint32_t step_ms;
    size_t fault_at;
    bool stall_rx, stall_finish;
    rmec_spi_t *reenter;
    rmec_spi_config_t applied;
} mock_t;

static rmec_status_t context_status(bool transfer)
{
    (void)transfer;
    return context_result;
}

static rmec_status_t configure(void *binding, const rmec_spi_config_t *cfg)
{
    mock_t *mock = binding;
    ++mock->configured;
    mock->applied = *cfg;
    return cfg->max_sck_hz < 250000U ? RMEC_ERROR_NOT_SUPPORTED : mock->configure;
}

static rmec_status_t stop(void *binding)
{
    mock_t *mock = binding;
    ++mock->stopped;
    return mock->stop;
}

static rmec_status_t begin(void *binding, size_t len)
{
    mock_t *mock = binding;
    ++mock->begun;
    mock->length = len;
    mock->tx_count = mock->rx_count = 0U;
    return mock->begin;
}

static rmec_status_t poll_step(void *binding, rmec_spi_step_t step, uint8_t *byte)
{
    mock_t *mock = binding;
    if (mock->reenter != NULL) {
        size_t completed = 1U;
        CHECK(rmec_spi_init(mock->reenter, &config) == RMEC_ERROR_BUSY);
        CHECK(rmec_spi_deinit(mock->reenter) == RMEC_ERROR_BUSY);
        CHECK(rmec_spi_transfer(mock->reenter, NULL, NULL, 0U, 0U, &completed) == RMEC_ERROR_BUSY);
        CHECK(completed == 0U);
        mock->reenter = NULL;
    }
    tick += mock->step_ms;
    if ((step == RMEC_SPI_RX && mock->stall_rx) ||
        (step == RMEC_SPI_FINISH && mock->stall_finish)) {
        ++mock->pending_polls;
        return RMEC_ERROR_BUSY;
    }
    if (step == RMEC_SPI_TX) {
        CHECK(mock->tx_count == mock->rx_count && mock->tx_count < mock->length);
        mock->tx[mock->tx_count++] = *byte;
    } else if (step == RMEC_SPI_RX) {
        CHECK(mock->tx_count == mock->rx_count + 1U);
        if (mock->fault_at && mock->fault_at == mock->tx_count) {
            return RMEC_ERROR_HARDWARE;
        }
        *byte = (uint8_t)(mock->tx[mock->rx_count++] ^ 0x5aU);
    } else {
        CHECK(mock->tx_count == mock->length && mock->rx_count == mock->length);
        ++mock->finished;
    }
    return RMEC_OK;
}

static rmec_status_t abort_transfer(void *binding)
{
    mock_t *mock = binding;
    ++mock->aborted;
    return mock->abort;
}

static const rmec_spi_backend_t backend = {
    context_status, configure, stop, begin, poll_step, abort_transfer,
};

static rmec_spi_t bus_for(mock_t *mock)
{
    return (rmec_spi_t){.backend = &backend, .binding = mock, .time = &time_source};
}

static void lifecycle(void)
{
    mock_t mock = {0};
    rmec_spi_t bus = bus_for(&mock);
    CHECK(rmec_spi_deinit(&bus) == RMEC_ERROR_NOT_INITIALIZED);
    mock.configure = RMEC_ERROR_HARDWARE;
    CHECK(rmec_spi_init(&bus, &config) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_spi_deinit(&bus) == RMEC_ERROR_NOT_INITIALIZED && mock.stopped == 0U);
    mock.configure = RMEC_OK;
    CHECK(rmec_spi_init(&bus, &config) == RMEC_OK);
    CHECK(rmec_spi_init(&bus, &config) == RMEC_ERROR_BUSY && mock.configured == 2U);
    CHECK(rmec_spi_deinit(&bus) == RMEC_OK && mock.stopped == 1U);
    CHECK(rmec_spi_deinit(&bus) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_spi_init(&bus, &config) == RMEC_OK && mock.configured == 3U);
}

static void validation(void)
{
    mock_t mock = {0};
    rmec_spi_t bus = bus_for(&mock);
    uint8_t data = 0U;
    size_t done = 99U;
    CHECK(rmec_spi_init(NULL, &config) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_spi_init(&bus, NULL) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_spi_init(&bus, &(rmec_spi_config_t){(rmec_spi_mode_t)-1, 500000U}) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_spi_init(&bus, &(rmec_spi_config_t){RMEC_SPI_MODE_0, 0U}) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_spi_transfer(&bus, &data, NULL, 1U, 1U, &done) == RMEC_ERROR_NOT_INITIALIZED && !done);
    CHECK(rmec_spi_deinit(NULL) == RMEC_ERROR_INVALID_PARAM);
    CHECK(mock.configured == 0U && mock.begun == 0U);
    CHECK(rmec_spi_init(&bus, &(rmec_spi_config_t){RMEC_SPI_MODE_0, 1000U}) == RMEC_ERROR_NOT_SUPPORTED);
    for (unsigned int mode = RMEC_SPI_MODE_0; mode <= RMEC_SPI_MODE_3; ++mode) {
        CHECK(rmec_spi_init(&bus, &(rmec_spi_config_t){(rmec_spi_mode_t)mode, 500000U}) == RMEC_OK);
        CHECK(mock.applied.mode == (rmec_spi_mode_t)mode && mock.applied.max_sck_hz == 500000U);
        if (mode != RMEC_SPI_MODE_3) {
            CHECK(rmec_spi_deinit(&bus) == RMEC_OK);
        }
    }
    CHECK(rmec_spi_transfer(&bus, NULL, NULL, 0U, 0U, &done) == RMEC_OK && !done);
    CHECK(rmec_spi_transfer(&bus, NULL, NULL, 1U, 1U, &done) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_spi_transfer(&bus, &data, NULL, 1U, 1U, NULL) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_spi_transfer(&bus, &data, NULL, 257U, 1U, &done) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_spi_transfer(&bus, &data, NULL, 1U, 1001U, &done) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_spi_transfer(&bus, &data, NULL, 1U, 0U, &done) == RMEC_ERROR_TIMEOUT);
    CHECK(mock.begun == 0U && done == 0U);
    context_result = RMEC_ERROR_NOT_SUPPORTED;
    CHECK(rmec_spi_transfer(&bus, &data, NULL, 1U, 9U, &done) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(rmec_spi_deinit(&bus) == RMEC_ERROR_NOT_SUPPORTED && mock.stopped == 3U);
}

static void transfer(void)
{
    mock_t mock = {0};
    rmec_spi_t bus = bus_for(&mock);
    uint8_t data[258] = {0};
    size_t done;
    CHECK(rmec_spi_init(&bus, &config) == RMEC_OK);
    for (size_t len = 1U; len <= 256U; len += 255U) {
        for (size_t i = 0U; i < len; ++i) {
            data[i + 1U] = (uint8_t)i;
        }
        CHECK(rmec_spi_transfer(&bus, data + 1, NULL, len, 1U, &done) == RMEC_OK);
        CHECK(done == len && mock.rx_count == len && memcmp(mock.tx, data + 1, len) == 0);
        CHECK(rmec_spi_transfer(&bus, NULL, data + 1, len, 1U, &done) == RMEC_OK);
        CHECK(done == len && mock.rx_count == len);
        for (size_t i = 0U; i < len; ++i) {
            CHECK(mock.tx[i] == 0xffU && data[i + 1U] == 0xa5U);
        }
        CHECK(rmec_spi_transfer(&bus, data + 1, data + 1, len, 1000U, &done) == RMEC_OK);
        for (size_t i = 0U; i < len; ++i) {
            CHECK(mock.tx[i] == 0xa5U && data[i + 1U] == 0xffU);
        }
    }
    CHECK(done == 256U && mock.finished == 6U && data[0] == 0U && data[257] == 0U);
    const uint8_t tx[] = {0x00U, 0x20U, 0xffU};
    CHECK(rmec_spi_transfer(&bus, tx, data + 1, sizeof(tx), 1U, &done) == RMEC_OK);
    CHECK(done == sizeof(tx) && data[1] == 0x5aU && data[2] == 0x7aU && data[3] == 0xa5U);
}

static void deadline(void)
{
    mock_t mock = {.step_ms = 1U};
    rmec_spi_t bus = bus_for(&mock);
    uint8_t rx[3] = {1U, 2U, 3U};
    size_t done;
    CHECK(rmec_spi_init(&bus, &config) == RMEC_OK);
    tick = UINT32_MAX;
    CHECK(rmec_spi_transfer(&bus, NULL, rx, sizeof(rx), 3U, &done) == RMEC_ERROR_TIMEOUT);
    CHECK(tick == 2U && done == 1U && mock.tx_count == 2U && mock.aborted == 1U);
    CHECK(rx[0] == 0xa5U && rx[1] == 2U && rx[2] == 3U);
    mock.stall_finish = true;
    CHECK(rmec_spi_transfer(&bus, NULL, rx, 1U, 6U, &done) == RMEC_ERROR_TIMEOUT);
    CHECK(done == 1U && mock.pending_polls == 4U && mock.aborted == 2U);
    mock.stall_rx = true;
    mock.stall_finish = false;
    mock.step_ms = 0U;
    CHECK(rmec_spi_transfer(&bus, NULL, rx, 1U, 10U, &done) == RMEC_ERROR_HARDWARE);
    CHECK(done == 0U && mock.pending_polls == 100004U && mock.aborted == 3U);
}

static void recovery(void)
{
    mock_t mock = {.fault_at = 2U};
    rmec_spi_t bus = bus_for(&mock);
    uint8_t rx[2] = {0U, 0x77U};
    size_t done;
    CHECK(rmec_spi_init(&bus, &config) == RMEC_OK);
    mock.begin = RMEC_ERROR_BUSY;
    CHECK(rmec_spi_transfer(&bus, NULL, rx, 2U, 20U, &done) == RMEC_ERROR_BUSY);
    CHECK(done == 0U && mock.aborted == 0U);
    mock.begin = RMEC_OK;
    CHECK(rmec_spi_transfer(&bus, NULL, rx, 2U, 20U, &done) == RMEC_ERROR_HARDWARE);
    CHECK(done == 1U && mock.aborted == 1U && rx[1] == 0x77U);
    mock.fault_at = 0U;
    CHECK(rmec_spi_transfer(&bus, NULL, rx, 2U, 20U, &done) == RMEC_OK && done == 2U);
    mock.fault_at = 1U;
    mock.abort = RMEC_ERROR_HARDWARE;
    CHECK(rmec_spi_transfer(&bus, NULL, rx, 2U, 20U, &done) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_spi_init(&bus, &config) == RMEC_ERROR_BUSY);
    CHECK(rmec_spi_transfer(&bus, NULL, rx, 2U, 20U, &done) == RMEC_ERROR_HARDWARE);
    CHECK(done == 0U && mock.begun == 4U);
    mock.stop = RMEC_ERROR_HARDWARE;
    CHECK(rmec_spi_deinit(&bus) == RMEC_ERROR_HARDWARE);
    mock.stop = RMEC_OK;
    CHECK(rmec_spi_deinit(&bus) == RMEC_OK && mock.stopped == 2U);
    CHECK(rmec_spi_init(&bus, &config) == RMEC_OK);
}

static void ownership(void)
{
    mock_t a = {0}, b = {0};
    rmec_spi_t bus_a = bus_for(&a), bus_b = bus_for(&b);
    uint8_t byte = 2U;
    size_t done;
    CHECK(rmec_spi_init(&bus_a, &config) == RMEC_OK);
    CHECK(rmec_spi_init(&bus_b, &config) == RMEC_OK);
    a.reenter = &bus_a;
    CHECK(rmec_spi_transfer(&bus_a, &byte, NULL, 1U, 1U, &done) == RMEC_OK);
    CHECK(a.reenter == NULL && a.begun == 1U && a.stopped == 0U && b.begun == 0U);
    CHECK(rmec_spi_deinit(&bus_a) == RMEC_OK);
    CHECK(rmec_spi_transfer(&bus_b, NULL, &byte, 1U, 1U, &done) == RMEC_OK && byte == 0xa5U);
    CHECK(a.tx[0] == 2U && b.tx[0] == 0xffU && a.stopped == 1U && b.stopped == 0U);
}

int main(int argc, char **argv)
{
    const struct { const char *name; void (*run)(void); } suites[] = {
        {"lifecycle", lifecycle}, {"validation", validation}, {"transfer", transfer},
        {"deadline", deadline}, {"recovery", recovery}, {"ownership", ownership},
    };
    CHECK(argc == 2);
    for (size_t i = 0U; i < sizeof(suites) / sizeof(suites[0]); ++i) {
        if (strcmp(argv[1], suites[i].name) == 0) {
            suites[i].run();
            return EXIT_SUCCESS;
        }
    }
    return EXIT_FAILURE;
}
