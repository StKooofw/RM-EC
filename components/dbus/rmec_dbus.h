#ifndef RMEC_DBUS_H
#define RMEC_DBUS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    int16_t channel[4];
    uint8_t switch_left, switch_right;
    int16_t mouse_x, mouse_y, mouse_z;
    bool mouse_left, mouse_right;
    uint16_t keyboard;
    /* Board C leaves this word unused. YueLu interprets its low 11 bits
     * as a centered dial. Keep the raw word for receivers without a dial. */
    uint16_t tail_raw;
    int16_t yuelu_dial;
} rmec_dbus_t;

/* Decode one UART-framed 18-byte DBUS packet. Output is unchanged on rejection. */
bool rmec_dbus_decode(const uint8_t *packet, size_t size, rmec_dbus_t *output);
#endif
