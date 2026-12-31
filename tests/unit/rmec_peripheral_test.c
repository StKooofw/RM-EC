#include "rmec_adc.h"
#include "rmec_rs485.h"
#include "rmec_rs485_rx.h"
#include "../../platform/stm32h7/firmware/stm32h7_rs485.h"
#include "stm32h7xx_hal.h"
#define CHECK(x) do { if (!(x)) { return __LINE__; } } while (0)
mock_rcc_t mock_rcc;
mock_uart_t mock_uart;
static bool active, tx;
static uint32_t ticks;
uint32_t HAL_GetTick(void) { return ++ticks; }
uint32_t HAL_RCC_GetPCLK1Freq(void) { return 64000000U; }
static void mock_pins(bool enabled, bool transmit) { active = enabled; tx = transmit; }
static rmec_rs485_de_t mock_de(void) { return RMEC_RS485_DE_LOW; }
static bool mock_active(bool sending) { return active && tx == sending; }
static bool mock_isolated(void) { return !active && !tx; }
static const stm32h7_rs485_pins_t mock_binding = {
    .pins = mock_pins, .sample_de = mock_de, .pins_active = mock_active,
    .pins_isolated = mock_isolated,
};
static rmec_status_t start(bool enable_tx)
{
    return stm32h7_rs485_v1_start(&mock_binding, enable_tx);
}
const rmec_rs485_port_t dmmc02_rs485 = {
    .start = start,
    .receive = stm32h7_rs485_v1_receive,
    .send = stm32h7_rs485_v1_send,
    .stop = stm32h7_rs485_v1_stop,
};

typedef struct {
    uint8_t bytes[2];
    unsigned int count, gaps;
} rs485_sample_t;

static void record_byte(void *context, uint8_t byte)
{
    rs485_sample_t *sample = context;
    if (sample->count < sizeof(sample->bytes)) {
        sample->bytes[sample->count] = byte;
    }
    ++sample->count;
}

static void reset_frame(void *context)
{
    rs485_sample_t *sample = context;
    sample->count = 0;
    ++sample->gaps;
}

static rmec_status_t frame_receive(uint8_t *byte)
{
    static unsigned int next;
    switch (next++) {
    case 0: *byte = 0xA1; return RMEC_OK;
    case 1: return RMEC_ERROR_HARDWARE;
    case 2: *byte = 0xB2; return RMEC_OK;
    case 3: *byte = 0xC3; return RMEC_OK;
    default: return RMEC_ERROR_BUSY;
    }
}

static int test_rs485_poll(void)
{
    rs485_sample_t sample = {0};
    const rmec_rs485_port_t port = {.receive = frame_receive};
    const rmec_rs485_rx_sink_t sink = {record_byte, reset_frame, &sample};
    CHECK(rmec_rs485_rx_poll(&port, &sink, 0) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_rs485_rx_poll(&port, &sink, 1) == RMEC_OK);
    CHECK(sample.count == 1 && sample.bytes[0] == 0xA1 && sample.gaps == 0);
    CHECK(rmec_rs485_rx_poll(&port, &sink, 4) == RMEC_ERROR_HARDWARE);
    CHECK(sample.count == 0 && sample.gaps == 1);
    CHECK(rmec_rs485_rx_poll(&port, &sink, 4) == RMEC_OK);
    CHECK(sample.count == 2 && sample.bytes[0] == 0xB2 && sample.bytes[1] == 0xC3 && sample.gaps == 1);
    return 0;
}

int main(void)
{
    uint32_t mv = 7;
    CHECK(rmec_adc_pin_mv(4095, 12, 3300, &mv) == RMEC_OK && mv == 3300);
    CHECK(rmec_adc_pin_mv(2048, 12, 3300, &mv) == RMEC_OK && mv == 1650);
    CHECK(rmec_adc_pin_mv(4096, 12, 3300, &mv) == RMEC_ERROR_INVALID_PARAM && mv == 1650);
    CHECK(rmec_adc_pin_mv(0, 0, 3300, &mv) == RMEC_ERROR_INVALID_PARAM);
    uint8_t byte = 42;
    CHECK(dmmc02_rs485.receive(&byte) == RMEC_ERROR_NOT_INITIALIZED);
    mock_rcc.D2CCIP2R = 1;
    CHECK(dmmc02_rs485.start(false) == RMEC_ERROR_NOT_SUPPORTED);
    mock_rcc.D2CCIP2R = 0;
    CHECK(dmmc02_rs485.start(false) == RMEC_OK && active && !tx && mock_uart.BRR == 556);
    CHECK(dmmc02_rs485.send(&byte, 1) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(dmmc02_rs485.receive(&byte) == RMEC_ERROR_BUSY);
    mock_uart.ISR = USART_ISR_RXNE_RXFNE;
    mock_uart.RDR = 173;
    CHECK(dmmc02_rs485.receive(&byte) == RMEC_OK && byte == 173);
    mock_uart.ISR = USART_ISR_ORE;
    CHECK(dmmc02_rs485.receive(&byte) == RMEC_ERROR_HARDWARE && mock_uart.ICR == 15);
    dmmc02_rs485.stop();
    CHECK(dmmc02_rs485.start(true) == RMEC_OK && active && tx && mock_uart.CR3 == USART_CR3_DEM);
    mock_uart.ISR = USART_ISR_TC | USART_ISR_TXE_TXFNF;
    CHECK(dmmc02_rs485.send(&byte, 1) == RMEC_OK && mock_uart.TDR == byte);
    mock_uart.ISR = 0;
    CHECK(dmmc02_rs485.send(&byte, 1) == RMEC_ERROR_TIMEOUT && !active && !tx && !mock_rcc.APB1LENR);
    return test_rs485_poll();
}
