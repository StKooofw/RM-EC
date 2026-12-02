#ifndef BOARD_C_RGB_OBSERVE_H
#define BOARD_C_RGB_OBSERVE_H

#include "rmec_status.h"

extern volatile rmec_status_t board_c_blue_led_status;
extern volatile rmec_status_t board_c_rgb_status[3];

void board_c_rgb_observe(void);

#endif
