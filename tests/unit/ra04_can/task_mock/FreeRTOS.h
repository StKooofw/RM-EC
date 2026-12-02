#ifndef RA04_CAN_MOCK_FREERTOS_H
#define RA04_CAN_MOCK_FREERTOS_H

#include <stddef.h>
#include <stdint.h>

#define configTICK_RATE_HZ 1000U
#define portBYTE_ALIGNMENT 8U

typedef uint32_t TickType_t;
typedef uint32_t StackType_t;
typedef struct { int unused; } StaticTask_t;
typedef StaticTask_t *TaskHandle_t;
typedef void (*TaskFunction_t)(void *);

#endif
