#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>

#include "dmmc02_context.h"
#include "dmmc02_platform.h"
#include "rmec_error.h"
#include "rmec_error_lock.h"
#include "stm32h7xx_hal.h"
#include "task.h"

static void require(bool ok, int line)
{
    if (!ok) {
        fprintf(stderr, "%s:%d: check failed\n", __FILE__, line);
        abort();
    }
}

#define CHECK(expr) require((expr), __LINE__)

mock_systick_t mock_systick = {SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk};
mock_rcc_t mock_rcc;
mock_tim_t mock_tim23;
uint32_t mock_ipsr, mock_primask, mock_basepri, mock_faultmask;
uint32_t uwTickPrio, uwTickFreq = HAL_TICK_FREQ_1KHZ;
static uint32_t hal_now, kernel_now, hal_calls, task_calls, last_delay;
static int scheduler_state = taskSCHEDULER_RUNNING;
static jmp_buf delay_fault;
static bool expect_fault;

uint32_t __get_IPSR(void)
{
    return mock_ipsr;
}

uint32_t __get_PRIMASK(void)
{
    return mock_primask;
}

uint32_t __get_BASEPRI(void)
{
    return mock_basepri;
}

uint32_t __get_FAULTMASK(void)
{
    return mock_faultmask;
}

void __disable_irq(void)
{
    mock_primask = 1U;
}

void __set_PRIMASK(uint32_t mask)
{
    mock_primask = mask;
}

_Noreturn void dmmc02_platform_stop(void)
{
    CHECK(expect_fault);
    longjmp(delay_fault, 1);
}

void HAL_Delay(uint32_t duration_ms)
{
    ++hal_calls;
    last_delay = duration_ms;
    hal_now += duration_ms;
}

int xTaskGetSchedulerState(void)
{
    return scheduler_state;
}

void vTaskDelay(TickType_t ticks)
{
    ++task_calls;
    last_delay = ticks;
    kernel_now += ticks;
}

static uint32_t now_ms(void)
{
    return hal_now;
}

static const rmec_time_source_t source = {now_ms, dmmc02_delay_ms};

static void rejected_delay(uint32_t duration_ms)
{
    const uint32_t before_calls = hal_calls + task_calls;
    expect_fault = true;
    if (setjmp(delay_fault) == 0) {
        rmec_delay_ms(&source, duration_ms);
        CHECK(false);
    }
    expect_fault = false;
    CHECK(before_calls == hal_calls + task_calls);
}

static void test_delay(void)
{
    CHECK(rmec_time_now_ms(&source) == 0U);
    rmec_delay_ms(&source, 0U);
    CHECK(hal_calls + task_calls == 0U);
    rmec_delay_ms(&source, 1U);
#ifdef RMEC_DMMC02_RTOS
    CHECK(hal_calls == 0U && task_calls == 1U && last_delay == 2U && kernel_now == 2U);
    CHECK(rmec_time_now_ms(&source) == 0U);
#else
    CHECK(hal_calls == 1U && task_calls == 0U && last_delay == 1U);
    CHECK(rmec_time_now_ms(&source) == 1U);
#endif
    rmec_delay_ms(&source, UINT32_MAX - 1U);
#ifdef RMEC_DMMC02_RTOS
    CHECK(last_delay == UINT32_MAX);
    scheduler_state = taskSCHEDULER_NOT_STARTED;
    rejected_delay(1U);
    scheduler_state = taskSCHEDULER_SUSPENDED;
    rejected_delay(1U);
    scheduler_state = taskSCHEDULER_RUNNING;
#else
    CHECK(last_delay == UINT32_MAX - 1U && hal_now == UINT32_MAX);
#endif
    rejected_delay(UINT32_MAX);
    mock_ipsr = 177U;
    rmec_delay_ms(&source, 0U);
    rejected_delay(1U);
    mock_ipsr = 0U;
    mock_primask = 1U;
    rejected_delay(1U);
    mock_primask = 0U;
    mock_basepri = 0x50U;
    rejected_delay(1U);
    mock_basepri = 0U;
    mock_faultmask = 1U;
    rejected_delay(1U);
    mock_faultmask = 0U;
    mock_systick.CTRL = SysTick_CTRL_ENABLE_Msk;
    rejected_delay(1U);
    mock_systick.CTRL = SysTick_CTRL_TICKINT_Msk;
    rejected_delay(1U);
    mock_systick.CTRL = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk;
}

