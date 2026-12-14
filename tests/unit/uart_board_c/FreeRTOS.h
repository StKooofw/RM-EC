#ifndef UART_BOARD_C_TEST_FREERTOS_H
#define UART_BOARD_C_TEST_FREERTOS_H

#include <stdint.h>
typedef int32_t BaseType_t;
typedef uint32_t UBaseType_t;
typedef uint32_t StackType_t;
typedef uint32_t TickType_t;
typedef uint32_t configSTACK_DEPTH_TYPE;
typedef struct { unsigned int unused; } StaticTask_t;

#define configMAX_PRIORITIES 4U
#define configMINIMAL_STACK_SIZE 128U
#define configTICK_RATE_HZ 1000U
#define portBYTE_ALIGNMENT 8U
#define portTICK_PERIOD_MS 1U
#define pdMS_TO_TICKS(ms) ((TickType_t)(ms))

#endif
