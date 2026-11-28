#ifndef TEST_TASK_H
#define TEST_TASK_H
#include "FreeRTOS.h"
typedef unsigned int TaskHandle_t;
typedef enum { eSetBits } eNotifyAction;
void taskENTER_CRITICAL(void);
void taskEXIT_CRITICAL(void);
int xTaskNotify(TaskHandle_t task, uint32_t value, eNotifyAction action);
int xTaskNotifyWait(uint32_t entry, uint32_t exit, uint32_t *value, TickType_t ticks);
#endif
