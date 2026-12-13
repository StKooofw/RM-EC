#ifndef RMEC_ADC_H
#define RMEC_ADC_H
#include <stdint.h>
#include "rmec_status.h"

typedef struct {
    rmec_status_t (*start)(void);
    rmec_status_t (*read)(unsigned int input, uint16_t *raw);
    unsigned int resolution_bits;
    unsigned int input_count;
} rmec_adc_port_t;

/* Static BSP binding. A single foreground task starts and reads the port.
 * A successful start reserves it for the rest of the firmware run. */
extern const rmec_adc_port_t rmec_board_adc;

/* Nominal pin voltage, rounded to nearest millivolt. */
rmec_status_t rmec_adc_pin_mv(uint16_t raw, unsigned int bits, uint32_t reference_mv, uint32_t *mv);
#endif
