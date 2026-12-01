#include "board_c_rtos.h"
#include "../../../bsp/board_c/rmec_uart_async.h"
#include "stm32f4xx_hal.h"
#include "task.h"

#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void uart_board_c_enable_timebase(void);
extern uint32_t uart_board_c_mock_tick;

static rmec_system_t system_state;
static bool with_application;
static unsigned int tasks_created, applications_created, delays;
static TickType_t scheduler_tick;
static void (*bootstrap)(void *);
static jmp_buf scheduler_exit;

const rmec_time_source_t board_c_platform_time = {
    .now_ms = HAL_GetTick,
    .delay_ms = board_c_rtos_delay,
};

void HAL_SuspendTick(void) { TIM7->DIER = 0U; }
void HAL_ResumeTick(void) { TIM7->DIER = TIM_DIER_UIE; }
void HAL_Delay(uint32_t ms) { (void)ms; abort(); }
void __NOP(void) { abort(); }
void NVIC_SetPendingIRQ(IRQn_Type irq) { assert(irq == TIM7_IRQn); }
TickType_t xTaskGetTickCount(void) { return scheduler_tick; }
TaskHandle_t xTaskGetIdleTaskHandle(void) { return NULL; }
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t task) { (void)task; return 128U; }
bool board_c_fpu_check(unsigned int task) { return task == 0U; }

TaskHandle_t xTaskCreateStatic(void (*entry)(void *), const char *name,
                              configSTACK_DEPTH_TYPE words, void *arg,
                              UBaseType_t priority, StackType_t *stack, StaticTask_t *storage)
{
    (void)name;
    (void)words;
    (void)stack;
    assert(system_state.state == RMEC_SYSTEM_READY && priority == 2U);
    assert(arg == (void *)(uintptr_t)tasks_created && tasks_created < 2U);
    if (tasks_created++ == 0U) { bootstrap = entry; }
    return storage;
}

static rmec_status_t create_application(void *context)
{
    assert(context == &system_state && system_state.state == RMEC_SYSTEM_READY);
    assert(tasks_created == 2U);
    ++applications_created;
    return RMEC_OK;
}

void vTaskStartScheduler(void)
{
    assert(tasks_created == 2U && applications_created == (with_application ? 1U : 0U));
    assert(system_state.state == RMEC_SYSTEM_READY);
    bootstrap(NULL);
    abort();
}

void vTaskDelay(TickType_t ticks)
{
    assert(system_state.state == RMEC_SYSTEM_RUNNING);
    ++delays;
    const bool hal_tick_enabled = (TIM7->DIER & TIM_DIER_UIE) != 0U;
    if (with_application) {
        /* The first Bootstrap yield is when the lower-priority Robot can start RX. */
        const rmec_uart_async_profile_t dbus = {
            .baud_rate = 100000U, .directions = RMEC_UART_ASYNC_RX, .data_bits = 8U,
            .stop_bits = 1U, .parity = RMEC_UART_PARITY_EVEN, .rx_idle = true,
        };
        const rmec_uart_async_profile_t referee = {
            .baud_rate = 115200U, .directions = RMEC_UART_ASYNC_RX, .data_bits = 8U,
            .stop_bits = 1U, .parity = RMEC_UART_PARITY_NONE,
        };
        assert(rmec_uart_async_init(&rmec_board_c_dbus_uart, &dbus) == RMEC_OK);
        const rmec_status_t status = rmec_uart_async_start(&rmec_board_c_dbus_uart);
        if (status != RMEC_OK) {
            fprintf(stderr, "DBUS start at first Bootstrap yield: status=%d, TIM7 UIE=%u\n",
                    (int)status, hal_tick_enabled ? 1U : 0U);
            exit(EXIT_FAILURE);
        }
        assert(rmec_uart_async_init(&rmec_board_c_referee_uart, &referee) == RMEC_OK);
        assert(rmec_uart_async_start(&rmec_board_c_referee_uart) == RMEC_OK);
        assert(NVIC_GetEnableIRQ(USART3_IRQn) && NVIC_GetEnableIRQ(USART6_IRQn));
        assert(hal_tick_enabled && ticks == 101U && delays == 1U);
        longjmp(scheduler_exit, 1);
    }

    if (delays == 3U) {
        assert(hal_tick_enabled && ticks == 101U);
        assert(scheduler_tick == 42U && HAL_GetTick() == 21U);
        longjmp(scheduler_exit, 1);
    }
    assert(ticks == 21U && hal_tick_enabled == (delays == 2U));
    scheduler_tick += ticks;
    if (hal_tick_enabled) { uart_board_c_mock_tick += ticks; }
}

int main(int argc, char **argv)
{
#ifdef _MSC_VER
    _set_error_mode(_OUT_TO_STDERR);
#endif
    assert(argc == 2);
    with_application = strcmp(argv[1], "robot") == 0;
    assert(with_application || strcmp(argv[1], "plain") == 0);
    const rmec_system_application_t application = {
        .create_task = create_application,
        .context = &system_state,
    };
    uart_board_c_enable_timebase();
    system_state.state = RMEC_SYSTEM_READY;
    system_state.time = &board_c_platform_time;
    assert(rmec_error_init(&system_state.errors) == RMEC_OK);
    if (setjmp(scheduler_exit) == 0) {
        board_c_rtos_start(&system_state, RMEC_OK, with_application ? &application : NULL);
    }
    return 0;
}
