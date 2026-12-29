#ifndef RMEC_CAN_H
#define RMEC_CAN_H
#include <stdbool.h>
#include <stdint.h>
#include "rmec_status.h"

typedef struct {
    uint16_t id;
    uint8_t length;
    uint8_t data[8];
} rmec_can_frame_t;

/* Static single-owner port. RX BUSY means FIFO empty and no detected RX error.
 * A receive error can consume a frame. TX BUSY means backpressure.
 * On Board C and DM-MC02 a detected CAN peripheral clock loss after start
 * latches HARDWARE until MCU reset. cancel_tx cannot confirm cancellation. */
typedef struct {
    rmec_status_t (*start)(bool silent);
    rmec_status_t (*receive)(rmec_can_frame_t *frame);
    rmec_status_t (*send)(const rmec_can_frame_t *frame);
    void (*cancel_tx)(void);
    /* Optional exact standard-data filter in silent mode. */
    rmec_status_t (*start_listen)(uint16_t feedback_id);
} rmec_can_port_t;

#endif
