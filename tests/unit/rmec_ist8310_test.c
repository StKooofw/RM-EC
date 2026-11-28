#include "rmec_ist8310.h"
#include "rmec_i2c_backend.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static rmec_i2c_t bus;
static uint8_t regs[256];
static unsigned int writes, ticks;
static rmec_status_t failure;
static bool suppress_write;

rmec_status_t rmec_i2c_transfer(rmec_i2c_t *instance, uint8_t address,
                               const uint8_t *tx, size_t tx_len, uint8_t *rx,
                               size_t rx_len, uint32_t timeout, rmec_i2c_result_t *result)
{
    CHECK(instance == &bus && address == 0x0e && timeout > 0 && tx != NULL);
    if (result != NULL) {
        *result = (rmec_i2c_result_t){ .reason = failure == RMEC_ERROR_TIMEOUT ? RMEC_I2C_REASON_TIMEOUT :
            failure == RMEC_OK ? RMEC_I2C_REASON_NONE : RMEC_I2C_REASON_ADDRESS_NACK };
    }
    if (failure != RMEC_OK) { return failure; }
    if (rx_len != 0) {
        CHECK(tx_len == 1 && rx != NULL && tx[0] + rx_len <= sizeof regs);
        memcpy(rx, &regs[tx[0]], rx_len);
    } else {
        CHECK(tx_len == 2 && rx == NULL);
        ++writes;
        if (!suppress_write) { regs[tx[0]] = tx[1]; }
    }
    return RMEC_OK;
}

static void delay(uint32_t ms) { ticks += ms; }

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    static const rmec_time_source_t time = { .delay_ms = delay };
    if (strcmp(argv[1], "errors") == 0) {
        CHECK(rmec_ist8310_init(&bus, &time) == RMEC_ERROR_NOT_SUPPORTED && writes == 0);
        uint8_t id = 0;
        rmec_i2c_result_t result;
        failure = RMEC_ERROR_HARDWARE;
        CHECK(rmec_ist8310_read_id(&bus, &id, 10, &result) == failure && result.reason == RMEC_I2C_REASON_ADDRESS_NACK);
        failure = RMEC_ERROR_TIMEOUT;
        CHECK(rmec_ist8310_read_id(&bus, &id, 10, &result) == failure && result.reason == RMEC_I2C_REASON_TIMEOUT);
        failure = RMEC_OK;
        regs[0] = 0x10;
        suppress_write = true;
        CHECK(rmec_ist8310_init(&bus, &time) == RMEC_ERROR_HARDWARE && writes == 1);
        suppress_write = false;
        writes = ticks = 0;
    }
    regs[0] = 0x10;
    CHECK(rmec_ist8310_init(&bus, NULL) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_ist8310_init(&bus, &time) == RMEC_OK && writes == 4 && ticks == 8);
    CHECK(regs[0x0b] == 0x08 && regs[0x41] == 0x09 && regs[0x42] == 0xc0 && regs[0x0a] == 0x0b);
    if (strcmp(argv[1], "sample") == 0) {
        rmec_ist8310_sample_t sample = { .x = 5 };
        CHECK(rmec_ist8310_read(&bus, &sample) == RMEC_ERROR_BUSY && sample.x == 5);
        const uint8_t bytes[] = {1, 0, 0x80, 0xff, 0xff, 0xff, 0x7f};
        memcpy(&regs[2], bytes, sizeof bytes);
        CHECK(rmec_ist8310_read(&bus, &sample) == RMEC_OK);
        CHECK(sample.x == -32768 && sample.y == -1 && sample.z == 32767);
        failure = RMEC_ERROR_TIMEOUT;
        CHECK(rmec_ist8310_read(&bus, &sample) == failure && sample.x == -32768);
        failure = RMEC_OK;
        CHECK(rmec_ist8310_read(&bus, &sample) == RMEC_OK);
    }
    return 0;
}
