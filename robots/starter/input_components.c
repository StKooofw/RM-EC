#include "FreeRTOS.h"
#include "task.h"

#include "rmec_dbus.h"
#include "rmec_pid.h"
#include "rmec_referee.h"
#include "rmec_system.h"

enum { STACK_WORDS = 256U, SAMPLE_PERIOD_MS = 100U, RESULT_LIMIT = 80U };
static StaticTask_t task_storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t task_stack[STACK_WORDS];
static rmec_referee_t referee;
static rmec_pid_t pid = {.kp = 1.0f};

volatile struct {
    uint32_t cycles, dbus_valid, referee_updates, referee_limit_w;
    float limited_result;
} rmec_starter_input_observation;

static void run(void *context)
{
    (void)context;
    /* Fixed protocol fixtures exercise the components without claiming a UART. */
    static const uint8_t remote_frame[18] = {100, 0xa4, 0x34, 0, 1, 0x58};
    static const uint8_t referee_frame[] = {
        0xa5, 13, 0, 1, 0x8d, 1, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 80, 0, 2, 0x75, 0xfa,
    };
    for (;;) {
        const uint32_t now = xTaskGetTickCount();
        rmec_dbus_t remote;
        const bool valid = rmec_dbus_decode(remote_frame, sizeof remote_frame, &remote);
        unsigned int updates = 0U;
        for (size_t i = 0; i < sizeof referee_frame; ++i) {
            updates |= rmec_referee_feed(&referee, referee_frame[i], now);
        }
        rmec_starter_input_observation.dbus_valid = valid;
        rmec_starter_input_observation.referee_updates = updates;
        rmec_starter_input_observation.referee_limit_w = referee.limit_w;
        const bool fresh = valid && (updates & RMEC_REFEREE_STATE) != 0U && referee.enabled;
        const float input = valid ? (float)remote.channel[0] : 0.0f;
        rmec_starter_input_observation.limited_result =
            rmec_pid_step(&pid, input, SAMPLE_PERIOD_MS / 1000.0f, RESULT_LIMIT, fresh);
        ++rmec_starter_input_observation.cycles;
        vTaskDelay(pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
    }
}

static rmec_status_t create_task(void *context)
{
    return xTaskCreateStatic(run, "Input example", STACK_WORDS, context, 1U,
                             task_stack, &task_storage) != NULL ? RMEC_OK : RMEC_ERROR_INTERNAL;
}

const rmec_system_application_t rmec_application = {.create_task = create_task};
