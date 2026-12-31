#include "rmec_vl53l0x.h"
#include "rmec_i2c_backend.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static rmec_i2c_t bus;
static uint8_t registers[8][256], page, range_status, fail_reg;
static uint32_t ticks, reads, writes, fail_page;
static uint32_t ready_on_read;
static bool ready, frozen, fail_write;
static rmec_status_t failure;

rmec_status_t rmec_i2c_transfer(rmec_i2c_t *instance, uint8_t address,
                               const uint8_t *tx, size_t tx_len, uint8_t *rx,
                               size_t rx_len, uint32_t timeout_ms, rmec_i2c_result_t *result)
{
    CHECK(instance == &bus && address == 0x29 && timeout_ms == 10 && tx_len > 0);
    const uint8_t reg = tx[0];
    *result = (rmec_i2c_result_t){0};
    if (failure != RMEC_OK && reg == fail_reg && page == fail_page && (rx_len == 0) == fail_write) {
        const rmec_status_t status = failure;
        failure = RMEC_OK;
        result->reason = status == RMEC_ERROR_TIMEOUT ?
            RMEC_I2C_REASON_TIMEOUT : RMEC_I2C_REASON_ADDRESS_NACK;
        result->needs_reinit = status == RMEC_ERROR_TIMEOUT;
        return status;
    }
    if (rx_len != 0) {
        CHECK(tx_len == 1 && rx != NULL && reg + rx_len <= 256);
        ++reads;
        if (page == 0 && reg == 0x14) {
            CHECK(rx_len == 12);
            memset(rx, 0, rx_len);
            rx[0] = (uint8_t)(range_status << 3);
            rx[10] = 1;
            rx[11] = 23;
        } else {
            memcpy(rx, &registers[page][reg], rx_len);
            if (page == 0 && reg == 0x13) {
                if (reads == ready_on_read) {
                    ++ticks;
                    ready = true;
                }
                rx[0] = ready ? 4 : 0;
            } else if (page == 7 && reg == 0x83) {
                rx[0] = 1;
            }
        }
    } else {
        CHECK(tx_len >= 2 && rx == NULL && reg + tx_len - 1 <= 256);
        ++writes;
        if (reg == 0xff) {
            CHECK(tx_len == 2 && tx[1] < 8);
            page = tx[1];
        } else {
            memcpy(&registers[page][reg], tx + 1, tx_len - 1);
            if (page == 0 && reg == 0 && (tx[1] & 1) != 0) {
                registers[0][0] &= 0xfeU;
            }
        }
    }
    return RMEC_OK;
}

static uint32_t now(void) { return ticks; }
static void delay(uint32_t ms) { if (!frozen) { ticks += ms; } }
static const rmec_time_source_t timebase = { .now_ms = now, .delay_ms = delay };

static void reset_device(void)
{
    page = 0;
    memset(registers, 0, sizeof registers);
    registers[0][0xc0] = 0xee;
    registers[7][0x92] = 5;
    registers[1][0x91] = 0x5b;
    memset(&registers[0][0xb0], 0xff, 6);
    ready = true;
    range_status = 11;
}

static void inject(rmec_status_t status, uint8_t reg, uint32_t bank, bool writing)
{
    failure = status;
    fail_reg = reg;
    fail_page = bank;
    fail_write = writing;
}

static void init(void)
{
    rmec_vl53l0x_t sensor = { .bus = &bus, .time = &timebase };
    CHECK(rmec_vl53l0x_init(NULL, true) == RMEC_ERROR_INVALID_PARAM);
    uint8_t id = 0U;
    rmec_i2c_result_t result;
    CHECK(rmec_vl53l0x_read_id(&bus, &id, 10U, &result) == RMEC_OK);
    CHECK(id == RMEC_VL53L0X_MODEL_ID && reads == 1U && writes == 0U);
    CHECK(result.reason == RMEC_I2C_REASON_NONE && !result.needs_reinit);
    registers[0][0xc0] = 0x42;
    CHECK(rmec_vl53l0x_read_id(&bus, &id, 10U, &result) == RMEC_OK && id == 0x42U);
    CHECK(rmec_vl53l0x_init(&sensor, true) == RMEC_ERROR_NOT_SUPPORTED && writes == 0);
    reset_device();
    CHECK(rmec_vl53l0x_init(&sensor, true) == RMEC_OK);
    CHECK(page == 0 && registers[0][0x01] == 0xe8 && registers[0][0x0a] == 4);
    CHECK(registers[0][0x89] == 1 && registers[0][0xb0] == 0x1f);
    CHECK(rmec_vl53l0x_init(&sensor, false) == RMEC_OK);
}

static void errors(void)
{
    rmec_vl53l0x_t sensor = { .bus = &bus, .time = &timebase };
    inject(RMEC_ERROR_HARDWARE, 0xc0, 0, false);
    CHECK(rmec_vl53l0x_init(&sensor, false) == RMEC_ERROR_HARDWARE && writes == 0);
    CHECK(sensor.last_io.reason == RMEC_I2C_REASON_ADDRESS_NACK);
    inject(RMEC_ERROR_TIMEOUT, 0x88, 0, true);
    CHECK(rmec_vl53l0x_init(&sensor, false) == RMEC_ERROR_TIMEOUT);
    CHECK(sensor.last_io.reason == RMEC_I2C_REASON_TIMEOUT && sensor.last_io.needs_reinit);
    CHECK(rmec_vl53l0x_start_continuous(&sensor) == RMEC_ERROR_NOT_INITIALIZED);
    reset_device();
    CHECK(rmec_vl53l0x_init(&sensor, false) == RMEC_OK);
    CHECK(registers[0][0x89] == 0 && sensor.last_io.reason == RMEC_I2C_REASON_NONE);
}

