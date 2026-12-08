#ifndef DMMC02_SPI_H
#define DMMC02_SPI_H

#include <stdbool.h>

#include "rmec_spi.h"

extern rmec_spi_t dmmc02_spi2;

/* Board-level selects. Prepare with both deselected before the first transfer. */
rmec_status_t dmmc02_spi2_prepare_selects(void);
void dmmc02_spi2_select_acc(bool selected);
void dmmc02_spi2_select_gyro(bool selected);

#endif
