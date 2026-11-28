#ifndef STM32H7_SPI_H
#define STM32H7_SPI_H

#include "rmec_spi_backend.h"

typedef struct {
    void *port;
    uint16_t mask;
} stm32h7_spi_pin_t;

typedef struct {
    stm32h7_spi_pin_t sck, mosi, miso;
    uint32_t alternate;
    uint32_t previous_clock;
    uint32_t previous_switch;
    bool started;
} stm32h7_spi2_binding_t;

extern const rmec_spi_backend_t stm32h7_spi2_backend;

/* Board-owned electrical operations for the two BMI088 selects. */
rmec_status_t stm32h7_spi2_prepare_selects(stm32h7_spi_pin_t acc, stm32h7_spi_pin_t gyro);
void stm32h7_spi2_write_select(stm32h7_spi_pin_t pin, bool high);

#endif
