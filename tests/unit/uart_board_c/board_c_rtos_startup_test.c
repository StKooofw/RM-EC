#include "assembly.h"
#include "board_c_rtos.h"
#include "rmec_can.h"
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
static bool robot, can_bench, can_creation_failure, can_dispatched;
static bool topic, topic_creation_failure, topic_created;
static unsigned int tasks_created, applications_created, delays;
static TickType_t scheduler_tick;
static void (*bootstrap)(void *), (*can_task)(void *);
static uint32_t can_start_tick;

static jmp_buf scheduler_exit;

const rmec_time_source_t board_c_platform_time = {
    .now_ms = HAL_GetTick,
    .delay_ms = board_c_rtos_delay,
};

void HAL_SuspendTick(void) { TIM7->DIER = 0U; }
void HAL_ResumeTick(void) { TIM7->DIER = TIM_DIER_UIE; }
void HAL_Delay(uint32_t ms) { (void)ms; abort(); }
void __NOP(void)
{
    assert(tasks_created == 2U && applications_created == 0U);
    assert(!system_state.application_task_created);
    if (topic_creation_failure) {
        assert(topic_created && system_state.state == RMEC_SYSTEM_READY);
        assert(!system_state.application_task_creation_attempted);
    } else {
        assert(can_creation_failure && system_state.state == RMEC_SYSTEM_ERROR);
    }
    assert(delays == 0U && !can_dispatched);
    longjmp(scheduler_exit, 1);
}
void NVIC_SetPendingIRQ(IRQn_Type irq) { assert(irq == TIM7_IRQn); }
TickType_t xTaskGetTickCount(void) { return scheduler_tick; }
TaskHandle_t xTaskGetIdleTaskHandle(void) { return NULL; }
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t task) { (void)task; return 128U; }
bool board_c_fpu_check(unsigned int task) { return task == 0U; }

TaskHandle_t xTaskCreateStatic(void (*entry)(void *), const char *name,
                              configSTACK_DEPTH_TYPE words, void *arg,
                              UBaseType_t priority, StackType_t *stack, StaticTask_t *storage)
{
    assert(system_state.state == RMEC_SYSTEM_READY && stack != NULL);
    if (strcmp(name, "CAN bench") == 0) {
        assert(can_bench && tasks_created == 2U && applications_created == 0U);
        assert(priority == 1U && words == 384U && arg == NULL);
        can_task = entry;
        return can_creation_failure ? NULL : storage;
    }
    assert(priority == 2U && words == 256U);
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

static bool create_topic(void)
{
    assert(topic && !topic_created && tasks_created == 2U);
    assert(system_state.state == RMEC_SYSTEM_READY);
    assert(!system_state.application_task_creation_attempted);
    topic_created = true;
    return !topic_creation_failure;
}

void vTaskStartScheduler(void)
{
    assert(tasks_created == 2U && applications_created == (robot ? 1U : 0U));
    assert(!can_creation_failure && !topic_creation_failure);
    assert(topic_created == topic && system_state.state == RMEC_SYSTEM_READY);
    assert(system_state.application_task_created == (robot || can_bench));
    if (can_bench) {
        assert(can_task != NULL);
    }
    bootstrap(NULL);
    abort();
}

static rmec_status_t can_start(bool silent)
{
    assert(silent && system_state.state == RMEC_SYSTEM_RUNNING);
    assert((TIM7->DIER & TIM_DIER_UIE) != 0U && delays == 1U);
    can_start_tick = HAL_GetTick();
    return RMEC_OK;
}

static rmec_status_t can_receive(rmec_can_frame_t *frame)
{
    (void)frame;
    assert(can_dispatched && HAL_GetTick() == can_start_tick);
    return RMEC_ERROR_BUSY;
}

static rmec_status_t unexpected_send(const rmec_can_frame_t *frame)
{
    (void)frame;
    abort();
}

static void unexpected_cancel(void)
{
    abort();
}

const rmec_can_port_t rmec_bench_can = {
    .start = can_start,
    .receive = can_receive,
    .send = unexpected_send,
    .cancel_tx = unexpected_cancel,
};

void vTaskDelay(TickType_t ticks)
{
    assert(system_state.state == RMEC_SYSTEM_RUNNING);
    ++delays;
    const bool hal_tick_enabled = (TIM7->DIER & TIM_DIER_UIE) != 0U;
    if (can_bench) {
        if (!can_dispatched) {
            if (!hal_tick_enabled || ticks != 101U) {
                fprintf(stderr, "CAN bench first Bootstrap yield: TIM7 UIE=%u, RTOS delay=%lu\n",
                        hal_tick_enabled ? 1U : 0U, (unsigned long)ticks);
                exit(EXIT_FAILURE);
            }
            assert(delays == 1U && can_task != NULL && system_state.application_task_created);
            can_dispatched = true;
            can_task(NULL);
            abort();
        }
        assert(hal_tick_enabled && delays == 2U && ticks == 3U);
        scheduler_tick += ticks;
        uart_board_c_mock_tick += ticks;
        assert(HAL_GetTick() - can_start_tick == 3U);
        longjmp(scheduler_exit, 1);
    }
    if (robot) {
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
    robot = strcmp(argv[1], "robot") == 0;
    can_creation_failure = strcmp(argv[1], "can-failure") == 0;
    can_bench = can_creation_failure || strcmp(argv[1], "can") == 0;
    topic_creation_failure = strcmp(argv[1], "topic-failure") == 0;
    topic = topic_creation_failure || strcmp(argv[1], "topic") == 0;
    assert(robot || can_bench || topic || strcmp(argv[1], "plain") == 0);
    const rmec_system_application_t application = {
        .create_task = create_application,
        .context = &system_state,
    };
    uart_board_c_enable_timebase();
    system_state.state = RMEC_SYSTEM_READY;
    system_state.time = &board_c_platform_time;
    assert(rmec_error_init(&system_state.errors) == RMEC_OK);
    const rmec_system_application_t *selected_application = NULL;
    if (can_bench) {
        selected_application = &rmec_can_bench_application;
    } else if (robot) {
        selected_application = &application;
    }
    if (setjmp(scheduler_exit) == 0) {
        board_c_rtos_start(&system_state, RMEC_OK, selected_application, topic ? create_topic : NULL);
    }
    assert(topic_created == topic);
    return 0;
}
