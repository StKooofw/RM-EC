#include "rmec_uart_backend.h"

static rmec_status_t configure(rmec_uart_t *uart, const rmec_uart_config_t *config,
                               bool reconfigure)
{
    if (uart == NULL || config == NULL || config->baud_rate == 0U || config->data_bits < 7U ||
        config->data_bits > 9U || (config->stop_bits != 1U && config->stop_bits != 2U) ||
        (config->parity != RMEC_UART_PARITY_NONE && config->parity != RMEC_UART_PARITY_EVEN &&
         config->parity != RMEC_UART_PARITY_ODD) ||
        (!config->tx_enabled && !config->rx_enabled)) {
        return RMEC_ERROR_INVALID_PARAM;
    }

    rmec_status_t status = uart->backend->context_status(false);
    if (status != RMEC_OK) {
        return status;
    }
    if (!reconfigure && uart->status.state != RMEC_UART_UNINITIALIZED) {
        return RMEC_ERROR_BUSY;
    }
    if (uart->status.state == RMEC_UART_FAULTED) {
        return RMEC_ERROR_HARDWARE;
    }
    if (reconfigure && uart->status.state != RMEC_UART_READY) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    if (config->data_bits == 9U) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }

    status = uart->backend->configure(uart->binding, config, reconfigure);
    if (status == RMEC_OK) {
        uart->config = *config;
        uart->status = (rmec_uart_status_t){.state = RMEC_UART_READY};
    } else if (status == RMEC_ERROR_HARDWARE) {
        uart->status.state = RMEC_UART_FAULTED;
    }
    return status;
}

rmec_status_t rmec_uart_init(rmec_uart_t *uart, const rmec_uart_config_t *config)
{
    return configure(uart, config, false);
}

rmec_status_t rmec_uart_configure(rmec_uart_t *uart, const rmec_uart_config_t *config)
{
    return configure(uart, config, true);
}

rmec_status_t rmec_uart_deinit(rmec_uart_t *uart)
{
    if (uart == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    rmec_status_t status = uart->backend->context_status(false);
    if (status != RMEC_OK) {
        return status;
    }
    if (uart->status.state == RMEC_UART_UNINITIALIZED) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    status = uart->backend->stop(uart->binding, uart->status.state == RMEC_UART_FAULTED);
    if (status == RMEC_OK || status == RMEC_ERROR_HARDWARE) {
        uart->status = (rmec_uart_status_t){0};
    }
    return status;
}

rmec_status_t rmec_uart_get_status(const rmec_uart_t *uart, rmec_uart_status_t *status)
{
    if (uart == NULL || status == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    const rmec_status_t context = uart->backend->context_status(false);
    if (context == RMEC_OK) {
        *status = uart->status;
    }
    return context;
}

static rmec_status_t transfer(rmec_uart_t *uart, bool tx, const uint8_t *src, uint8_t *dst,
                              size_t len, uint32_t timeout_ms, size_t *progress)
{
    if (progress == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    *progress = 0;
    if (uart == NULL || len > RMEC_UART_MAX_TRANSFER_BYTES ||
        timeout_ms > RMEC_UART_MAX_TIMEOUT_MS || (len != 0U && src == NULL && dst == NULL)) {
        return RMEC_ERROR_INVALID_PARAM;
    }

    const rmec_uart_backend_t *backend = uart->backend;
    const void *binding = uart->binding;
    rmec_status_t status = backend->context_status(true);
    if (status != RMEC_OK) {
        return status;
    }
    if (uart->status.state != RMEC_UART_READY) {
        return uart->status.state == RMEC_UART_FAULTED ? RMEC_ERROR_HARDWARE
                                                       : RMEC_ERROR_NOT_INITIALIZED;
    }
    if (len == 0U) {
        return RMEC_OK;
    }
    if (tx ? !uart->config.tx_enabled : !uart->config.rx_enabled) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }

    uint32_t faults = 0;
    uint32_t start = 0;
    const uint32_t budget_us = timeout_ms * 1000U;
    if (budget_us != 0U) {
        status = backend->now_us(binding, &start);
    }
    uint32_t previous = start;
    unsigned int stalled = 0U;
    while (status == RMEC_OK && *progress < len) {
        if (budget_us != 0U) {
            uint32_t now;
            status = backend->now_us(binding, &now);
            if (status != RMEC_OK) {
                break;
            }
            if (now != previous) {
                previous = now;
                stalled = 0U;
            } else if (stalled != 0U && stalled >= backend->stalled_wait_limit) {
                status = RMEC_ERROR_HARDWARE;
                break;
            }
            if (now - start >= budget_us) {
                status = RMEC_ERROR_TIMEOUT;
                break;
            }
        }
        const uint8_t mask = uart->config.data_bits == 7U ? 0x7fU : 0xffU;
        uint8_t value = 0;
        status = tx ? backend->try_write(binding, (uint8_t)(src[*progress] & mask))
                    : backend->try_read(binding, &value, &faults);
        if (status == RMEC_OK) {
            if (!tx) {
                dst[*progress] = (uint8_t)(value & mask);
            }
            ++*progress;
            stalled = 0U;
        } else if (status == RMEC_ERROR_BUSY) {
            if (budget_us == 0U) {
                status = RMEC_ERROR_TIMEOUT;
            } else {
                ++stalled;
                backend->wait_for_poll();
                status = RMEC_OK;
            }
        }
    }
    uart->status.last_io_status = status;
    if (!tx) {
        uart->status.last_rx_faults = faults;
    }
    return status;
}

rmec_status_t rmec_uart_write(rmec_uart_t *uart, const uint8_t *data, size_t len,
                              uint32_t timeout_ms, size_t *accepted)
{
    return transfer(uart, true, data, NULL, len, timeout_ms, accepted);
}

rmec_status_t rmec_uart_read(rmec_uart_t *uart, uint8_t *data, size_t len, uint32_t timeout_ms,
                             size_t *received)
{
    return transfer(uart, false, NULL, data, len, timeout_ms, received);
}
