#ifndef RMEC_RS485_ASYNC_BENCH
#include "rmec_rs485.h"
#include "rmec_rs485_rx.h"
#ifdef RMEC_RS485_ECHO_BENCH
#include "stm32h7xx_hal.h"
#endif

volatile rmec_status_t rmec_rs485_start_status;
volatile rmec_status_t rmec_rs485_last_rx_error;
volatile uint32_t rmec_rs485_rx_bytes;
volatile uint32_t rmec_rs485_rx_gaps;
volatile uint8_t rmec_rs485_last_rx_byte;

#ifdef RMEC_RS485_ECHO_BENCH
/* Acceptance fixture request A5 5A 52 <sequence>, reply A5 5A 72 <sequence>. */
static const uint8_t request[] = {0xa5, 0x5a, 0x52};
enum { ECHO_INTERBYTE_TIMEOUT_MS = 10U };
static unsigned int matched;
static uint32_t last_frame_byte_ms;
static bool reply_pending;
static uint8_t reply_sequence;
volatile uint32_t rmec_rs485_echo_sent;
volatile rmec_status_t rmec_rs485_echo_tx_status = RMEC_ERROR_NOT_INITIALIZED;

static void expire_prefix(uint32_t now)
{
    if (matched != 0U && now - last_frame_byte_ms >= ECHO_INTERBYTE_TIMEOUT_MS) {
        matched = 0U;
    }
}
#endif

static void observe_byte(void *context, uint8_t byte)
{
    (void)context;
    rmec_rs485_last_rx_byte = byte;
    ++rmec_rs485_rx_bytes;
#ifdef RMEC_RS485_ECHO_BENCH
    const uint32_t now = HAL_GetTick();
    expire_prefix(now);
    if (matched == sizeof request) {
        if (!reply_pending) {
            reply_sequence = byte;
            reply_pending = true;
        }
        matched = 0;
    } else if (byte == request[matched]) {
        ++matched;
    } else {
        matched = byte == request[0] ? 1U : 0U;
    }
    if (matched != 0U) { last_frame_byte_ms = now; }
#endif
}

static void observe_gap(void *context)
{
    (void)context;
    ++rmec_rs485_rx_gaps;
#ifdef RMEC_RS485_ECHO_BENCH
    matched = 0;
    reply_pending = false;
#endif
}

void dmmc02_rs485_observe_start(void)
{
#ifdef RMEC_RS485_ECHO_BENCH
    matched = 0;
    reply_pending = false;
    rmec_rs485_start_status = dmmc02_rs485.start(true);
#else
    rmec_rs485_start_status = dmmc02_rs485.start(false);
#endif
}

void dmmc02_rs485_observe_poll(void)
{
    static const rmec_rs485_rx_sink_t sink = {observe_byte, observe_gap, NULL};
    if (rmec_rs485_start_status == RMEC_OK) {
#ifdef RMEC_RS485_ECHO_BENCH
        /* Retire stale prefixes even if the line stays idle for a full tick wrap. */
        if (matched != 0U) { expire_prefix(HAL_GetTick()); }
#endif
        const rmec_status_t status = rmec_rs485_rx_poll(&dmmc02_rs485, &sink, 32);
        if (status != RMEC_OK) {
            if (status == RMEC_ERROR_NOT_INITIALIZED) {
                rmec_rs485_start_status = status;
            } else {
                rmec_rs485_last_rx_error = status;
            }
        }
#ifdef RMEC_RS485_ECHO_BENCH
        if (reply_pending) {
            const uint8_t reply[] = {0xa5, 0x5a, 0x72, reply_sequence};
            reply_pending = false;
            rmec_rs485_echo_tx_status = dmmc02_rs485.send(reply, sizeof reply);
            if (rmec_rs485_echo_tx_status == RMEC_OK) {
                ++rmec_rs485_echo_sent;
            } else if (rmec_rs485_echo_tx_status == RMEC_ERROR_TIMEOUT ||
                       rmec_rs485_echo_tx_status == RMEC_ERROR_HARDWARE) {
                rmec_rs485_start_status = RMEC_ERROR_NOT_INITIALIZED;
            }
        }
#endif
    }
}
#endif
