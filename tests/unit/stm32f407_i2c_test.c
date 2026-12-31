#include "stm32f407_i2c.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "%d: %s\n", __LINE__, #condition);                                     \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

static RCC_TypeDef mock_rcc;
static uint32_t reset_before_write[2];
static unsigned int reset_accesses;
static bool trace_reset = true;
static uint32_t tick;
static uint32_t now_ms(void) { return tick++; }
uint32_t SystemCoreClock;
uint32_t mock_primask;

RCC_TypeDef *mock_rcc_access(void)
{
    if (!trace_reset) { return &mock_rcc; }
    CHECK(reset_accesses < sizeof reset_before_write / sizeof reset_before_write[0]);
    reset_before_write[reset_accesses++] = mock_rcc.APB1RSTR;
    return &mock_rcc;
}

int main(void)
{
    GPIO_TypeDef scl = {.IDR = 1U << 8U};
    GPIO_TypeDef sda = {.IDR = 1U << 9U};
    I2C_TypeDef peripheral = {
        .CR1 = I2C_CR1_PE | I2C_CR1_ACK | I2C_CR1_POS,
        .SR1 = I2C_SR1_AF,
        .SR2 = I2C_SR2_MSL | I2C_SR2_BUSY,
    };
    const stm32f407_i2c_binding_t binding = {
        .instance = &peripheral,
        .enable_mask = 1U << 23U, .pclk_hz = 42000000U, .scl_hz = 400000U,
        .reset_mask = 1U << 23U,
        .scl = {.port = &scl, .pin = 8U},
        .sda = {.port = &sda, .pin = 9U},
    };
    const rmec_i2c_backend_t *backend = &stm32f407_i2c_backend;
    const rmec_i2c_reason_t reason = RMEC_I2C_REASON_ADDRESS_NACK;

    CHECK(backend->abort(&binding, reason, false) == RMEC_ERROR_BUSY);
    CHECK(peripheral.CR1 == (I2C_CR1_PE | I2C_CR1_STOP));

    /* Model a STOP still on the bus, with a new SR1 flag latched. */
    peripheral.SR1 = I2C_SR1_BERR;
    CHECK(backend->abort(&binding, reason, false) == RMEC_ERROR_BUSY);
    CHECK(peripheral.CR1 == (I2C_CR1_PE | I2C_CR1_STOP));
    CHECK(peripheral.SR1 == I2C_SR1_BERR);

    mock_rcc.APB1RSTR = 1U << 21U;
    CHECK(backend->abort(&binding, reason, true) == RMEC_ERROR_HARDWARE);
    CHECK(reset_accesses == 2U);
    CHECK(reset_before_write[0] == (1U << 21U));
    CHECK(reset_before_write[1] == ((1U << 21U) | binding.reset_mask));
    CHECK(mock_rcc.APB1RSTR == (1U << 21U));
    CHECK(peripheral.CR1 == (I2C_CR1_PE | I2C_CR1_STOP));
    CHECK(mock_primask == 0U);

    peripheral.CR1 = I2C_CR1_PE | I2C_CR1_START | I2C_CR1_ACK;
    peripheral.SR1 = I2C_SR1_AF;
    CHECK(backend->abort(&binding, reason, false) == RMEC_ERROR_BUSY);
    CHECK(peripheral.CR1 == (I2C_CR1_PE | I2C_CR1_START | I2C_CR1_ACK));
    CHECK(peripheral.SR1 == I2C_SR1_AF);
    /* Released pins and a clear BUSY bit do not retire a pending request. */
    peripheral.SR1 = peripheral.SR2 = 0U;
    rmec_i2c_io_t io = {0};
    rmec_i2c_reason_t detail = RMEC_I2C_REASON_NONE;
    const uint32_t requests[] = {I2C_CR1_START, I2C_CR1_STOP};
    for (unsigned i = 0U; i < 2U; ++i) {
        const uint32_t pending = I2C_CR1_PE | I2C_CR1_POS | requests[i];
        peripheral.CR1 = pending;
        CHECK(backend->poll(&binding, RMEC_I2C_IDLE, &io, &detail) == RMEC_ERROR_BUSY);
        CHECK(backend->poll(&binding, RMEC_I2C_START_READ, &io, &detail) == RMEC_ERROR_BUSY);
        CHECK(backend->poll(&binding, RMEC_I2C_FINISH, &io, &detail) == RMEC_ERROR_BUSY);
        CHECK(peripheral.CR1 == pending && !io.started);
    }
    peripheral.CR1 = I2C_CR1_PE;
    CHECK(backend->poll(&binding, RMEC_I2C_IDLE, &io, &detail) == RMEC_OK);
    CHECK(backend->poll(&binding, RMEC_I2C_START_WRITE, &io, &detail) == RMEC_OK);
    CHECK(io.started && peripheral.CR1 == (I2C_CR1_PE | I2C_CR1_START));
    trace_reset = false;
    SystemCoreClock = binding.pclk_hz;
    const rmec_time_source_t time = {.now_ms = now_ms};
    rmec_i2c_t bus = {.backend = backend, .binding = &binding, .time = &time};
    const rmec_i2c_config_t config = {.scl_hz = binding.scl_hz};
    for (unsigned i = 0U; i < 2U; ++i) {
        CHECK(rmec_i2c_init(&bus, &config) == RMEC_OK);
        peripheral.CR1 = I2C_CR1_PE | requests[i];
        uint8_t byte = 0x55U;
        rmec_i2c_result_t result;
        CHECK(rmec_i2c_transfer(&bus, 8U, NULL, 0U, &byte, 1U, 5U, &result) == RMEC_ERROR_TIMEOUT);
        CHECK(result.reason == RMEC_I2C_REASON_BUS_BUSY && !result.needs_reinit && byte == 0x55U);
        CHECK(rmec_i2c_deinit(&bus) == RMEC_OK);
        /* The RCC mock leaves the register image intact, exposing any CR1 write. */
        CHECK(peripheral.CR1 == (I2C_CR1_PE | requests[i]));
        CHECK(!(mock_rcc.APB1ENR & binding.enable_mask) && mock_rcc.APB1RSTR == (1U << 21U));
    }
    return 0;
}
