#include "dmmc02_i2c.h"
#include "stm32h7_i2c.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef RMEC_DMMC02_RTOS
#include "task.h"
#endif

#define CHECK(test) do { \
    if (!(test)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

#define BUS_PINS (GPIO_PIN_8 | GPIO_PIN_9)
#define PIN_MODES ((3U << 16) | (3U << 18))
#define I2C2_PINS (GPIO_PIN_10 | GPIO_PIN_11)

mock_i2c_rcc_t mock_i2c_rcc;
I2C_TypeDef mock_i2c, mock_i2c2;
GPIO_TypeDef mock_gpio = { .IDR = BUS_PINS, .MODER = PIN_MODES };
mock_systick_t mock_systick = { .CTRL = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk };
mock_tim_t mock_tim23 = { .CR1 = TIM_CR1_CEN, .DIER = TIM_DIER_UIE };
uint32_t mock_ipsr, mock_primask, mock_basepri, mock_faultmask, mock_control;
bool gpio_clock, timer_clock = true;
static bool timer_irq = true;
static uint32_t pclk1 = 64000000U;
static uint32_t ticks;
static unsigned int flow;
static unsigned int starts;

enum {
    COMBINED_IDLE, COMBINED_WRITE_START, COMBINED_TXIS, COMBINED_TC,
    COMBINED_FIRST_RX, COMBINED_SECOND_RX, COMBINED_STOP, COMBINED_DONE,
};
static unsigned int combined;
static bool stall_second_byte;
static unsigned int requested_stops;

#ifdef RMEC_DMMC02_RTOS
static int scheduler = taskSCHEDULER_RUNNING;
int xTaskGetSchedulerState(void) { return scheduler; }
#endif

uint32_t __get_IPSR(void) { return mock_ipsr; }
uint32_t __get_PRIMASK(void) { return mock_primask; }
uint32_t __get_BASEPRI(void) { return mock_basepri; }
uint32_t __get_FAULTMASK(void) { return mock_faultmask; }
uint32_t __get_CONTROL(void) { return mock_control; }
void __disable_irq(void) { mock_primask = 1U; }
void __set_PRIMASK(uint32_t value) { mock_primask = value; }
uint32_t NVIC_GetEnableIRQ(int irq) { CHECK(irq == TIM23_IRQn); return timer_irq; }
uint32_t HAL_RCC_GetPCLK1Freq(void) { return pclk1; }

void HAL_GPIO_Init(GPIO_TypeDef *port, GPIO_InitTypeDef *config)
{
    CHECK(port == GPIOB && gpio_clock && mock_primask != 0U);
    CHECK((config->Pin == BUS_PINS || config->Pin == (GPIO_PIN_10 | GPIO_PIN_11)) && config->Mode == GPIO_MODE_AF_OD &&
          config->Pull == GPIO_NOPULL && config->Alternate == GPIO_AF4_I2C1);
    const unsigned int shift = config->Pin == BUS_PINS ? 16U : 20U;
    port->MODER = (port->MODER & ~(15U << shift)) | (10U << shift);
}

void HAL_GPIO_DeInit(GPIO_TypeDef *port, uint32_t mask)
{
    CHECK(port == GPIOB && (mask == BUS_PINS || mask == (GPIO_PIN_10 | GPIO_PIN_11)) && mock_primask != 0U);
    port->MODER |= mask == BUS_PINS ? PIN_MODES : (15U << 20);
    if (mask == BUS_PINS) {
        mock_i2c = (I2C_TypeDef){0};
    }
}

static void advance_combined(void)
{
    const uint32_t start = mock_i2c.CR2;
    switch (combined) {
    case COMBINED_WRITE_START:
        if ((start & I2C_CR2_START) == 0U) { return; }
        CHECK(start == (0x1cU | (1U << I2C_CR2_NBYTES_Pos) | I2C_CR2_START));
        mock_i2c.CR2 &= ~I2C_CR2_START;
        mock_i2c.ISR = I2C_ISR_BUSY | I2C_ISR_TXIS;
        ++starts;
        combined = COMBINED_TXIS;
        break;
    case COMBINED_TXIS:
        if (mock_i2c.TXDR == 0U) { return; }
        CHECK(mock_i2c.TXDR == 0x52U && (start & I2C_CR2_STOP) == 0U);
        mock_i2c.ISR = I2C_ISR_BUSY | I2C_ISR_TC;
        combined = COMBINED_TC;
        break;
    case COMBINED_TC:
        if ((start & I2C_CR2_START) == 0U) { return; }
        CHECK(start == (0x1cU | (2U << I2C_CR2_NBYTES_Pos) | I2C_CR2_RD_WRN |
                        I2C_CR2_START | I2C_CR2_AUTOEND));
        mock_i2c.CR2 &= ~I2C_CR2_START;
        mock_i2c.RXDR = 0xa5U;
        mock_i2c.ISR = I2C_ISR_BUSY | I2C_ISR_RXNE;
        ++starts;
        combined = COMBINED_FIRST_RX;
        break;
    case COMBINED_FIRST_RX:
        /* ADDRESS_READ sees RXNE without consuming it. Keep the byte for READ. */
        combined = COMBINED_SECOND_RX;
        break;
    case COMBINED_SECOND_RX:
        if (stall_second_byte) {
            /* The target holds SCL low, so neither RXNE nor STOPF can arrive. */
            mock_gpio.IDR &= ~GPIO_PIN_8;
            mock_i2c.ISR = I2C_ISR_BUSY;
        } else {
            mock_i2c.RXDR = 0x5aU;
            mock_i2c.ISR = I2C_ISR_RXNE | I2C_ISR_STOPF;
        }
        combined = COMBINED_STOP;
        break;
    case COMBINED_STOP:
        if (stall_second_byte) {
            if ((start & I2C_CR2_STOP) == 0U) { return; }
            ++requested_stops;
            combined = COMBINED_DONE;
            return;
        } else {
            CHECK((start & I2C_CR2_STOP) == 0U);
        }
        mock_i2c.ISR = I2C_ISR_STOPF;
        combined = COMBINED_DONE;
        break;
    default:
        break;
    }
}

static uint32_t now_ms(void)
{
    /* Advance the test peripheral only when the real driver asks for time. */
    if (combined != COMBINED_IDLE) {
        advance_combined();
    } else if ((mock_i2c.CR2 & I2C_CR2_START) != 0U) {
        ++starts;
        mock_i2c.CR2 &= ~I2C_CR2_START;
        mock_i2c.ISR = I2C_ISR_BUSY;
        if (flow == 1U) {
            mock_i2c.ISR = I2C_ISR_NACKF | I2C_ISR_STOPF;
        }
    }
    return ticks++;
}

const rmec_time_source_t dmmc02_platform_time = { .now_ms = now_ms };
static const rmec_i2c_config_t config = { .scl_hz = 100000U };

static void lifecycle(void)
{
    const rmec_i2c_config_t unsupported = { .scl_hz = 400000U };
    CHECK(rmec_i2c_deinit(&dmmc02_i2c1) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_i2c_init(&dmmc02_i2c1, &unsupported) == RMEC_ERROR_NOT_SUPPORTED);
    pclk1 >>= 1;
    CHECK(rmec_i2c_init(&dmmc02_i2c1, &config) == RMEC_ERROR_NOT_SUPPORTED);
    pclk1 <<= 1;
    RCC->D2CCIP2R = RCC_D2CCIP2R_I2C1235SEL;
    CHECK(rmec_i2c_init(&dmmc02_i2c1, &config) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(!gpio_clock && RCC->APB1LENR == 0U);
    RCC->D2CCIP2R = 0U;
    mock_gpio.MODER = 1U << 16;
    CHECK(rmec_i2c_init(&dmmc02_i2c1, &config) == RMEC_ERROR_BUSY);
    CHECK(!gpio_clock && RCC->APB1LENR == 0U && mock_primask == 0U);
    mock_gpio.MODER = PIN_MODES;
    mock_gpio.LCKR = GPIO_LCKR_LCKK | GPIO_PIN_9;
    CHECK(rmec_i2c_init(&dmmc02_i2c1, &config) == RMEC_ERROR_BUSY);
    mock_gpio.LCKR = 0U;
    CHECK(rmec_board_i2c_default.bus == &dmmc02_i2c1);
    CHECK(rmec_i2c_init(rmec_board_i2c_default.bus, &rmec_board_i2c_default.config) == RMEC_OK);
    CHECK(mock_i2c.TIMINGR == 0x70922727U && mock_i2c.CR1 == I2C_CR1_PE);
    CHECK(rmec_i2c_init(&dmmc02_i2c1, &config) == RMEC_ERROR_BUSY);
    CHECK(rmec_i2c_init(&dmmc02_i2c2, &config) == RMEC_OK);
    CHECK(mock_i2c2.TIMINGR == mock_i2c.TIMINGR);
    CHECK(RCC->APB1LENR == (RCC_APB1LENR_I2C1EN | RCC_APB1LENR_I2C2EN));
    mock_i2c.CR2 = I2C_CR2_AUTOEND | I2C_CR2_START;
    mock_i2c.ICR = I2C_ICR_STOPCF;
    mock_i2c2.ISR = I2C_ISR_BUSY;
    const rmec_i2c_backend_t *backend = dmmc02_i2c2.backend;
    CHECK(backend->abort(dmmc02_i2c2.binding, RMEC_I2C_REASON_TIMEOUT, true) == RMEC_ERROR_HARDWARE);
    CHECK(mock_i2c2.CR1 == 0U && mock_i2c.CR1 == I2C_CR1_PE);
    CHECK(mock_i2c.CR2 == (I2C_CR2_AUTOEND | I2C_CR2_START) && mock_i2c.ICR == I2C_ICR_STOPCF);
    CHECK(RCC->APB1LENR == (RCC_APB1LENR_I2C1EN | RCC_APB1LENR_I2C2EN));
    CHECK(rmec_i2c_deinit(&dmmc02_i2c2) == RMEC_OK);
    CHECK(RCC->APB1LENR == RCC_APB1LENR_I2C1EN && mock_i2c.CR1 == I2C_CR1_PE);
    CHECK((mock_gpio.MODER & PIN_MODES) == ((2U << 16) | (2U << 18)));
    CHECK(rmec_i2c_deinit(&dmmc02_i2c1) == RMEC_OK);
    CHECK(RCC->APB1LENR == 0U && gpio_clock && mock_i2c.CR1 == 0U && mock_primask == 0U);
    CHECK(rmec_i2c_deinit(&dmmc02_i2c1) == RMEC_ERROR_NOT_INITIALIZED);
}

static rmec_status_t step(rmec_i2c_step_t next, uint32_t flags, rmec_i2c_io_t *io,
                          rmec_i2c_reason_t *reason)
{
    mock_i2c.ISR = flags;
    return dmmc02_i2c1.backend->poll(dmmc02_i2c1.binding, next, io, reason);
}

static void transactions(void)
{
    uint8_t byte = 0U;
    rmec_i2c_io_t io = { .address_7bit = 0x0EU, .tx_length = 255U, .rx = &byte, .rx_remaining = 1U };
    rmec_i2c_reason_t reason = RMEC_I2C_REASON_NONE;
    const uint32_t requests[] = {I2C_CR2_START, I2C_CR2_STOP};
    for (unsigned i = 0U; i < 2U; ++i) {
        const uint32_t pending = requests[i] | I2C_CR2_AUTOEND;
        mock_i2c.CR2 = pending;
        CHECK(step(RMEC_I2C_IDLE, 0U, &io, &reason) == RMEC_ERROR_BUSY);
        CHECK(step(RMEC_I2C_START_WRITE, 0U, &io, &reason) == RMEC_ERROR_BUSY);
        CHECK(step(RMEC_I2C_FINISH, I2C_ISR_STOPF, &io, &reason) == RMEC_ERROR_BUSY);
        CHECK(mock_i2c.CR2 == pending && !io.started);
    }
    mock_i2c.CR2 = 0U;
    CHECK(step(RMEC_I2C_IDLE, I2C_ISR_BUSY, &io, &reason) == RMEC_ERROR_BUSY);
    CHECK(step(RMEC_I2C_IDLE, 0U, &io, &reason) == RMEC_OK);
    CHECK(step(RMEC_I2C_START_WRITE, 0U, &io, &reason) == RMEC_OK);
    CHECK(io.started && mock_i2c.CR2 == (0x1CU | (255U << 16) | I2C_CR2_START | I2C_CR2_AUTOEND));
    mock_i2c.CR2 &= ~I2C_CR2_START;
    CHECK(step(RMEC_I2C_ADDRESS_WRITE, 0U, &io, &reason) == RMEC_ERROR_BUSY);
    CHECK(step(RMEC_I2C_ADDRESS_WRITE, I2C_ISR_TXIS, &io, &reason) == RMEC_OK);
    io.tx_byte = 0x52U;
    CHECK(step(RMEC_I2C_WRITE, I2C_ISR_TXIS, &io, &reason) == RMEC_OK && mock_i2c.TXDR == 0x52U);
    CHECK(step(RMEC_I2C_WRITE_DONE, I2C_ISR_TC, &io, &reason) == RMEC_ERROR_BUSY);
    CHECK(step(RMEC_I2C_WRITE_DONE, I2C_ISR_STOPF, &io, &reason) == RMEC_OK);
    CHECK(step(RMEC_I2C_FINISH, I2C_ISR_BUSY | I2C_ISR_STOPF, &io, &reason) == RMEC_ERROR_BUSY);
    CHECK(step(RMEC_I2C_FINISH, I2C_ISR_STOPF, &io, &reason) == RMEC_OK && mock_i2c.CR2 == 0U);
    CHECK(mock_i2c.ICR == I2C_ICR_STOPCF);
    CHECK(step(RMEC_I2C_START_READ, 0U, &io, &reason) == RMEC_OK);
    const uint32_t read_cr2 = 0x1CU | (1U << 16) | I2C_CR2_START | I2C_CR2_AUTOEND | I2C_CR2_RD_WRN;
    CHECK(mock_i2c.CR2 == read_cr2);
    mock_i2c.CR2 &= ~I2C_CR2_START;
    io.restart = true;
    CHECK(step(RMEC_I2C_START_WRITE, 0U, &io, &reason) == RMEC_OK);
    CHECK((mock_i2c.CR2 & (I2C_CR2_AUTOEND | I2C_CR2_RELOAD | I2C_CR2_RD_WRN)) == 0U);
    mock_i2c.CR2 &= ~I2C_CR2_START;
    CHECK(step(RMEC_I2C_WRITE_DONE, I2C_ISR_TCR, &io, &reason) == RMEC_ERROR_BUSY);
    CHECK(step(RMEC_I2C_WRITE_DONE, I2C_ISR_TC, &io, &reason) == RMEC_OK);
    CHECK(step(RMEC_I2C_START_READ, I2C_ISR_BUSY | I2C_ISR_TC, &io, &reason) == RMEC_OK);
    CHECK(mock_i2c.CR2 == read_cr2);
    mock_i2c.CR2 &= ~I2C_CR2_START;
    mock_i2c.RXDR = 0xA5U;
    const uint32_t received = I2C_ISR_RXNE | I2C_ISR_STOPF;
    CHECK(step(RMEC_I2C_ADDRESS_READ, received, &io, &reason) == RMEC_OK);
    CHECK(step(RMEC_I2C_READ, received, &io, &reason) == RMEC_OK && byte == 0xA5U && io.received == 1U);
    CHECK(step(RMEC_I2C_FINISH, I2C_ISR_STOPF, &io, &reason) == RMEC_OK);
    CHECK(step((rmec_i2c_step_t)99, 0U, &io, &reason) == RMEC_ERROR_INTERNAL);
}

static void errors(void)
{
    rmec_i2c_io_t io = {0};
    rmec_i2c_reason_t reason = RMEC_I2C_REASON_NONE;
    CHECK(step(RMEC_I2C_ADDRESS_READ, I2C_ISR_NACKF, &io, &reason) == RMEC_ERROR_HARDWARE);
    CHECK(reason == RMEC_I2C_REASON_ADDRESS_NACK);
    CHECK(step(RMEC_I2C_WRITE, I2C_ISR_NACKF, &io, &reason) == RMEC_ERROR_HARDWARE);
    CHECK(reason == RMEC_I2C_REASON_DATA_NACK);
    CHECK(step(RMEC_I2C_WRITE, I2C_ISR_ARLO | I2C_ISR_NACKF, &io, &reason) == RMEC_ERROR_HARDWARE);
    CHECK(reason == RMEC_I2C_REASON_ARBITRATION_LOST);
    CHECK(step(RMEC_I2C_READ, I2C_ISR_OVR, &io, &reason) == RMEC_ERROR_HARDWARE);
    CHECK(reason == RMEC_I2C_REASON_OVERRUN);
    CHECK(step(RMEC_I2C_READ, I2C_ISR_TIMEOUT, &io, &reason) == RMEC_ERROR_TIMEOUT);
    CHECK(reason == RMEC_I2C_REASON_TIMEOUT);
    CHECK(step(RMEC_I2C_WRITE, I2C_ISR_BERR | I2C_ISR_TXIS, &io, &reason) == RMEC_OK);
    CHECK(mock_i2c.ICR == I2C_ICR_BERRCF);
    CHECK(step(RMEC_I2C_WRITE, I2C_ISR_BERR | I2C_ISR_STOPF, &io, &reason) == RMEC_ERROR_HARDWARE);
    CHECK(reason == RMEC_I2C_REASON_BUS_ERROR);
    const rmec_i2c_backend_t *backend = dmmc02_i2c1.backend;
    mock_i2c.CR1 = I2C_CR1_PE;
    mock_i2c.ISR = I2C_ISR_BUSY | I2C_ISR_ARLO;
    CHECK(backend->abort(dmmc02_i2c1.binding, RMEC_I2C_REASON_ARBITRATION_LOST, false) == RMEC_ERROR_BUSY);
    CHECK(mock_i2c.CR2 == 0U);
    mock_i2c.ISR = I2C_ISR_BUSY | I2C_ISR_NACKF;
    CHECK(backend->abort(dmmc02_i2c1.binding, RMEC_I2C_REASON_ADDRESS_NACK, false) == RMEC_ERROR_BUSY);
    CHECK(mock_i2c.ICR == I2C_ICR_NACKCF && mock_i2c.CR2 == 0U);
    mock_i2c.ISR = I2C_ISR_STOPF;
    CHECK(backend->abort(dmmc02_i2c1.binding, RMEC_I2C_REASON_ADDRESS_NACK, false) == RMEC_OK);
    CHECK((mock_i2c.ICR & (I2C_ICR_NACKCF | I2C_ICR_STOPCF)) == (I2C_ICR_NACKCF | I2C_ICR_STOPCF));
    mock_i2c.ISR = I2C_ISR_BUSY;
    CHECK(backend->abort(dmmc02_i2c1.binding, RMEC_I2C_REASON_TIMEOUT, false) == RMEC_ERROR_BUSY);
    CHECK((mock_i2c.CR2 & I2C_CR2_STOP) != 0U);
    CHECK(backend->abort(dmmc02_i2c1.binding, RMEC_I2C_REASON_TIMEOUT, true) == RMEC_ERROR_HARDWARE);
    CHECK(mock_i2c.CR1 == 0U);
}

static void deadline(void)
{
    uint8_t byte = 0U;
    rmec_i2c_result_t status;
    CHECK(rmec_i2c_init(&dmmc02_i2c1, &config) == RMEC_OK);
    mock_i2c.CR2 = I2C_CR2_STOP;
    CHECK(rmec_i2c_transfer(&dmmc02_i2c1, 8U, NULL, 0U, &byte, 1U, 5U, &status) == RMEC_ERROR_TIMEOUT);
    CHECK(status.reason == RMEC_I2C_REASON_BUS_BUSY && !status.needs_reinit);
    CHECK(mock_i2c.CR2 == I2C_CR2_STOP && starts == 0U);
    mock_i2c.CR2 = 0U;
    ticks = UINT32_MAX - 2U;
    CHECK(rmec_i2c_transfer(&dmmc02_i2c1, 8U, NULL, 0U, &byte, 1U, 5U, &status) == RMEC_ERROR_TIMEOUT);
    CHECK(status.reason == RMEC_I2C_REASON_TIMEOUT && status.needs_reinit && starts == 1U && ticks < 20U);
    CHECK(rmec_i2c_transfer(&dmmc02_i2c1, 8U, NULL, 0U, &byte, 1U, 5U, &status) == RMEC_ERROR_HARDWARE);
    CHECK(status.needs_reinit && starts == 1U);
    CHECK(rmec_i2c_deinit(&dmmc02_i2c1) == RMEC_OK && rmec_i2c_init(&dmmc02_i2c1, &config) == RMEC_OK);
    flow = 1U;
    CHECK(rmec_i2c_transfer(&dmmc02_i2c1, 8U, NULL, 0U, &byte, 1U, 5U, &status) == RMEC_ERROR_HARDWARE);
    CHECK(status.reason == RMEC_I2C_REASON_ADDRESS_NACK && !status.needs_reinit && starts == 2U);
    mock_gpio.IDR = GPIO_PIN_9;
    CHECK(rmec_i2c_transfer(&dmmc02_i2c1, 8U, NULL, 0U, &byte, 1U, 5U, &status) == RMEC_ERROR_TIMEOUT);
    CHECK(status.reason == RMEC_I2C_REASON_BUS_BUSY && !status.needs_reinit && starts == 2U);
}

static void check_i2c2(const I2C_TypeDef *expected, uint32_t expected_clocks)
{
    CHECK(memcmp(&mock_i2c2, expected, sizeof mock_i2c2) == 0);
    CHECK(RCC->APB1LENR == expected_clocks && RCC->APB1LRSTR == 0U &&
          RCC->D2CCIP2R == 0U && gpio_clock && mock_primask == 0U);
    CHECK((mock_gpio.MODER & (15U << 20)) == (10U << 20));
    CHECK((mock_gpio.IDR & I2C2_PINS) == I2C2_PINS);
}

static void combined_recovery(void)
{
    const uint32_t both_clocks = RCC_APB1LENR_I2C1EN | RCC_APB1LENR_I2C2EN;
    CHECK(rmec_i2c_init(&dmmc02_i2c1, &config) == RMEC_OK);
    CHECK(rmec_i2c_init(&dmmc02_i2c2, &config) == RMEC_OK);
    mock_gpio.IDR |= I2C2_PINS;
    const I2C_TypeDef sibling = mock_i2c2;
    const uint8_t tx = 0x52U;
    uint8_t rx[] = {0x11U, 0x22U, 0x33U};
    rmec_i2c_result_t status;
    combined = COMBINED_WRITE_START;
    stall_second_byte = true;
    CHECK(rmec_i2c_transfer(&dmmc02_i2c1, 0x0eU, &tx, 1U, rx, 2U, 30U,
                             &status) == RMEC_ERROR_TIMEOUT);
    CHECK(status.reason == RMEC_I2C_REASON_TIMEOUT && status.needs_reinit);
    /* V1 may leave a valid prefix. The unread byte and the guard stay untouched. */
    CHECK(rx[0] == 0xa5U && rx[1] == 0x22U && rx[2] == 0x33U);
    CHECK(combined == COMBINED_DONE && starts == 2U && requested_stops == 1U);
    CHECK(mock_i2c.CR1 == 0U && (mock_i2c.ISR & I2C_ISR_STOPF) == 0U);
    check_i2c2(&sibling, both_clocks);

    CHECK(rmec_i2c_transfer(&dmmc02_i2c1, 0x0eU, &tx, 1U, rx, 2U, 30U,
                             &status) == RMEC_ERROR_HARDWARE);
    CHECK(status.needs_reinit && starts == 2U && requested_stops == 1U);
    CHECK(rmec_i2c_init(&dmmc02_i2c1, &config) == RMEC_ERROR_BUSY);
    CHECK(rmec_i2c_deinit(&dmmc02_i2c1) == RMEC_OK);
    check_i2c2(&sibling, RCC_APB1LENR_I2C2EN);
    mock_gpio.IDR |= GPIO_PIN_8; /* The external target releases SCL before retry. */
    CHECK(rmec_i2c_init(&dmmc02_i2c1, &config) == RMEC_OK);
    check_i2c2(&sibling, both_clocks);

    combined = COMBINED_WRITE_START;
    stall_second_byte = false;
    rx[0] = 0x11U;
    CHECK(rmec_i2c_transfer(&dmmc02_i2c1, 0x0eU, &tx, 1U, rx, 2U, 30U, &status) == RMEC_OK);
    CHECK(status.reason == RMEC_I2C_REASON_NONE && !status.needs_reinit);
    CHECK(combined == COMBINED_DONE && starts == 4U && requested_stops == 1U);
    CHECK(rx[0] == 0xa5U && rx[1] == 0x5aU && rx[2] == 0x33U);
    CHECK(mock_i2c.CR1 == I2C_CR1_PE && mock_i2c.CR2 == 0U && mock_i2c.ICR == I2C_ICR_STOPCF);
    check_i2c2(&sibling, both_clocks);
}

static void context(void)
{
    const rmec_i2c_backend_t *backend = dmmc02_i2c1.backend;
    mock_ipsr = 3U;
    CHECK(backend->context_status(false) == RMEC_ERROR_NOT_SUPPORTED);
    mock_ipsr = 0U;
    mock_basepri = 1U;
    CHECK(backend->context_status(true) == RMEC_ERROR_NOT_SUPPORTED);
    mock_basepri = 0U;
#ifdef RMEC_DMMC02_RTOS
    scheduler = taskSCHEDULER_SUSPENDED;
    CHECK(backend->context_status(true) == RMEC_ERROR_BUSY);
    scheduler = taskSCHEDULER_NOT_STARTED;
    CHECK(backend->context_status(true) == RMEC_ERROR_NOT_INITIALIZED);
    scheduler = taskSCHEDULER_RUNNING;
    timer_irq = false;
    CHECK(backend->context_status(true) == RMEC_ERROR_NOT_SUPPORTED);
    timer_irq = true;
#else
    mock_systick.CTRL = 0U;
    CHECK(backend->context_status(true) == RMEC_ERROR_NOT_SUPPORTED);
    mock_systick.CTRL = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk;
#endif
    CHECK(backend->context_status(true) == RMEC_OK);
}

int main(int argc, char **argv)
{
    static const struct { const char *name; void (*run)(void); } tests[] = {
        {"lifecycle", lifecycle}, {"transactions", transactions}, {"errors", errors},
        {"deadline", deadline}, {"context", context}, {"combined_recovery", combined_recovery},
    };
    CHECK(argc == 2);
    for (size_t i = 0U; i < sizeof tests / sizeof tests[0]; ++i) {
        if (strcmp(tests[i].name, argv[1]) == 0) {
            tests[i].run();
            return EXIT_SUCCESS;
        }
    }
    return EXIT_FAILURE;
}
