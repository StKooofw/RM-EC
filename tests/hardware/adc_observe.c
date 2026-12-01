#include "rmec_adc.h"

extern const rmec_adc_port_t rmec_board_adc;
volatile struct {
    uint32_t count;
    rmec_status_t init, status[3];
    uint32_t pin_mv[3];
    uint16_t raw[3];
    rmec_status_t first_init;
} rmec_adc_observation;

void rmec_adc_observe(void)
{
    rmec_status_t status = rmec_board_adc.start();
    rmec_adc_observation.first_init = status;
#ifdef STM32H723xx
    /* The H723 backend releases ADC12 on startup timeout. Retry once. */
    if (status == RMEC_ERROR_TIMEOUT) { status = rmec_board_adc.start(); }
#endif
    rmec_adc_observation.init = status;
    if (status != RMEC_OK) { return; }
    for (unsigned int pass = 0; pass < 32U; ++pass) {
        for (unsigned int i = 0; i < rmec_board_adc.input_count; ++i) {
            uint16_t raw;
            rmec_adc_observation.status[i] = rmec_board_adc.read(i, &raw);
            if (rmec_adc_observation.status[i] == RMEC_OK) {
                uint32_t millivolts;
                rmec_adc_observation.raw[i] = raw;
                if (rmec_adc_pin_mv(raw, rmec_board_adc.resolution_bits, 3300U, &millivolts) == RMEC_OK) {
                    rmec_adc_observation.pin_mv[i] = millivolts;
                }
            }
        }
        ++rmec_adc_observation.count;
    }
}
