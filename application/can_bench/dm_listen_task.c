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
    for (;;) {
        rmec_dm_listen_step(&rmec_dm_listen_output, &rmec_bench_can, rmec_time_now_ms(&BENCH_TIME));
        rmec_delay_ms(&BENCH_TIME, 2U);
    }
}

bool rmec_can_bench_create_task(void)
{
    TaskHandle_t task =
        xTaskCreateStatic(listen, "DM CAN listen", 256U, NULL, 1U, stack, &storage);
    if (task == NULL) {
        return false;
    }

    static const rmec_dm_config_t config = {
        .command_id = RMEC_DM_COMMAND_ID, .feedback_id = RMEC_DM_FEEDBACK_ID,
        .position_max_rad = RMEC_DM_POSITION_MAX, .velocity_max_rad_s = RMEC_DM_VELOCITY_MAX,
        .torque_max_nm = RMEC_DM_TORQUE_MAX, .feedback_timeout_ms = RMEC_DM_TIMEOUT_MS,
    };
    const uint32_t start_ms = rmec_time_now_ms(&BENCH_TIME);
    if (rmec_dm_listen_start(&rmec_dm_listen_output, &rmec_bench_can, &config, start_ms) !=
        RMEC_OK) {
        /* Application creation runs before the scheduler starts, so this task cannot
         * run before the listener has passed its synchronous startup checks. */
        return false;
    }
    return true;
}
