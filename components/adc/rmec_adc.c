#include "rmec_adc.h"
#include <stddef.h>

rmec_status_t rmec_adc_pin_mv(uint16_t raw, unsigned int bits, uint32_t reference_mv, uint32_t *mv)
{
    if (mv == NULL || bits == 0U || bits > 16U || reference_mv == 0U || reference_mv > 5000U) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    const uint32_t maximum = (1UL << bits) - 1U;
    if (raw > maximum) { return RMEC_ERROR_INVALID_PARAM; }
    *mv = ((uint32_t)raw * reference_mv + maximum / 2U) / maximum;
    return RMEC_OK;
}
