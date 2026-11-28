#include "FreeRTOS.h"
#include "task.h"
#include "rmec_can.h"
#include "stm32f4xx_hal.h"

extern const rmec_can_port_t rmec_bench_can;
static StaticTask_t task;
_Alignas(portBYTE_ALIGNMENT) static StackType_t stack[256];
volatile struct {
    uint32_t mode, gpio_before, gpio_after, passed, failed, done;
    rmec_status_t start, invalid;
    uint32_t mcr, msr, clock;
} rmec_can_internal_result;

static void run(void *arg)
{
    (void)arg;
    __HAL_RCC_GPIOD_CLK_ENABLE();
    rmec_can_internal_result.gpio_before = GPIOD->MODER & 15U;
    rmec_can_internal_result.start = rmec_bench_can.start(true);
    rmec_can_internal_result.mcr = CAN1->MCR;
    rmec_can_internal_result.msr = CAN1->MSR;
    rmec_can_internal_result.clock = HAL_RCC_GetPCLK1Freq();
    rmec_can_internal_result.mode = CAN1->BTR & (CAN_BTR_SILM | CAN_BTR_LBKM);
    rmec_can_internal_result.gpio_after = GPIOD->MODER & 15U;
    if (rmec_can_internal_result.start == RMEC_OK &&
        rmec_can_internal_result.mode == (CAN_BTR_SILM | CAN_BTR_LBKM) &&
        rmec_can_internal_result.gpio_before == 0U && rmec_can_internal_result.gpio_after == 2U) {
        rmec_can_frame_t invalid = {.id = 0x201, .length = 9};
        rmec_can_internal_result.invalid = rmec_bench_can.send(&invalid);
        for (unsigned int i = 0; i < 128U; ++i) {
            rmec_can_frame_t tx = {.id = 0x201U + i % 8U, .length = i % 9U};
            rmec_can_frame_t rx = {0};
            for (unsigned int j = 0; j < tx.length; ++j) { tx.data[j] = (uint8_t)(i + j * 79U); }
            rmec_status_t status = rmec_bench_can.send(&tx);
            if (status == RMEC_OK) {
                const uint32_t start = HAL_GetTick();
                do { status = rmec_bench_can.receive(&rx); }
                while (status == RMEC_ERROR_BUSY && HAL_GetTick() - start < 10U);
            }
            bool equal = status == RMEC_OK && rx.id == tx.id && rx.length == tx.length;
            for (unsigned int j = 0; j < tx.length; ++j) { equal &= rx.data[j] == tx.data[j]; }
            if (equal) { ++rmec_can_internal_result.passed; }
            else { ++rmec_can_internal_result.failed; }
        }
        rmec_bench_can.cancel_tx();
    }
    rmec_can_internal_result.done = 1U;
    for (;;) { vTaskDelay(pdMS_TO_TICKS(1000)); }
}

bool rmec_can_internal_create(void)
{
    return xTaskCreateStatic(run, "CAN internal", 256, NULL, 1, stack, &task) != NULL;
}
