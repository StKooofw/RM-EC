#ifndef RMEC_DMMC02_FREERTOS_CONFIG_H
#define RMEC_DMMC02_FREERTOS_CONFIG_H

#include "stm32h723xx.h"

_Noreturn void dmmc02_rtos_assert(const char *file, unsigned int line);

#define configCPU_CLOCK_HZ SystemCoreClock
#define configTICK_RATE_HZ 1000U
#define configTICK_TYPE_WIDTH_IN_BITS TICK_TYPE_WIDTH_32_BITS
#define configUSE_TICKLESS_IDLE 0
#define configUSE_PREEMPTION 1
#define configMAX_PRIORITIES 5U
#define configMINIMAL_STACK_SIZE 128U
#define configMAX_TASK_NAME_LEN 16U
#define configUSE_IDLE_HOOK 1
#define configUSE_TICK_HOOK 0
#define configUSE_TIMERS 0
#define configUSE_CO_ROUTINES 0
#define configNUMBER_OF_CORES 1
#define configENABLE_MPU 0
#define configSUPPORT_STATIC_ALLOCATION 1
#define configSUPPORT_DYNAMIC_ALLOCATION 0
#define configKERNEL_PROVIDED_STATIC_MEMORY 0
#define configCHECK_FOR_STACK_OVERFLOW 2

#define INCLUDE_xTaskDelayUntil 1
#define INCLUDE_vTaskDelay 1
#define INCLUDE_vTaskPrioritySet 1
#define INCLUDE_xTaskGetSchedulerState 1
#define INCLUDE_uxTaskGetStackHighWaterMark 1
#define configUSE_TASK_NOTIFICATIONS 1
#ifdef RMEC_DMMC02_FPU_DIAGNOSTIC
#define INCLUDE_vTaskSuspend 1
void dmmc02_fpu_trace_switch_in(const void *task);
#define traceTASK_SWITCHED_IN() dmmc02_fpu_trace_switch_in(pxCurrentTCB)
#endif

#define configPRIO_BITS __NVIC_PRIO_BITS
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY 15U
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY 5U
#define configMAX_SYSCALL_INTERRUPT_PRIORITY                                                       \
    (configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << (8U - configPRIO_BITS))
#define configCHECK_HANDLER_INSTALLATION 1
#define configASSERT(condition)                                                                    \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            dmmc02_rtos_assert(__FILE_NAME__, __LINE__);                                           \
        }                                                                                          \
    } while (0)

_Static_assert(configPRIO_BITS == 4U, "Unexpected H723 NVIC priority width");
_Static_assert(configMAX_SYSCALL_INTERRUPT_PRIORITY == 0x50U, "Wrong BASEPRI threshold");

#define vPortSVCHandler SVC_Handler
#define xPortPendSVHandler PendSV_Handler
#define xPortSysTickHandler SysTick_Handler

#ifdef RMEC_CPU_PROFILE
void rmec_infra_runtime_init(void);
uint64_t rmec_infra_runtime_now(void);
#define INCLUDE_xTaskGetIdleTaskHandle 1
#define configGENERATE_RUN_TIME_STATS 1
#define configUSE_TRACE_FACILITY 1
#define configRUN_TIME_COUNTER_TYPE uint64_t
#define portCONFIGURE_TIMER_FOR_RUN_TIME_STATS() rmec_infra_runtime_init()
#define portGET_RUN_TIME_COUNTER_VALUE() rmec_infra_runtime_now()
#endif

#endif
