#include "bmi088_validation.h"
#include "dmmc02_platform.h"
#include "dmmc02_spi.h"
#include "FreeRTOS.h"
#include "task.h"

static StaticTask_t task_storage;
static StackType_t stack[320];

static void run(void *argument)
{
    (void)argument;
    const rmec_bmi088_binding_t binding = {
        .context = &dmmc02_spi2, .transfer = bmi088_validation_transfer,
        .select_accel = dmmc02_spi2_select_acc, .select_gyro = dmmc02_spi2_select_gyro,
        .time = &dmmc02_platform_time,
    };
    bmi088_validation_run(&dmmc02_spi2, &binding, dmmc02_spi2_prepare_selects);
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

bool dmmc02_bmi088_create_task(void)
{
    return xTaskCreateStatic(run, "BMI088", 320U, NULL, 2U, stack, &task_storage) != NULL;
}
