#include "dmmc02_uart_validation.h"

#include "dmmc02_platform.h"
#include "dmmc02_uart.h"

#ifdef RMEC_DMMC02_RTOS
#include "FreeRTOS.h"
#include "task.h"
#endif

enum {
    FIFO_BURST = 8,
    MEDIUM_BYTES = 64,
    SHORT_RUNS = 1000,
    MEDIUM_RUNS = 100,
    STRESS_MS = 10000,
    IO_TIMEOUT_MS = 20,
};

/* Debugger-controlled. Set 1 for disconnected RX, or 2 for verified loopback.
 * The UART stays disabled until a test is selected. */
volatile uint32_t rmec_uart_validation_command;
volatile struct {
    rmec_status_t init_status;
    rmec_status_t timeout_status[4];
    uint32_t timeout_hal_ms[4];
    uint32_t tx_calls;
    uint32_t rx_calls;
    uint32_t tx_bytes;
    uint32_t rx_bytes;
    uint32_t short_completed;
    uint32_t medium_completed;
    uint32_t compare_errors;
    uint32_t timeouts;
    uint32_t errors;
    uint32_t elapsed_ms;
    uint32_t stack_free_words;
    bool done;
} rmec_uart_validation;

static bool exchange(uint32_t sequence, size_t length)
{
    static const uint8_t pattern[] = {0x00, 0xff, 0x55, 0xaa, 0x80, 0x01, 0xa5, 0x5a};
    for (size_t offset = 0; offset < length; offset += FIFO_BURST) {
        const size_t chunk = length - offset < FIFO_BURST ? length - offset : FIFO_BURST;
        uint8_t tx[FIFO_BURST];
        uint8_t rx[FIFO_BURST];
        for (size_t i = 0; i < chunk; ++i) {
            tx[i] = pattern[(sequence + offset + i) % sizeof(pattern)];
        }
        size_t done;
        rmec_status_t status = rmec_uart_write(&dmmc02_uart1, tx, chunk, IO_TIMEOUT_MS, &done);
        ++rmec_uart_validation.tx_calls;
        rmec_uart_validation.tx_bytes += done;
        if (status == RMEC_OK) {
            status = rmec_uart_read(&dmmc02_uart1, rx, chunk, IO_TIMEOUT_MS, &done);
            ++rmec_uart_validation.rx_calls;
            rmec_uart_validation.rx_bytes += done;
        }
        if (status != RMEC_OK) {
            if (status == RMEC_ERROR_TIMEOUT) {
                ++rmec_uart_validation.timeouts;
            } else {
                ++rmec_uart_validation.errors;
            }
            return false;
        }
        for (size_t i = 0; i < chunk; ++i) {
            if (tx[i] != rx[i]) {
                ++rmec_uart_validation.compare_errors;
                return false;
            }
        }
    }
    return true;
}

static void run(void)
{
    uint32_t command;
    do {
        rmec_delay_ms(&dmmc02_platform_time, 1U);
        command = rmec_uart_validation_command;
    } while (command != 1U && command != 2U);

    const rmec_uart_config_t config = {
        .baud_rate = 115200U,
        .data_bits = 8U,
        .stop_bits = 1U,
        .parity = RMEC_UART_PARITY_NONE,
        .tx_enabled = command == 2U,
        .rx_enabled = true,
    };
    rmec_uart_validation.init_status = rmec_uart_init(&dmmc02_uart1, &config);
    const uint32_t start = rmec_time_now_ms(&dmmc02_platform_time);
    if (rmec_uart_validation.init_status == RMEC_OK && command == 1U) {
        const uint32_t timeouts[] = {0U, 1U, 10U, 100U};
        for (size_t i = 0; i < sizeof(timeouts) / sizeof(timeouts[0]); ++i) {
            uint8_t byte;
            size_t received;
            const uint32_t before = rmec_time_now_ms(&dmmc02_platform_time);
            rmec_uart_validation.timeout_status[i] =
                rmec_uart_read(&dmmc02_uart1, &byte, 1U, timeouts[i], &received);
            rmec_uart_validation.timeout_hal_ms[i] =
                rmec_time_elapsed_ms(&dmmc02_platform_time, before);
        }
    }
    if (rmec_uart_validation.init_status == RMEC_OK && command == 2U) {
        for (uint32_t i = 0; i < SHORT_RUNS; ++i) {
            if (!exchange(i, 1U + i % FIFO_BURST)) {
                break;
            }
            ++rmec_uart_validation.short_completed;
        }
        if (rmec_uart_validation.short_completed == SHORT_RUNS) {
            uint32_t i = 0;
            do {
                if (!exchange(i++, MEDIUM_BYTES)) {
                    break;
                }
                ++rmec_uart_validation.medium_completed;
                rmec_delay_ms(&dmmc02_platform_time, 1U);
            } while (i < MEDIUM_RUNS ||
                     rmec_time_elapsed_ms(&dmmc02_platform_time, start) < STRESS_MS);
        }
    }
    rmec_uart_validation.elapsed_ms = rmec_time_elapsed_ms(&dmmc02_platform_time, start);
#ifdef RMEC_DMMC02_RTOS
    rmec_uart_validation.stack_free_words = uxTaskGetStackHighWaterMark(NULL);
#endif
    rmec_uart_validation.done = true;
}

#ifdef RMEC_DMMC02_RTOS
static void validation_task(void *argument)
{
    (void)argument;
    run();
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(STRESS_MS));
    }
}

bool dmmc02_uart_validation_create_task(void)
{
    enum { STACK_WORDS = 256U, PRIORITY = 1U };
    _Alignas(portBYTE_ALIGNMENT) static StaticTask_t tcb;
    _Alignas(portBYTE_ALIGNMENT) static StackType_t stack[STACK_WORDS];
    return xTaskCreateStatic(validation_task, "UART-Test", STACK_WORDS, NULL, PRIORITY, stack,
                             &tcb) != NULL;
}
#else
void dmmc02_uart_validation_run(void)
{
    run();
}
#endif
