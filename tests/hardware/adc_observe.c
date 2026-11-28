#include "rmec_adc.h"
#include <stdbool.h>

extern const rmec_adc_port_t rmec_board_adc;
volatile struct {
    uint32_t count;
    rmec_status_t init, status[3];
    uint32_t pin_mv[3];
    uint16_t raw[3];
} rmec_adc_observation;

void rmec_adc_observe(void)
{
    rmec_adc_observation.init = rmec_board_adc.start();
    if (rmec_adc_observation.init != RMEC_OK) { return; }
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
