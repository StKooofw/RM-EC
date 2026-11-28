#ifndef STM32F407_SPI_H
#define STM32F407_SPI_H

#include "rmec_spi_backend.h"
#include "stm32f4xx.h"

typedef struct {
    GPIO_TypeDef *port;
    unsigned int number;
} stm32f407_spi_pin_t;

typedef struct {
    stm32f407_spi_pin_t sck, miso, mosi, accel_cs, gyro_cs;
    uint32_t gpio_clock_mask;
    unsigned int alternate;
} stm32f407_spi1_binding_t;

extern const rmec_spi_backend_t stm32f407_spi1_backend;
void stm32f407_spi_select(stm32f407_spi_pin_t pin, bool selected);

#endif
