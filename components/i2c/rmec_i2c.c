#include "rmec_i2c_backend.h"

enum { UNINITIALIZED, READY, ACTIVE, FAULTED };
enum { MAX_POLLS_WITHOUT_TICK = 100000U };
enum { RECOVERY_TIMEOUT_MS = 2U };

typedef struct {
    uint32_t start;
    uint32_t duration;
    uint32_t last_elapsed;
    unsigned int stalled_polls;
} i2c_deadline_t;

static rmec_status_t check_context(const rmec_i2c_t *bus, bool transfer)
{
    if (bus == NULL || bus->backend == NULL || bus->binding == NULL ||
        bus->time == NULL || bus->time->now_ms == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    return bus->backend->context_status(transfer);
}

rmec_status_t rmec_i2c_init(rmec_i2c_t *bus, const rmec_i2c_config_t *config)
{
    if (config == NULL || config->scl_hz == 0U) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    const rmec_status_t context = check_context(bus, false);
    if (context != RMEC_OK) {
        return context;
    }
    unsigned int expected = UNINITIALIZED;
    if (!atomic_compare_exchange_strong(&bus->state, &expected, ACTIVE)) {
        return RMEC_ERROR_BUSY;
    }
    const rmec_status_t status = bus->backend->configure(bus->binding, config);
    atomic_store(&bus->state, status == RMEC_OK ? READY : UNINITIALIZED);
    return status;
}

rmec_status_t rmec_i2c_deinit(rmec_i2c_t *bus)
{
    const rmec_status_t context = check_context(bus, false);
    if (context != RMEC_OK) {
        return context;
    }
    unsigned int expected = atomic_load(&bus->state);
    if (expected == UNINITIALIZED) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    if (expected == ACTIVE || !atomic_compare_exchange_strong(&bus->state, &expected, ACTIVE)) {
        return RMEC_ERROR_BUSY;
    }
    bus->backend->release(bus->binding);
    atomic_store(&bus->state, UNINITIALIZED);
    return RMEC_OK;
}

static rmec_status_t check_deadline(const rmec_i2c_t *bus, i2c_deadline_t *deadline)
{
    const uint32_t elapsed = rmec_time_elapsed_ms(bus->time, deadline->start);
    if (elapsed >= deadline->duration) {
        return RMEC_ERROR_TIMEOUT;
    }
    if (elapsed != deadline->last_elapsed) {
        deadline->last_elapsed = elapsed;
        deadline->stalled_polls = 0U;
    }
    /* Also bound polling if the caller's time source stops. */
    if (++deadline->stalled_polls >= MAX_POLLS_WITHOUT_TICK) {
        return RMEC_ERROR_HARDWARE;
    }
    return RMEC_OK;
}

static rmec_status_t wait_step(const rmec_i2c_t *bus, rmec_i2c_step_t step, rmec_i2c_io_t *io,
                               i2c_deadline_t *deadline, rmec_i2c_reason_t *reason)
{
    rmec_status_t status;
    do {
        status = check_deadline(bus, deadline);
        if (status == RMEC_ERROR_TIMEOUT) {
            *reason = step == RMEC_I2C_IDLE ? RMEC_I2C_REASON_BUS_BUSY : RMEC_I2C_REASON_TIMEOUT;
            return status;
        }
        if (status != RMEC_OK) {
            *reason = RMEC_I2C_REASON_OTHER_HARDWARE;
            return status;
        }
        status = bus->backend->poll(bus->binding, step, io, reason);
    } while (status == RMEC_ERROR_BUSY);
    return status;
}

static rmec_status_t transfer_phases(const rmec_i2c_t *bus, rmec_i2c_io_t *io,
                                     const uint8_t *tx, size_t tx_len,
                                     i2c_deadline_t *deadline, rmec_i2c_reason_t *reason)
{
    rmec_status_t status = wait_step(bus, RMEC_I2C_IDLE, io, deadline, reason);
    if (tx_len != 0U && status == RMEC_OK) {
        status = wait_step(bus, RMEC_I2C_START_WRITE, io, deadline, reason);
        if (status == RMEC_OK) {
            status = wait_step(bus, RMEC_I2C_ADDRESS_WRITE, io, deadline, reason);
        }
        for (size_t i = 0U; i < tx_len && status == RMEC_OK; ++i) {
            io->tx_byte = tx[i];
            status = wait_step(bus, RMEC_I2C_WRITE, io, deadline, reason);
        }
        if (status == RMEC_OK) {
            status = wait_step(bus, RMEC_I2C_WRITE_DONE, io, deadline, reason);
        }
    }
    if (io->rx_remaining != 0U && status == RMEC_OK) {
        status = wait_step(bus, RMEC_I2C_START_READ, io, deadline, reason);
        if (status == RMEC_OK) {
            status = wait_step(bus, RMEC_I2C_ADDRESS_READ, io, deadline, reason);
        }
        while (io->rx_remaining != 0U && status == RMEC_OK) {
            status = wait_step(bus, RMEC_I2C_READ, io, deadline, reason);
            if (status == RMEC_OK) {
                io->rx += io->received;
                io->rx_remaining -= io->received;
            }
        }
    }
    if (status == RMEC_OK) {
        status = wait_step(bus, RMEC_I2C_FINISH, io, deadline, reason);
        if (status == RMEC_OK && rmec_time_elapsed_ms(bus->time, deadline->start) >= deadline->duration) {
            *reason = RMEC_I2C_REASON_TIMEOUT;
            status = RMEC_ERROR_TIMEOUT;
        }
    }
    return status;
}

static bool recover(const rmec_i2c_t *bus, rmec_i2c_reason_t reason)
{
    /* Allow a requested STOP to reach the bus even after the transfer expires. */
    i2c_deadline_t deadline = {
        .start = rmec_time_now_ms(bus->time), .duration = RECOVERY_TIMEOUT_MS,
    };
    while (check_deadline(bus, &deadline) == RMEC_OK) {
        const rmec_status_t status = bus->backend->abort(bus->binding, reason, false);
        if (status != RMEC_ERROR_BUSY) {
            return status == RMEC_OK;
        }
    }
    return bus->backend->abort(bus->binding, reason, true) == RMEC_OK;
}

rmec_status_t rmec_i2c_transfer(rmec_i2c_t *bus, uint8_t address_7bit,
                               const uint8_t *tx, size_t tx_len,
                               uint8_t *rx, size_t rx_len,
                               uint32_t timeout_ms, rmec_i2c_result_t *result)
{
    rmec_i2c_result_t diagnostic = { RMEC_I2C_REASON_NONE, false };
    if (result != NULL) {
        *result = diagnostic;
    }
    if (address_7bit < 0x08U || address_7bit > 0x77U ||
        tx_len > RMEC_I2C_MAX_PHASE_BYTES || rx_len > RMEC_I2C_MAX_PHASE_BYTES ||
        (tx_len == 0U && rx_len == 0U) || (tx_len != 0U && tx == NULL) ||
        (rx_len != 0U && rx == NULL) || timeout_ms == 0U || timeout_ms > RMEC_I2C_MAX_TIMEOUT_MS) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    const rmec_status_t context = check_context(bus, true);
    if (context != RMEC_OK) {
        return context;
    }
    unsigned int expected = READY;
    if (!atomic_compare_exchange_strong(&bus->state, &expected, ACTIVE)) {
        if (expected == FAULTED) {
            if (result != NULL) {
                result->needs_reinit = true;
            }
            return RMEC_ERROR_HARDWARE;
        }
        return expected == UNINITIALIZED ? RMEC_ERROR_NOT_INITIALIZED : RMEC_ERROR_BUSY;
    }

    i2c_deadline_t deadline = { .start = rmec_time_now_ms(bus->time), .duration = timeout_ms };
    rmec_i2c_io_t io = {
        .address_7bit = address_7bit, .rx = rx, .tx_length = tx_len, .rx_remaining = rx_len,
        .restart = tx_len != 0U && rx_len != 0U,
    };
    const rmec_status_t status = transfer_phases(bus, &io, tx, tx_len, &deadline, &diagnostic.reason);
    if (status != RMEC_OK && io.started) {
        diagnostic.needs_reinit = !recover(bus, diagnostic.reason);
    }
    atomic_store(&bus->state, diagnostic.needs_reinit ? FAULTED : READY);
    if (result != NULL) {
        *result = diagnostic;
    }
    return status;
}
