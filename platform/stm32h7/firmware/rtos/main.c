#include "dmmc02_rtos.h"

#include <stddef.h>

#if defined(RMEC_WHEELED_ROBOT) || \
    (defined(RMEC_SPI2_DMA_BENCH) && defined(RMEC_SYSTEM_CORE_ISOLATED_BMI088))
#include "stm32h7xx.h"
#endif

#if defined(RMEC_CUSTOM_APPLICATION)
extern const rmec_system_application_t rmec_application;
#elif defined(RMEC_WHEELED_ROBOT)
#include "wheeled/assembly.h"
#ifdef RMEC_BMI088_EXAMPLE
bool rmec_bmi088_example_create_task(void);
#endif

static rmec_status_t create_wheeled_robot_task(void *context)
{
    (void)context;
    /* Continuous UART input must fit the Robot task budget even in Debug. */
    SCB_EnableICache();
#ifdef RMEC_DMMC02_REFEREE_921600
    /* UART bindings and callbacks are read from Flash. RX queues live in DTCM. */
    SCB_EnableDCache();
#endif
#ifdef RMEC_BMI088_EXAMPLE
    if (!rmec_bmi088_example_create_task()) {
        return RMEC_ERROR_INTERNAL;
    }
#endif
    return rmec_wheeled_robot_create_task() ? RMEC_OK : RMEC_ERROR_INTERNAL;
}

static const rmec_system_application_t robot_application = {
    .create_task = create_wheeled_robot_task,
};
#elif defined(RMEC_CAN_BENCH)
#include "assembly.h"
#elif defined(RMEC_TOPIC_BOARD_BENCH)
bool rmec_topic_board_create(void);
#elif defined(RMEC_SYSTEM_CORE_ISOLATED_INFRA)
bool rmec_infra_create_task(void);
#elif defined(RMEC_SYSTEM_CORE_ISOLATED_BMI088)
bool rmec_bmi088_example_create_task(void);
#elif defined(RMEC_SYSTEM_CORE_ISOLATED_UART_V1)
#include "dmmc02_uart_validation.h"
#endif

int main(void)
{
#if defined(RMEC_CUSTOM_APPLICATION)
    dmmc02_rtos_start(&rmec_application, NULL);
#elif defined(RMEC_WHEELED_ROBOT)
    dmmc02_rtos_start(&robot_application, NULL);
#elif defined(RMEC_CAN_BENCH)
    dmmc02_rtos_start(&rmec_can_bench_application, NULL);
#elif defined(RMEC_TOPIC_BOARD_BENCH)
    dmmc02_rtos_start(NULL, rmec_topic_board_create);
#elif defined(RMEC_SYSTEM_CORE_ISOLATED_INFRA)
    dmmc02_rtos_start(NULL, rmec_infra_create_task);
#elif defined(RMEC_SYSTEM_CORE_ISOLATED_BMI088)
#ifdef RMEC_SPI2_DMA_BENCH
    /* Exercise cache maintenance on the dedicated SPI2 DMA buffers. */
    SCB_EnableDCache();
#endif
    dmmc02_rtos_start(NULL, rmec_bmi088_example_create_task);
#elif defined(RMEC_SYSTEM_CORE_ISOLATED_UART_V1)
    dmmc02_rtos_start(NULL, dmmc02_uart_validation_create_task);
#else
    dmmc02_rtos_start(NULL, NULL);
#endif
}
