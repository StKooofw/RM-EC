#include "rmec_rs485.h"
#include "stm32h7xx_hal.h"

#include <string.h>

#define CHECK(condition) do { if (!(condition)) { return __LINE__; } } while (0)

void dmmc02_rs485_observe_start(void);
void dmmc02_rs485_observe_poll(void);
extern volatile uint32_t rmec_rs485_echo_sent, rmec_rs485_rx_gaps;
extern volatile rmec_status_t rmec_rs485_start_status, rmec_rs485_echo_tx_status;

extern volatile rmec_status_t rmec_rs485_last_rx_error;

static bool tx_enabled, gap, stopped;
static const uint8_t *input;
static size_t remaining;
static uint8_t reply[4];
static rmec_status_t send_status;
static uint32_t tick;

uint32_t HAL_GetTick(void) { return tick; }

static rmec_status_t start(bool tx)
{
    tx_enabled = tx;
    return RMEC_OK;
}

static rmec_status_t receive(uint8_t *byte)
{
    if (stopped) { return RMEC_ERROR_NOT_INITIALIZED; }
    if (gap) {
        gap = false;
        return RMEC_ERROR_HARDWARE;
    }
    if (!remaining) {
        return RMEC_ERROR_BUSY;
    }
    *byte = *input++;
    --remaining;
    return RMEC_OK;
}

static rmec_status_t send(const uint8_t *data, size_t size)
{
    if (!tx_enabled || remaining || size != sizeof reply) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    memcpy(reply, data, size);
    return send_status;
}

const rmec_rs485_port_t dmmc02_rs485 = {.start = start, .receive = receive, .send = send};

static void poll(const uint8_t *data, size_t size)
{
    input = data;
    remaining = size;
    dmmc02_rs485_observe_poll();
}

int main(void)
{
    static const uint8_t prefix[] = {0xa5, 0x5a, 0x52};
    static const uint8_t bytes[] = {0x44, 0xa5, 0xa5, 0x5a, 0x52, 0xff};
    static const uint8_t expected[] = {0xa5, 0x5a, 0x72, 0xff};
    dmmc02_rs485_observe_start();
    CHECK(tx_enabled && rmec_rs485_start_status == RMEC_OK);
    poll(prefix, sizeof prefix);
    CHECK(rmec_rs485_echo_sent == 0);
    gap = true;
    poll(NULL, 0);
    CHECK(rmec_rs485_rx_gaps == 1);
    poll(bytes, 1);
    CHECK(rmec_rs485_echo_sent == 0);
    poll(bytes, sizeof bytes);
    CHECK(rmec_rs485_echo_sent == 1 && memcmp(reply, expected, sizeof expected) == 0);
    poll(expected, sizeof expected);
    CHECK(rmec_rs485_echo_sent == 1);
    send_status = RMEC_ERROR_TIMEOUT;
    poll(bytes, sizeof bytes);
    CHECK(rmec_rs485_start_status == RMEC_ERROR_NOT_INITIALIZED &&
          rmec_rs485_echo_tx_status == RMEC_ERROR_TIMEOUT && rmec_rs485_echo_sent == 1);
    dmmc02_rs485_observe_start();
    send_status = RMEC_ERROR_HARDWARE;
    poll(bytes, sizeof bytes);
    CHECK(rmec_rs485_start_status == RMEC_ERROR_NOT_INITIALIZED &&
          rmec_rs485_echo_tx_status == RMEC_ERROR_HARDWARE && rmec_rs485_echo_sent == 1);
    dmmc02_rs485_observe_start();
    send_status = RMEC_OK;
    const uint8_t fresh[] = {0xa5, 0x5a, 0x52, 0x71};
    const uint8_t fresh_reply[] = {0xa5, 0x5a, 0x72, 0x71};
    poll(prefix, sizeof prefix);
    tick += 100U;
    poll(fresh, sizeof fresh);
    CHECK(rmec_rs485_echo_sent == 2 && memcmp(reply, fresh_reply, sizeof reply) == 0);

    /* Each interval is below the deadline, even across tick wrap. */
    tick = UINT32_MAX - 12U;
    for (size_t i = 0; i < sizeof prefix; ++i) {
        poll(&prefix[i], 1U);
        tick += 9U;
    }
    poll(&bytes[sizeof bytes - 1U], 1U);
    CHECK(rmec_rs485_echo_sent == 3 && memcmp(reply, expected, sizeof reply) == 0);

    tick = UINT32_MAX - 4U;
    poll(prefix, sizeof prefix);
    tick += 10U;
    poll(fresh, sizeof fresh);
    CHECK(rmec_rs485_echo_sent == 4 && memcmp(reply, fresh_reply, sizeof reply) == 0);

    /* Empty polls must retire the prefix before its timestamp repeats. */
    poll(prefix, sizeof prefix);
    tick += 10U;
    poll(NULL, 0);
    tick -= 10U;
    poll(fresh, sizeof fresh);
    CHECK(rmec_rs485_echo_sent == 5 && memcmp(reply, fresh_reply, sizeof reply) == 0);
    CHECK(rmec_rs485_rx_gaps == 1);
    gap = true;
    poll(NULL, 0);
    stopped = true;
    poll(NULL, 0);
    CHECK(rmec_rs485_start_status == RMEC_ERROR_NOT_INITIALIZED &&
          rmec_rs485_last_rx_error == RMEC_ERROR_HARDWARE);
    const uint32_t gaps = rmec_rs485_rx_gaps;
    poll(NULL, 0);
    CHECK(rmec_rs485_rx_gaps == gaps);
    return 0;
}
