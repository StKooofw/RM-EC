#include "FreeRTOS.h"
#include "task.h"

#include "rmec_dbus.h"
#include "rmec_mecanum.h"
#include "rmec_pid.h"
#include "rmec_referee.h"
#include "rmec_application_tasks.h"
#include "rmec_system.h"

enum { STACK_WORDS = 256U, SAMPLE_PERIOD_MS = 100U, RESULT_LIMIT = 80U };
rmec_task_registry_t rmec_starter_input_tasks;
static StaticTask_t task_storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t task_stack[STACK_WORDS];
static rmec_referee_t referee;
static rmec_pid_t pid = {.kp = 1.0f};

volatile struct {
    uint32_t cycles, dbus_valid, referee_updates, referee_limit_w;
    float limited_result;
    int16_t motor_rpm[4];
} rmec_starter_input_observation;

static void run(void *context)
{
    (void)context;
    /* Fixed protocol fixtures exercise the components without claiming a UART. */
    static const uint8_t remote_frame[18] = {100, 0xa4, 0x34, 0, 1, 0x58};
    static const uint8_t referee_frame[] = {
        0xa5, 13, 0, 1, 0x8d, 1, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 80, 0, 2, 0x75, 0xfa,
    };
    TickType_t release = xTaskGetTickCount();
    for (;;) {
        rmec_application_task_begin(&rmec_starter_input_tasks, 0U);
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
        const float forward_mm_s = rmec_pid_step(&pid, input, SAMPLE_PERIOD_MS / 1000.0f,
                                                 RESULT_LIMIT, fresh);
        rmec_starter_input_observation.limited_result = forward_mm_s;
        const rmec_mecanum_geometry_t geometry = {0.10f, 0.18f, 0.22f, 2.0f};
        int16_t rpm[4];
        (void)rmec_mecanum_inverse(geometry, forward_mm_s * 0.001f, 0.0f, 0.0f, 120, rpm);
        for (unsigned int i = 0; i < 4U; ++i) {
            rmec_starter_input_observation.motor_rpm[i] = rpm[i];
        }
        ++rmec_starter_input_observation.cycles;
        rmec_application_task_end(&rmec_starter_input_tasks, 0U);
        (void)xTaskPeriodicDelay(&release, pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
    }
}

static rmec_status_t create_task(void *context)
{
    const rmec_application_task_t task = {
        .entry = run, .kind = RMEC_TASK_PERIODIC,
        .contract = {.name = "Input example", .stack_words = STACK_WORDS, .priority = 1U,
                     .period_ms = SAMPLE_PERIOD_MS, .budget_ms = SAMPLE_PERIOD_MS},
        .stack = task_stack, .storage = &task_storage,
    };
    return rmec_application_tasks_create(&rmec_starter_input_tasks, &task, 1U, context);
}

const rmec_system_application_t rmec_application = {.create_task = create_task};
