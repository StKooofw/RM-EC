#ifndef BMI088_VALIDATION_H
#define BMI088_VALIDATION_H

#include "rmec_bmi088.h"
#include "rmec_spi.h"

rmec_status_t bmi088_validation_transfer(void *bus, const uint8_t *tx, uint8_t *rx,
                                         size_t length, uint32_t timeout_ms);
void bmi088_validation_run(rmec_spi_t *bus, const rmec_bmi088_binding_t *binding,
                            rmec_status_t (*prepare_selects)(void));

#endif
