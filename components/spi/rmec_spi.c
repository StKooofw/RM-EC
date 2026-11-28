#include "rmec_spi_backend.h"

/* Limit polling if the millisecond source stops. This is a count, not a deadline. */
enum { MAX_POLLS_WITHOUT_TICK = 100000U };

static rmec_status_t check_context(const rmec_spi_t *bus, bool transfer)
{
    if (bus == NULL || bus->backend == NULL || bus->binding == NULL ||
        bus->time == NULL || bus->time->now_ms == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    return bus->backend->context_status(transfer);
}

rmec_status_t rmec_spi_init(rmec_spi_t *bus, const rmec_spi_config_t *config)
{
    if (config == NULL || (unsigned int)config->mode > RMEC_SPI_MODE_3 || config->max_sck_hz == 0U) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    rmec_status_t status = check_context(bus, false);
    if (status != RMEC_OK) {
        return status;
    }
    unsigned int expected = RMEC_SPI_UNINITIALIZED;
    if (!atomic_compare_exchange_strong(&bus->state, &expected, RMEC_SPI_ACTIVE)) {
        return RMEC_ERROR_BUSY;
    }
    status = bus->backend->configure(bus->binding, config);
    atomic_store(&bus->state, status == RMEC_OK ? RMEC_SPI_READY : RMEC_SPI_UNINITIALIZED);
    return status;
}

rmec_status_t rmec_spi_deinit(rmec_spi_t *bus)
{
    rmec_status_t status = check_context(bus, false);
    if (status != RMEC_OK) {
        return status;
    }
    unsigned int expected = atomic_load(&bus->state);
    if (expected == RMEC_SPI_ACTIVE) {
        return RMEC_ERROR_BUSY;
    }
    if (expected == RMEC_SPI_UNINITIALIZED) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    if (!atomic_compare_exchange_strong(&bus->state, &expected, RMEC_SPI_ACTIVE)) {
        return RMEC_ERROR_BUSY;
    }
    status = bus->backend->stop(bus->binding);
    atomic_store(&bus->state, status == RMEC_OK ? RMEC_SPI_UNINITIALIZED : RMEC_SPI_FAULTED);
    return status;
}

static rmec_status_t wait_step(const rmec_spi_t *bus, rmec_spi_step_t step, uint8_t *byte,
                               uint32_t start, uint32_t timeout_ms)
{
    uint32_t last_elapsed = 0U;
    unsigned int stalled = 0U;
    for (;;) {
        const uint32_t elapsed = rmec_time_elapsed_ms(bus->time, start);
        if (elapsed >= timeout_ms) {
            return RMEC_ERROR_TIMEOUT;
        }
        if (elapsed != last_elapsed) {
            last_elapsed = elapsed;
            stalled = 0U;
        }
        const rmec_status_t status = bus->backend->poll(bus->binding, step, byte);
        if (status != RMEC_ERROR_BUSY) {
            return status;
        }
        if (++stalled == MAX_POLLS_WITHOUT_TICK) {
            return RMEC_ERROR_HARDWARE;
        }
    }
}

rmec_status_t rmec_spi_transfer(rmec_spi_t *bus, const uint8_t *tx, uint8_t *rx,
                                size_t len, uint32_t timeout_ms, size_t *completed)
{
    if (completed == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    *completed = 0U;
    if (len > RMEC_SPI_MAX_TRANSFER_BYTES || timeout_ms > RMEC_SPI_MAX_TIMEOUT_MS ||
        (len != 0U && tx == NULL && rx == NULL)) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    rmec_status_t status = check_context(bus, true);
    if (status != RMEC_OK) {
        return status;
    }
    switch (atomic_load(&bus->state)) {
    case RMEC_SPI_ACTIVE: return RMEC_ERROR_BUSY;
    case RMEC_SPI_UNINITIALIZED: return RMEC_ERROR_NOT_INITIALIZED;
    case RMEC_SPI_FAULTED: return RMEC_ERROR_HARDWARE;
    default: break;
    }
    if (len == 0U) {
        return RMEC_OK;
    }
    if (timeout_ms == 0U) {
        return RMEC_ERROR_TIMEOUT;
    }

    unsigned int expected = RMEC_SPI_READY;
    if (!atomic_compare_exchange_strong(&bus->state, &expected, RMEC_SPI_ACTIVE)) {
        return RMEC_ERROR_BUSY;
    }
    const uint32_t start = rmec_time_now_ms(bus->time);
    status = bus->backend->begin(bus->binding, len);
    if (status != RMEC_OK) {
        const bool faulted = status == RMEC_ERROR_HARDWARE && bus->backend->abort(bus->binding) != RMEC_OK;
        atomic_store(&bus->state, faulted ? RMEC_SPI_FAULTED : RMEC_SPI_READY);
        return status;
    }
    for (size_t i = 0U; i < len; ++i) {
        uint8_t byte = tx != NULL ? tx[i] : UINT8_MAX;
        status = wait_step(bus, RMEC_SPI_TX, &byte, start, timeout_ms);
        if (status == RMEC_OK) {
            status = wait_step(bus, RMEC_SPI_RX, &byte, start, timeout_ms);
        }
        if (status != RMEC_OK) {
            break;
        }
        if (rx != NULL) {
            rx[i] = byte;
        }
        ++*completed;
    }
    if (status == RMEC_OK) {
        status = wait_step(bus, RMEC_SPI_FINISH, NULL, start, timeout_ms);
        if (status == RMEC_OK && rmec_time_elapsed_ms(bus->time, start) >= timeout_ms) {
            status = RMEC_ERROR_TIMEOUT;
        }
    }
    if (status != RMEC_OK && bus->backend->abort(bus->binding) != RMEC_OK) {
        atomic_store(&bus->state, RMEC_SPI_FAULTED);
        return RMEC_ERROR_HARDWARE;
    }
    atomic_store(&bus->state, RMEC_SPI_READY);
    return status;
}
