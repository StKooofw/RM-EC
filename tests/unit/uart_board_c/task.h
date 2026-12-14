#ifndef UART_BOARD_C_TEST_TASK_H
#define UART_BOARD_C_TEST_TASK_H

#include "FreeRTOS.h"
#define taskSCHEDULER_SUSPENDED 0
#define taskSCHEDULER_NOT_STARTED 1
#define taskSCHEDULER_RUNNING 2
BaseType_t xTaskGetSchedulerState(void);
typedef void *TaskHandle_t;
TaskHandle_t xTaskCreateStatic(void (*entry)(void *), const char *name,
                              configSTACK_DEPTH_TYPE words, void *arg,
                              UBaseType_t priority, StackType_t *stack, StaticTask_t *storage);
void vTaskStartScheduler(void);
void vTaskPrioritySet(TaskHandle_t task, UBaseType_t priority);
void vTaskDelay(TickType_t ticks);
BaseType_t xTaskDelayUntil(TickType_t *release, TickType_t period);
TickType_t xTaskPeriodicDelay(TickType_t *release, TickType_t period);
TickType_t xTaskGetTickCount(void);
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t task);
TaskHandle_t xTaskGetIdleTaskHandle(void);

#define pdTRUE 1
#define pdFALSE 0
typedef enum { eSetBits } eNotifyAction;
void taskENTER_CRITICAL(void);
void taskEXIT_CRITICAL(void);
BaseType_t xTaskNotify(TaskHandle_t task, uint32_t value, eNotifyAction action);
BaseType_t xTaskNotifyWait(uint32_t entry, uint32_t exit, uint32_t *value, TickType_t ticks);

#endif
