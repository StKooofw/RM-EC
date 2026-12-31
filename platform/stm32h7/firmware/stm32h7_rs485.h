#ifndef STM32H7_RS485_H
#define STM32H7_RS485_H

#include "rmec_rs485_backend.h"

typedef struct {
    void (*pins)(bool active, bool tx);
    rmec_rs485_de_t (*sample_de)(void);
    bool (*pins_active)(bool tx);
    bool (*pins_isolated)(void);
} stm32h7_rs485_pins_t;

/* V1 keeps a single foreground owner. Use a static descriptor, including during failed isolation. */
rmec_status_t stm32h7_rs485_v1_start(const stm32h7_rs485_pins_t *pins, bool enable_tx);
rmec_status_t stm32h7_rs485_v1_receive(uint8_t *byte);
rmec_status_t stm32h7_rs485_v1_send(const uint8_t *data, size_t size);
void stm32h7_rs485_v1_stop(void);

/* USART2 physical ownership and clock/reset operations shared with V1. */
rmec_status_t stm32h7_rs485_usart2_claim(void);
void stm32h7_rs485_usart2_release(void);
rmec_status_t stm32h7_rs485_usart2_preflight(uint32_t *brr);
bool stm32h7_rs485_line_valid(bool sending);
bool stm32h7_rs485_link_valid(uint32_t isr, bool sending);
rmec_status_t stm32h7_rs485_quiesce(const void *hardware, rmec_rs485_link_t *link);
bool stm32h7_rs485_wait_ack(uint32_t expected);
void stm32h7_rs485_usart2_clock_start(uint32_t brr);
void stm32h7_rs485_usart2_clock_stop(void);

extern const rmec_rs485_backend_t stm32h7_rs485_usart2_backend;

#endif
