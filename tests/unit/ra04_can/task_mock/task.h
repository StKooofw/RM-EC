#ifndef RA04_CAN_MOCK_TASK_H
#define RA04_CAN_MOCK_TASK_H

#include "FreeRTOS.h"

StaticTask_t *xTaskCreateStatic(TaskFunction_t function, const char *name, uint32_t stack_depth,
                              void *arg, unsigned int priority, StackType_t *stack, StaticTask_t *storage);
TickType_t xTaskGetTickCount(void);
void vTaskDelay(TickType_t ticks);

#endif