static void test_error_context(void)
{
    uint32_t outer, inner;
    CHECK(rmec_error_lock_enter(&outer) && outer == 0U && mock_primask == 1U);
    CHECK(rmec_error_lock_enter(&inner) && inner == 1U && mock_primask == 1U);
    rmec_error_lock_leave(inner);
    CHECK(mock_primask == 1U);
    rmec_error_lock_leave(outer);
    CHECK(mock_primask == 0U);

    rmec_error_manager_t manager;
    const rmec_error_record_t record = {.code = RMEC_ERROR_TIMEOUT, .timestamp_ms = 42U};
    rmec_error_record_t snapshot = {.timestamp_ms = 10U};
    CHECK(rmec_error_init(&manager) == RMEC_OK);
    CHECK(rmec_error_record(&manager, &record) == RMEC_OK);
    mock_ipsr = 177U;
    CHECK(rmec_error_init(&manager) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(rmec_error_record(&manager, &record) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(rmec_error_read(&manager, &snapshot) == RMEC_ERROR_NOT_SUPPORTED &&
          snapshot.timestamp_ms == 10U);
    CHECK(rmec_error_clear(&manager) == RMEC_ERROR_NOT_SUPPORTED && mock_primask == 0U);
    mock_ipsr = 0U;
    mock_primask = 1U;
    CHECK(rmec_error_read(&manager, &snapshot) == RMEC_OK && snapshot.timestamp_ms == 42U);
    CHECK(mock_primask == 1U);
    mock_primask = 0U;
}

#ifdef RMEC_DMMC02_RTOS
static bool timer_clock_enabled, irq_enabled;
static uint32_t irq_priority, pending_clears;

void HAL_IncTick(void)
{
    ++hal_now;
}

void HAL_NVIC_DisableIRQ(int irq)
{
    CHECK(irq == TIM23_IRQn);
    irq_enabled = false;
}

void HAL_NVIC_EnableIRQ(int irq)
{
    CHECK(irq == TIM23_IRQn && timer_clock_enabled);
    irq_enabled = true;
}

void HAL_NVIC_ClearPendingIRQ(int irq)
{
    CHECK(irq == TIM23_IRQn);
    ++pending_clears;
}

void HAL_NVIC_SetPriority(int irq, uint32_t priority, uint32_t subpriority)
{
    CHECK(irq == TIM23_IRQn && !irq_enabled && subpriority == 0U);
    irq_priority = priority;
}

uint32_t HAL_RCC_GetPCLK1Freq(void)
{
    return 64000000U;
}

uint32_t HAL_RCC_GetHCLKFreq(void)
{
    return 64000000U;
}

void mock_tim23_enable_clock(void)
{
    timer_clock_enabled = true;
}

static void test_timebases(void)
{
    const uint32_t systick_before = SysTick->CTRL;
    const uint32_t kernel_before = kernel_now;
    hal_now = 0U;
    CHECK(HAL_InitTick(16U) == HAL_ERROR && !timer_clock_enabled);
    CHECK(HAL_InitTick(15U) == HAL_OK);
    CHECK(irq_enabled && irq_priority == 15U && uwTickPrio == 15U && pending_clears == 2U);
    CHECK(TIM23->PSC == 63U && TIM23->ARR == 999U && TIM23->DIER == TIM_DIER_UIE);
    TIM23_IRQHandler();
    CHECK(hal_now == 0U);
    TIM23->SR = TIM_SR_UIF;
    TIM23_IRQHandler();
    CHECK(hal_now == 1U && TIM23->SR == 0U);

    HAL_SuspendTick();
    TIM23->SR = TIM_SR_UIF;
    TIM23_IRQHandler();
    CHECK(hal_now == 1U && TIM23->DIER == 0U && TIM23->SR == TIM_SR_UIF);
    CHECK(HAL_InitTick(15U) == HAL_OK && TIM23->DIER == 0U && hal_now == 1U);
    TIM23->SR = TIM_SR_UIF;
    HAL_ResumeTick();
    TIM23_IRQHandler();
    CHECK(hal_now == 1U && TIM23->SR == 0U && TIM23->DIER == TIM_DIER_UIE);
    TIM23->SR = TIM_SR_UIF;
    TIM23_IRQHandler();
    CHECK(hal_now == 2U && SysTick->CTRL == systick_before && kernel_now == kernel_before);
    HAL_SuspendTick();
    rmec_delay_ms(&source, 1U);
    CHECK(kernel_now == kernel_before + 2U && hal_now == 2U && hal_calls == 0U);
}
#endif

int main(void)
{
    test_delay();
    test_error_context();
#ifdef RMEC_DMMC02_RTOS
    test_timebases();
#endif
    return 0;
}