static void measurement(void)
{
    rmec_vl53l0x_t sensor = { .bus = &bus, .time = &timebase };
    rmec_vl53l0x_sample_t sample;
    CHECK(rmec_vl53l0x_init(&sensor, true) == RMEC_OK);
    CHECK(rmec_vl53l0x_read_single(&sensor, &sample) == RMEC_OK);
    CHECK(sample.distance_mm == 279 && sample.valid && sample.raw_status == 11);
    CHECK(rmec_vl53l0x_start_continuous(&sensor) == RMEC_OK);
    CHECK(rmec_vl53l0x_init(&sensor, true) == RMEC_ERROR_BUSY);
    CHECK(rmec_vl53l0x_read_single(&sensor, &sample) == RMEC_ERROR_BUSY);
    range_status = 4;
    CHECK(rmec_vl53l0x_read_continuous(&sensor, &sample) == RMEC_OK);
    CHECK(!sample.valid && sample.raw_status == 4 && sample.distance_mm == 279);
    ready = false;
    ticks = UINT32_MAX - 5;
    CHECK(rmec_vl53l0x_read_continuous(&sensor, &sample) == RMEC_ERROR_TIMEOUT);
    CHECK(ticks == 294 && sample.raw_status == 4);
    /* The last status transfer starts at 299 ms and finishes at the deadline. */
    ticks = UINT32_MAX - 5;
    ready_on_read = reads + 300U;
    const uint32_t prior_writes = writes;
    range_status = 11;
    CHECK(rmec_vl53l0x_read_continuous(&sensor, &sample) == RMEC_ERROR_TIMEOUT);
    CHECK(reads == ready_on_read && writes == prior_writes && sample.raw_status == 4);
    CHECK(rmec_vl53l0x_read_continuous(&sensor, &sample) == RMEC_OK && sample.valid);
    ready = false;
    frozen = true;
    const uint32_t before = reads;
    CHECK(rmec_vl53l0x_read_continuous(&sensor, &sample) == RMEC_ERROR_TIMEOUT);
    CHECK(reads - before == 300 && sample.valid);
    CHECK(rmec_vl53l0x_stop(&sensor) == RMEC_OK);
}

static void recovery(void)
{
    rmec_vl53l0x_t sensor = { .bus = &bus, .time = &timebase };
    rmec_vl53l0x_sample_t sample = { .distance_mm = 999 };
    CHECK(rmec_vl53l0x_init(&sensor, true) == RMEC_OK);
    CHECK(rmec_vl53l0x_start_continuous(&sensor) == RMEC_OK);
    inject(RMEC_ERROR_HARDWARE, 0x14, 0, false);
    CHECK(rmec_vl53l0x_read_continuous(&sensor, &sample) == RMEC_ERROR_HARDWARE);
    CHECK(sensor.last_io.reason == RMEC_I2C_REASON_ADDRESS_NACK && sample.distance_mm == 999);
    inject(RMEC_ERROR_TIMEOUT, 0x0b, 0, true);
    CHECK(rmec_vl53l0x_read_continuous(&sensor, &sample) == RMEC_ERROR_TIMEOUT);
    CHECK(sensor.last_io.needs_reinit && sample.distance_mm == 999);
    inject(RMEC_ERROR_HARDWARE, 0x91, 1, true);
    CHECK(rmec_vl53l0x_stop(&sensor) == RMEC_ERROR_HARDWARE && page == 1);
    CHECK(rmec_vl53l0x_start_continuous(&sensor) == RMEC_ERROR_BUSY);
    CHECK(rmec_vl53l0x_stop(&sensor) == RMEC_OK && page == 0);
    const uint32_t before = writes;
    CHECK(rmec_vl53l0x_stop(&sensor) == RMEC_OK && writes == before);
    CHECK(rmec_vl53l0x_start_continuous(&sensor) == RMEC_OK);
    CHECK(registers[1][0x91] == 0x5b);
    CHECK(rmec_vl53l0x_read_continuous(&sensor, &sample) == RMEC_OK && sample.valid);
    registers[1][0x04] = 1;
    CHECK(rmec_vl53l0x_stop(&sensor) == RMEC_ERROR_TIMEOUT && page == 1);
    CHECK(rmec_vl53l0x_start_continuous(&sensor) == RMEC_ERROR_BUSY);
    registers[1][0x04] = 0;
    CHECK(rmec_vl53l0x_stop(&sensor) == RMEC_OK);
}

int main(int argc, char **argv)
{
    static const struct { const char *name; void (*run)(void); } suites[] = {
        {"init", init}, {"errors", errors}, {"measurement", measurement}, {"recovery", recovery},
    };
    CHECK(argc == 2);
    reset_device();
    for (size_t i = 0; i < sizeof suites / sizeof suites[0]; ++i) {
        if (strcmp(argv[1], suites[i].name) == 0) {
            suites[i].run();
            return EXIT_SUCCESS;
        }
    }
    return EXIT_FAILURE;
}
