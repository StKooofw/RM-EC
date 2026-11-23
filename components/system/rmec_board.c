#include "rmec_board.h"

#include <stddef.h>

rmec_status_t rmec_board_init(const rmec_board_t *board)
{
    if (board == NULL || board->info == NULL || board->init == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    return board->init();
}

const rmec_board_info_t *rmec_board_get_info(const rmec_board_t *board)
{
    return board == NULL ? NULL : board->info;
}

rmec_status_t rmec_board_read_user_key(const rmec_board_t *board, bool *high)
{
    if (board == NULL || high == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (board->read_user_key == NULL) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    *high = board->read_user_key();
    return RMEC_OK;
}
