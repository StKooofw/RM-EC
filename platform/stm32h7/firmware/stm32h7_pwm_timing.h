#ifndef STM32H7_PWM_TIMING_H
#define STM32H7_PWM_TIMING_H

#include "rmec_pwm.h"

typedef struct {
    uint16_t prescaler;
    uint16_t period_counts;
} stm32h7_pwm_timing_t;

static inline uint32_t stm32h7_pwm_timer_hz(uint32_t hclk, uint32_t pclk,
                                          uint32_t apb_encoding, bool timpre)
{
    return apb_encoding <= (timpre ? 5U : 4U) ? hclk : (timpre ? 4U : 2U) * pclk;
}

/* TIM12 uses the smallest prescaler that fits a full-duty CCR in 16 bits.
 * Compare the adjacent periods by frequency error, rather than period error. */
static inline bool stm32h7_pwm_timing(uint32_t clock, uint32_t frequency,
                                     stm32h7_pwm_timing_t *timing)
{
    if (frequency == 0U || frequency > clock / 2U) {
        return false;
    }
    const uint64_t timer_span = (uint64_t)frequency * UINT16_MAX;
    const uint32_t divider = (uint32_t)((clock + timer_span - 1U) / timer_span);
    if (divider > 65536U) {
        return false;
    }
    const uint64_t step = (uint64_t)divider * frequency;
    const uint32_t floor_counts = (uint32_t)(clock / step);
    const uint64_t remainder = clock % step;
    uint32_t counts = floor_counts;
    if (remainder != 0U && floor_counts < UINT16_MAX &&
        remainder * (floor_counts + 1U) >= (step - remainder) * floor_counts) {
        ++counts;
    }
    const uint64_t target = step * counts;
    const uint64_t error = target > clock ? target - clock : clock - target;
    if (error * 1000U > target) {
        return false;
    }
    timing->prescaler = (uint16_t)(divider - 1U);
    timing->period_counts = (uint16_t)counts;
    return true;
}

static inline uint16_t stm32h7_pwm_compare(uint16_t counts, uint16_t duty)
{
    return (uint16_t)(((uint32_t)counts * duty + RMEC_PWM_DUTY_FULL_SCALE / 2U) /
                      RMEC_PWM_DUTY_FULL_SCALE);
}

#endif
