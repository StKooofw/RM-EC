#ifndef RMEC_BOARD_H
#define RMEC_BOARD_H

#include <stdbool.h>
#include <stdint.h>

#include "rmec_status.h"

typedef struct {
    const char *name;
    const char *revision;
    const char *mcu;
    const char *debug_transport;
    uint32_t flash_size_bytes;
} rmec_board_info_t;

typedef struct {
    const rmec_board_info_t *info;
    rmec_status_t (*init)(void);
    /* NULL denotes an unsupported user key. Call only after board initialization. */
    bool (*read_user_key)(void);
} rmec_board_t;

rmec_status_t rmec_board_init(const rmec_board_t *board);
const rmec_board_info_t *rmec_board_get_info(const rmec_board_t *board);
rmec_status_t rmec_board_read_user_key(const rmec_board_t *board, bool *high);

#endif
