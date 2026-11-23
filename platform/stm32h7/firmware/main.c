#include "dmmc02_gpio.h"
#include "dmmc02_platform.h"
#include "rmec_system.h"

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

    while (1) {
        bool high;
        if (rmec_board_read_user_key(config.board, &high) == RMEC_OK) {
            rmec_key_high = high ? 1U : 0U;
            ++rmec_samples;
        }
        rmec_delay_ms(config.time, USER_KEY_SAMPLE_MS);
    }
}
