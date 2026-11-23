#include "dmmc02_gpio.h"

#include "dmmc02_platform.h"

static const rmec_board_info_t dmmc02_info = {
    .name = "DM-MC02",
    .revision = "UNKNOWN",
    .mcu = "STM32H723VGT6",
    .debug_transport = "SWD",
    .flash_size_bytes = 1024U * 1024U,
};

const rmec_board_t dmmc02_board = {
    .info = &dmmc02_info,
    .init = dmmc02_platform_key_init,
    .read_user_key = dmmc02_platform_key_is_high,
};
