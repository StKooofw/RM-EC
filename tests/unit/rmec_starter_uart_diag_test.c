#include <stdio.h>
#include <stdlib.h>
#include "rmec_uart_backend.h"
#include "../../robots/starter/uart_diagnostics.c"

#define CHECK(expr)                                                        \
    do {                                                                   \
        if (!(expr)) {                                                     \
            fprintf(stderr, "%d: %s\n", __LINE__, #expr);                  \
            exit(1);                                                       \
        }                                                                  \
    } while (0)

static TickType_t tick;
static unsigned delays, sent, busy;
static rmec_status_t failure;

TickType_t xTaskGetTickCount(void) { return tick; }

void vTaskDelay(TickType_t ticks)
{
    CHECK(++delays <= 100U);
    tick += ticks;
}

TaskHandle_t xTaskCreateStatic(void (*entry)(void *), const char *name, configSTACK_DEPTH_TYPE words,
                              void *arg, UBaseType_t priority, StackType_t *stack, StaticTask_t *storage)
{
    (void)entry; (void)name; (void)words; (void)arg; (void)priority; (void)stack;
    return storage;
}

static rmec_status_t context(bool transfer)
{
    CHECK(transfer);
    return RMEC_OK;
}

static rmec_status_t transmit(const void *binding, uint8_t byte)
{
    (void)binding;
    CHECK(byte == 'a' + sent);
    if (sent > 0 && busy > 0) {
        --busy;
        return failure;
    }
    ++sent;
    return RMEC_OK;
}

static const rmec_uart_backend_t backend = {.context_status = context, .try_write = transmit};
rmec_uart_t dmmc02_uart1 = {
    .backend = &backend, .config = {.tx_enabled = true, .data_bits = 8}, .status = {.state = RMEC_UART_READY},
};

int main(void)
{
    CHECK(rmec_diag_outbox_enqueue(&outbox, "abc", 3));
    failure = RMEC_ERROR_BUSY;
    busy = 3;
    CHECK(drain() && sent == 3 && rmec_starter_uart_diag_observation.bytes_accepted == 3);
    CHECK(rmec_starter_uart_diag_observation.write_status == RMEC_OK);
    CHECK(!rmec_starter_uart_diag_observation.stalled);

    CHECK(rmec_diag_outbox_enqueue(&outbox, "abc", 3));
    sent = delays = 0;
    tick = UINT32_MAX - 4U;
    busy = 1000;
    CHECK(!drain());
    CHECK(delays == 10U && rmec_starter_uart_diag_observation.stalled);
    CHECK(sent == 1 && outbox.offset == 1 && rmec_starter_uart_diag_observation.bytes_accepted == 4);
    CHECK(rmec_starter_uart_diag_observation.write_status == RMEC_ERROR_TIMEOUT);
    failure = RMEC_ERROR_HARDWARE;
    delays = 0;
    CHECK(!drain() && sent == 1 && outbox.offset == 1);
    CHECK(delays == 0);
    CHECK(rmec_starter_uart_diag_observation.write_status == RMEC_ERROR_HARDWARE);
    return 0;
}
