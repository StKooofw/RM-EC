#include "FreeRTOS.h"
#include "task.h"
#include "rmec_isr_diagnostics.h"
#ifdef RMEC_DIAG_F407
#include "stm32f4xx_hal.h"
#define DIAG_UART USART6
#define WATCHDOG IWDG
#define RESET_FLAGS RCC->CSR
#define RESET_CLEAR RCC_CSR_RMVF
#define TX_EMPTY (DIAG_UART->SR & USART_SR_TXE)
#define TX_BYTE(value) (DIAG_UART->DR = (value))
#else
#include "stm32h7xx_hal.h"
#define DIAG_UART USART1
#define WATCHDOG IWDG1
#define RESET_FLAGS RCC->RSR
#define RESET_CLEAR RCC_RSR_RMVF
#define TX_EMPTY (DIAG_UART->ISR & USART_ISR_TXE_TXFNF)
#define TX_BYTE(value) (DIAG_UART->TDR = (value))
#endif

static rmec_isr_diag_t queue;
static rmec_fault_slot_t fault;
static StaticTask_t task;
_Alignas(portBYTE_ALIGNMENT) static StackType_t stack[512];
static char line[110];
static uint32_t pending, offset;
volatile uint32_t rmec_infra_command, rmec_infra_reset_flags, rmec_infra_cycles;
volatile uint32_t rmec_infra_consumed, rmec_infra_dropped, rmec_infra_tx, rmec_infra_recovered;
volatile uint32_t rmec_infra_load_permille;
volatile uint64_t rmec_infra_task_cycles;
volatile uint32_t rmec_infra_max_execution_us, rmec_infra_max_jitter_us, rmec_infra_overruns;
uint64_t rmec_infra_runtime_now(void);

void rmec_infra_tick_irq(void)
{
    if (rmec_infra_command == 1U) {
        const rmec_isr_event_t event = {HAL_GetTick(), 1U, 2U, RMEC_DIAG_WARNING};
        (void)rmec_isr_diag_push(&queue, event);
    }
}

static bool enqueue_line(void *context, const char *bytes, uint32_t length)
{
    (void)context;
    if (pending != offset || length > sizeof line) { return false; }
    for (uint32_t i = 0; i < length; ++i) { line[i] = bytes[i]; }
    pending = length;
    offset = 0;
    return true;
}

static void uart_start(void)
{
#ifdef RMEC_DIAG_F407
    __HAL_RCC_GPIOG_CLK_ENABLE();
    __HAL_RCC_USART6_CLK_ENABLE();
    GPIO_InitTypeDef pin = {.Pin = GPIO_PIN_14, .Mode = GPIO_MODE_AF_PP, .Alternate = GPIO_AF8_USART6};
    HAL_GPIO_Init(GPIOG, &pin);
#else
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART1_CLK_ENABLE();
    GPIO_InitTypeDef pin = {.Pin = GPIO_PIN_9, .Mode = GPIO_MODE_AF_PP, .Alternate = GPIO_AF7_USART1};
    HAL_GPIO_Init(GPIOA, &pin);
#endif
    DIAG_UART->BRR = (HAL_RCC_GetPCLK2Freq() + 57600U) / 115200U;
    DIAG_UART->CR1 = USART_CR1_UE | USART_CR1_TE;
}

static void watchdog_probe(void)
{
    /* Explicit one-shot bench injection. Startup never re-arms it. */
    WATCHDOG->KR = 0xccccU;
    WATCHDOG->KR = 0x5555U;
    WATCHDOG->PR = 4U;
    WATCHDOG->RLR = 250U;
    const uint32_t start = HAL_GetTick();
    while (WATCHDOG->SR != 0U && HAL_GetTick() - start < 20U) { }
    WATCHDOG->KR = 0xaaaaU;
}

