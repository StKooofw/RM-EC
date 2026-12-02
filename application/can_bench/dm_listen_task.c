#include "FreeRTOS.h"
#include "task.h"
#include "dm_listen.h"
#include "rmec_time.h"

extern const rmec_can_port_t rmec_bench_can;
#ifdef RMEC_CAN_BENCH_BOARD_C
extern const rmec_time_source_t board_c_platform_time;
#define BENCH_TIME board_c_platform_time
#else
extern const rmec_time_source_t dmmc02_platform_time;
#define BENCH_TIME dmmc02_platform_time
#endif

rmec_dm_listen_t rmec_dm_listen_output = {.start_status = RMEC_ERROR_NOT_INITIALIZED};
static StaticTask_t storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t stack[256];

static void listen(void *context)
{
    (void)context;
    static const rmec_dm_config_t config = {
        .command_id = RMEC_DM_COMMAND_ID, .feedback_id = RMEC_DM_FEEDBACK_ID,
        .position_max_rad = RMEC_DM_POSITION_MAX, .velocity_max_rad_s = RMEC_DM_VELOCITY_MAX,
        .torque_max_nm = RMEC_DM_TORQUE_MAX, .feedback_timeout_ms = RMEC_DM_TIMEOUT_MS,
    };
    /* The HAL tick may be masked until FreeRTOS dispatches the first task. */
    rmec_status_t status = rmec_dm_listen_start(&rmec_dm_listen_output, &rmec_bench_can,
                                               &config, rmec_time_now_ms(&BENCH_TIME));
    /* Only the H7 HSE wait returns TIMEOUT from the current listen bindings,
     * before FDCAN configuration. HAL setup failures may be partial. */
    while (status == RMEC_ERROR_TIMEOUT) {
        rmec_delay_ms(&BENCH_TIME, RMEC_DM_LISTEN_START_RETRY_MS);
        status = rmec_dm_listen_start(&rmec_dm_listen_output, &rmec_bench_can, &config,
                                      rmec_time_now_ms(&BENCH_TIME));
    }
    if (status != RMEC_OK) {
        for (;;) {
            vTaskDelay(portMAX_DELAY);
        }
    }
    for (;;) {
        rmec_dm_listen_step(&rmec_dm_listen_output, &rmec_bench_can, rmec_time_now_ms(&BENCH_TIME));
        rmec_delay_ms(&BENCH_TIME, 2U);
    }
}

bool rmec_can_bench_create_task(void)
{
    return xTaskCreateStatic(listen, "DM CAN listen", 256U, NULL, 1U, stack, &storage) != NULL;
}
