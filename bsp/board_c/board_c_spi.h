#ifndef BOARD_C_SPI_H
#define BOARD_C_SPI_H

#include <stdbool.h>
#include "rmec_spi.h"

extern rmec_spi_t board_c_spi1;
void board_c_spi1_select_acc(bool selected);
void board_c_spi1_select_gyro(bool selected);

#endif
