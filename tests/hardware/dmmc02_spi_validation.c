#include "dmmc02_spi_validation.h"

#include "dmmc02_spi.h"
#include "stm32h723xx.h"

/* The candidate remains idle until a debugger supplies a raw TX buffer and length. */
struct {
    uint8_t tx[RMEC_SPI_MAX_TRANSFER_BYTES];
    uint8_t rx[RMEC_SPI_MAX_TRANSFER_BYTES];
    volatile uint32_t request_bytes;
    volatile uint32_t completed;
    volatile rmec_status_t status;
    volatile rmec_status_t deinit_status;
    volatile uint32_t finished;
} rmec_spi_validation;

void dmmc02_spi_validation_poll(void)
{
    const size_t count = rmec_spi_validation.request_bytes;
    if (count == 0U) {
        return;
    }
    rmec_spi_validation.request_bytes = 0U;
    rmec_spi_validation.finished = 0U;
    rmec_spi_validation.completed = 0U;
    rmec_spi_validation.deinit_status = RMEC_ERROR_NOT_INITIALIZED;
    rmec_status_t status = RMEC_ERROR_INVALID_PARAM;
    if (count <= RMEC_SPI_MAX_TRANSFER_BYTES) {
        const rmec_spi_config_t config = {RMEC_SPI_MODE_3, 500000U};
        status = dmmc02_spi2_prepare_selects();
        if (status == RMEC_OK) {
            status = rmec_spi_init(&dmmc02_spi2, &config);
        }
        if (status == RMEC_OK) {
            size_t completed;
            dmmc02_spi2_select_gyro(true);
            status = rmec_spi_transfer(&dmmc02_spi2, rmec_spi_validation.tx,
                                       rmec_spi_validation.rx, count, 20U, &completed);
            for (unsigned int i = 0U; i < 8U; ++i) {
                __NOP();
            }
            dmmc02_spi2_select_gyro(false);
            rmec_spi_validation.completed = (uint32_t)completed;
            rmec_spi_validation.deinit_status = rmec_spi_deinit(&dmmc02_spi2);
        }
    }
    rmec_spi_validation.status = status;
    rmec_spi_validation.finished = 1U;
}