static void run(void *argument)
{
    (void)argument;
    uart_start();
    uint64_t idle_before = 0, total_before = 0;
    uint32_t previous = DWT->CYCCNT;
    bool first = true;
    uint32_t reported_drop = 0, reported_timeout = 0, recovery_ms = 0;
    bool recovery_pending = false;
    const uint32_t cycles_per_us = SystemCoreClock / 1000000U;
    for (;;) {
        const uint32_t start = DWT->CYCCNT;
        const uint32_t interval_us = (start - previous) / cycles_per_us;
        previous = start;
        const uint32_t jitter = interval_us > 4000U ? interval_us - 4000U : 4000U - interval_us;
        if (!first && jitter > rmec_infra_max_jitter_us) { rmec_infra_max_jitter_us = jitter; }
        first = false;
        rmec_isr_event_t event;
        for (unsigned int i = 0; i < 2U && rmec_isr_diag_pop(&queue, &event); ++i) {
            ++rmec_infra_consumed;
            if (rmec_fault_report(&fault, event.source, event.code, event.level, event.ms, 1000U)) {
                (void)rmec_fault_write(&fault.record, enqueue_line, NULL);
            }
        }
        if (fault.active && HAL_GetTick() - fault.record.last_ms >= 100U) {
            if (rmec_fault_recover(&fault, HAL_GetTick())) {
                ++rmec_infra_recovered;
                recovery_ms = fault.recovered_ms;
                recovery_pending = true;
            }
        }
        rmec_infra_dropped = atomic_load_explicit(&queue.dropped, memory_order_relaxed);
        const uint32_t now = HAL_GetTick();
        if (recovery_pending && rmec_diag_event_write(RMEC_EVENT_RECOVER, recovery_ms, fault.record.source,
                                                       enqueue_line, NULL)) {
            recovery_pending = false;
        }
        if (rmec_infra_dropped != reported_drop &&
            rmec_diag_event_write(RMEC_EVENT_DROP, now, rmec_infra_dropped, enqueue_line, NULL)) {
            reported_drop = rmec_infra_dropped;
        }
        if (rmec_infra_overruns != reported_timeout &&
            rmec_diag_event_write(RMEC_EVENT_TIMEOUT, now, rmec_infra_overruns, enqueue_line, NULL)) {
            reported_timeout = rmec_infra_overruns;
        }
        for (unsigned int i = 0; i < 8U && offset < pending && TX_EMPTY; ++i) {
            TX_BYTE((uint8_t)line[offset++]);
            ++rmec_infra_tx;
        }
        if (++rmec_infra_cycles % 25U == 0U) {
            taskENTER_CRITICAL();
            const uint64_t total = rmec_infra_runtime_now();
            const uint64_t idle = ulTaskGetRunTimeCounter(xTaskGetIdleTaskHandle());
            rmec_infra_task_cycles = ulTaskGetRunTimeCounter(NULL);
            taskEXIT_CRITICAL();
            const uint64_t window = total - total_before;
            const uint64_t idle_window = idle - idle_before;
            if (window != 0U && idle_window <= window) {
                rmec_infra_load_permille = (uint32_t)((window - idle_window) * 1000U / window);
            }
            total_before = total;
            idle_before = idle;
        }
        if (rmec_infra_command == 2U) {
            rmec_infra_command = 0;
            watchdog_probe();
        }
        /* Bench command 3 adds a bounded one-millisecond CPU workload. */
        if (rmec_infra_command == 3U) {
            const uint32_t load_start = DWT->CYCCNT;
            for (uint32_t i = 0; i < SystemCoreClock / 1000U &&
                 DWT->CYCCNT - load_start < SystemCoreClock / 1000U; ++i) { __NOP(); }
        }
        const uint32_t execution_us = (DWT->CYCCNT - start) / cycles_per_us;
        if (execution_us > rmec_infra_max_execution_us) { rmec_infra_max_execution_us = execution_us; }
        if (execution_us > 800U) { ++rmec_infra_overruns; }
        vTaskDelay(pdMS_TO_TICKS(4));
    }
}

bool rmec_infra_create_task(void)
{
    rmec_infra_reset_flags = RESET_FLAGS;
    RESET_FLAGS |= RESET_CLEAR;
    return xTaskCreateStatic(run, "Diagnostics", 512U, NULL, 1U, stack, &task) != NULL;
}
