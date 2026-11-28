#include "dmmc02_gpio.h"
#include "dmmc02_platform.h"
#include "rmec_system.h"

#ifdef RMEC_DMMC02_VL53L0X_DIAGNOSTIC
void dmmc02_vl53l0x_run(void);
#endif

#ifdef RMEC_DMMC02_UART_DIAGNOSTIC
#include "dmmc02_uart_validation.h"
#endif
#ifdef RMEC_DMMC02_SPI_DIAGNOSTIC
#include "dmmc02_spi_validation.h"
#endif
#ifdef RMEC_DMMC02_PWM_DIAGNOSTIC
#include "dmmc02_pwm_validation.h"
#endif

enum { USER_KEY_SAMPLE_MS = 20U };

static rmec_system_t rmec_system;
static volatile rmec_status_t rmec_startup_status;
static volatile uint32_t rmec_samples;
static volatile uint32_t rmec_key_high;

static const rmec_system_config_t config = {
    .platform_init = dmmc02_platform_init,
    .board = &dmmc02_board,
    .time = &dmmc02_platform_time,
};

#ifdef RMEC_RS485_BENCH
void dmmc02_rs485_observe_start(void);
void dmmc02_rs485_observe_poll(void);
#endif

int main(void)
{
    rmec_status_t status = rmec_system_init(&rmec_system, &config);
    if (status == RMEC_OK) {
        status = rmec_system_start(&rmec_system);
    }
    rmec_startup_status = status;
    if (status != RMEC_OK) {
        dmmc02_platform_stop();
    }

#ifdef RMEC_DMMC02_UART_DIAGNOSTIC
    dmmc02_uart_validation_run();
#endif
#ifdef RMEC_DMMC02_VL53L0X_DIAGNOSTIC
    dmmc02_vl53l0x_run();
#endif
#ifdef RMEC_ADC_BENCH
    extern void rmec_adc_observe(void);
    rmec_adc_observe();
#endif
#ifdef RMEC_RS485_BENCH
    dmmc02_rs485_observe_start();
    uint32_t key_sample_time = rmec_time_now_ms(config.time);
#endif
    while (1) {
#ifdef RMEC_DMMC02_SPI_DIAGNOSTIC
        dmmc02_spi_validation_poll();
#endif
#ifdef RMEC_DMMC02_PWM_DIAGNOSTIC
        dmmc02_pwm_validation_poll();
#endif
#ifdef RMEC_RS485_BENCH
        dmmc02_rs485_observe_poll();
        if (rmec_time_elapsed_ms(config.time, key_sample_time) < USER_KEY_SAMPLE_MS) {
            continue;
        }
        key_sample_time = rmec_time_now_ms(config.time);
#endif
        bool high;
        if (rmec_board_read_user_key(config.board, &high) == RMEC_OK) {
            rmec_key_high = high ? 1U : 0U;
            ++rmec_samples;
        }
#ifndef RMEC_RS485_BENCH
        rmec_delay_ms(config.time, USER_KEY_SAMPLE_MS);
#endif
    }
}
