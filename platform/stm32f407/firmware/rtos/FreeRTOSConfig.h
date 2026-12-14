#ifndef BOARD_C_FREERTOS_CONFIG_H
#define BOARD_C_FREERTOS_CONFIG_H

#include "stm32f4xx.h"

_Noreturn void board_c_rtos_fail(unsigned int reason);

#define configCPU_CLOCK_HZ SystemCoreClock
#define configTICK_RATE_HZ 1000U
#define configTICK_TYPE_WIDTH_IN_BITS TICK_TYPE_WIDTH_32_BITS
#define configUSE_PREEMPTION 1
#define configMAX_PRIORITIES 4U
#define configMINIMAL_STACK_SIZE 128U
#define configUSE_IDLE_HOOK 1
#define configUSE_TICK_HOOK 0
#define configUSE_CO_ROUTINES 0
#define configUSE_TIMERS 0
#define configSUPPORT_STATIC_ALLOCATION 1
#define configSUPPORT_DYNAMIC_ALLOCATION 0
#define configKERNEL_PROVIDED_STATIC_MEMORY 0
#define configCHECK_FOR_STACK_OVERFLOW 2
#define INCLUDE_vTaskDelay 1
#define INCLUDE_vTaskPrioritySet 1
#define INCLUDE_xTaskDelayUntil 1
#define INCLUDE_xTaskGetSchedulerState 1
#define INCLUDE_uxTaskGetStackHighWaterMark 1
#define INCLUDE_xTaskGetIdleTaskHandle 1
#define configPRIO_BITS __NVIC_PRIO_BITS
#define configMAX_SYSCALL_INTERRUPT_PRIORITY (5U << (8U - configPRIO_BITS))
#define configCHECK_HANDLER_INSTALLATION 1
#define configASSERT(condition) do { if (!(condition)) { board_c_rtos_fail(1U); } } while (0)

#define vPortSVCHandler SVC_Handler
#define xPortPendSVHandler PendSV_Handler
#define xPortSysTickHandler SysTick_Handler

#ifdef RMEC_CPU_PROFILE
void rmec_infra_runtime_init(void);
uint64_t rmec_infra_runtime_now(void);
#define configGENERATE_RUN_TIME_STATS 1
#define configUSE_TRACE_FACILITY 1
#define configRUN_TIME_COUNTER_TYPE uint64_t
#define portCONFIGURE_TIMER_FOR_RUN_TIME_STATS() rmec_infra_runtime_init()
#define portGET_RUN_TIME_COUNTER_VALUE() rmec_infra_runtime_now()
#endif

#endif
