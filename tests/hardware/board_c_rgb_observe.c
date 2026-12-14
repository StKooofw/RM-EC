#include "board_c_rgb_observe.h"
#include "board_c_io.h"
#include "rmec_time.h"

extern const rmec_time_source_t board_c_platform_time;

/* The foreground caller owns all three TIM5 channels for the duration of the indication. */
volatile rmec_status_t board_c_blue_led_status;
volatile rmec_status_t board_c_rgb_status[3]; /* Blue, green, red. */

void board_c_rgb_observe(void)
{
    rmec_pwm_t *const rgb[] = {&board_c_blue_led_pwm, &board_c_green_led_pwm, &board_c_red_led_pwm};
    bool acquired[3] = {false};
    bool enabled = false;
    for (unsigned int i = 0U; i < 3U; ++i) {
        const rmec_pwm_config_t config = {.frequency_hz = 1000U, .duty_permyriad = 1000U * (i + 1U)};
        rmec_pwm_rate_t rate;
        rmec_status_t status = rmec_pwm_init(rgb[i], &config, &rate);
        acquired[i] = status == RMEC_OK || status == RMEC_ERROR_HARDWARE;
        if (status == RMEC_OK) {
            status = rmec_pwm_set_enabled(rgb[i], true);
            enabled |= status == RMEC_OK;
        }
        board_c_rgb_status[i] = status;
    }
    if (enabled) { rmec_delay_ms(&board_c_platform_time, 100U); }
    for (unsigned int i = 0U; i < 3U; ++i) {
        if (acquired[i]) {
            const rmec_status_t status = rmec_pwm_deinit(rgb[i]);
            if (board_c_rgb_status[i] == RMEC_OK) { board_c_rgb_status[i] = status; }
        }
    }
    board_c_blue_led_status = board_c_rgb_status[0];
}
