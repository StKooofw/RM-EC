#include "FreeRTOS.h"
#include "task.h"

#include "rmec_application_tasks.h"
#include "rmec_can_instance.h"
#include "rmec_motor_dji.h"
#include "rmec_system.h"

#if defined(STM32F407xx)
#include "board_c_can.h"
static const rmec_can_binding_t *const can1 = &rmec_board_c_can1_binding;
#elif defined(STM32H723xx)
#include "dmmc02_can.h"
static const rmec_can_binding_t *const can1 = &rmec_dmmc02_can1_binding;
#else
#error "Provide an application CAN binding for this board"
#endif

enum { STACK_WORDS = 512U, ROUNDS = 3U, TIMEOUT_MS = 50U, STALE_WAIT_MS = 55U };
rmec_task_registry_t rmec_motor_example_tasks;
static StaticTask_t task_storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t task_stack[STACK_WORDS];
static rmec_can_instance_t instance;

static rmec_motor_t motor;

volatile struct {
    uint32_t feedback_count, blocked_count, timeout_count;
    int32_t effort[ROUNDS];
    uint32_t age_ms[ROUNDS];
    rmec_status_t init_status, exercise_status, stop_status, release_status;
    bool done;
    int32_t position_effort[ROUNDS];
} rmec_motor_example = {
    .init_status = RMEC_ERROR_NOT_INITIALIZED,
    .exercise_status = RMEC_ERROR_NOT_INITIALIZED,
    .stop_status = RMEC_ERROR_NOT_INITIALIZED,
    .release_status = RMEC_ERROR_NOT_INITIALIZED,
};

static uint32_t now_ms(void)
{
    return xTaskGetTickCount() * portTICK_PERIOD_MS;
}

/* Only synthetic feedback enters internal loopback. Effort stays in RAM. */
static rmec_status_t feedback_round(unsigned int round)
{
    const rmec_can_frame_t frame = {
        .id = 0x201U, .length = 8U, .data = {0, (uint8_t)round, 0, (uint8_t)(12U + round)},
    };
    rmec_can_ticket_t ticket;
    rmec_can_tx_result_t tx;
    rmec_can_rx_result_t rx;
    rmec_dji_feedback_t feedback;
    const uint32_t sampled = now_ms();
    rmec_status_t status = rmec_can_instance_submit(&instance, &frame, sampled, 30U, &ticket);
    if (status != RMEC_OK) { return status; }
    status = rmec_can_instance_service(&instance, now_ms());
    if (status != RMEC_OK) { return status; }
    vTaskDelay(pdMS_TO_TICKS(3U));
    status = rmec_can_instance_service(&instance, now_ms());
    if (status != RMEC_OK) { return status; }
    status = rmec_can_instance_take_tx(&instance, &tx);
    if (status != RMEC_OK) { return status; }
    if (tx.ticket.request != ticket.request || tx.ticket.generation != ticket.generation ||
        tx.outcome != RMEC_CAN_TX_SENT || tx.link_ack) {
        return RMEC_ERROR_INTERNAL;
    }
    status = rmec_can_instance_receive(&instance, &rx);
    if (status != RMEC_OK) { return status; }
    if (!rmec_dji_feedback(&rx.frame, 1U, &feedback) || feedback.angle != round ||
        feedback.rpm != (int)(12U + round)) {
        return RMEC_ERROR_INTERNAL;
    }
    /* Loopback owns the sample clock. Dequeue must not renew an old frame. */
    if (now_ms() - sampled >= motor.timeout_ms) { return RMEC_ERROR_TIMEOUT; }
    status = rmec_motor_feedback(&motor, feedback.angle, feedback.rpm, sampled);
    if (status != RMEC_OK) { return status; }
    ++rmec_motor_example.feedback_count;

    int16_t effort = 0;
    if (rmec_motor_command(&motor, RMEC_MOTOR_SPEED, 30, 0.003f, 1000, &effort) !=
            RMEC_ERROR_NOT_INITIALIZED || effort != 0) {
        return RMEC_ERROR_INTERNAL;
    }
    ++rmec_motor_example.blocked_count;
    rmec_motor_check_feedback(&motor, now_ms(), false);
    if (!motor.online) { return RMEC_ERROR_TIMEOUT; }
    status = rmec_motor_enable(&motor, true);
    if (status != RMEC_OK) { return status; }
    status = rmec_motor_command(&motor, RMEC_MOTOR_SPEED, 30, 0.003f, 1000, &effort);
    if (status != RMEC_OK) { return status; }
    rmec_motor_example.effort[round] = effort;

    /* A new sample after timeout must not restore the old origin. */
    if (motor.position_zeroed) { return RMEC_ERROR_INTERNAL; }
    status = rmec_motor_zero_position(&motor);
    if (status != RMEC_OK) { return status; }
    static const int64_t target_counts[ROUNDS] = {12, -12, 0};
    rmec_motor_check_feedback(&motor, now_ms(), false);
    if (!motor.online) { return RMEC_ERROR_TIMEOUT; }
    status = rmec_motor_command_position(&motor, target_counts[round], 0.003f, 1000, &effort);
    if (status != RMEC_OK) { return status; }
    rmec_motor_example.position_effort[round] = effort;

    vTaskDelay(pdMS_TO_TICKS(STALE_WAIT_MS));
    const uint32_t check = now_ms();
    rmec_motor_check_feedback(&motor, check, false);
    rmec_motor_example.age_ms[round] = check - sampled;
    if (motor.online || motor.enabled || motor.position_zeroed || motor.speed_pid.running ||
        rmec_motor_command(&motor, RMEC_MOTOR_SPEED, 30, 0.003f, 1000, &effort) !=
            RMEC_ERROR_NOT_INITIALIZED || effort != 0) {
        return RMEC_ERROR_INTERNAL;
    }
    ++rmec_motor_example.timeout_count;
    return RMEC_OK;
}

static void run(void *context)
{
    (void)context;
    rmec_application_task_begin(&rmec_motor_example_tasks, 0U);
    const rmec_can_config_t config = {
        .mode = RMEC_CAN_INTERNAL_LOOPBACK, .filter_id = 0x201U, .filter_mask = 0x7ffU,
    };
    rmec_motor_example.init_status = rmec_can_instance_init(&instance, can1);
    if (rmec_motor_example.init_status == RMEC_OK) {
        rmec_status_t status = rmec_motor_init(&motor, rmec_motor_dji_capabilities(false, RMEC_DJI_C620),
                                               (rmec_pid_t){.kp = 2.0f}, TIMEOUT_MS, 2U);
        if (status == RMEC_OK) {
            status = rmec_motor_configure_position(&motor, 2.0f, 20.0f, 100.0f);
        }
        if (status == RMEC_OK) {
            status = rmec_can_instance_start(&instance, &config);
            for (unsigned int round = 0; status == RMEC_OK && round < ROUNDS; ++round) {
                status = feedback_round(round);
            }
            (void)rmec_motor_enable(&motor, false);
        }
        rmec_motor_example.exercise_status = status;
        rmec_motor_example.stop_status = rmec_can_instance_stop(&instance);
        if (rmec_motor_example.stop_status == RMEC_OK) {
            /* Stop can leave one terminal ticket if a round failed after submit. */
            rmec_can_tx_result_t terminal;
            (void)rmec_can_instance_take_tx(&instance, &terminal);
            rmec_motor_example.release_status = rmec_can_instance_deinit(&instance);
        }
    }
    rmec_application_task_end(&rmec_motor_example_tasks, 0U);
    rmec_motor_example.done = true;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000U));
    }
}

static rmec_status_t create_task(void *context)
{
    const rmec_application_task_t task = {
        .entry = run, .kind = RMEC_TASK_BACKGROUND,
        .contract = {.name = "Motor loopback", .stack_words = STACK_WORDS, .priority = 1U,
                     .budget_ms = ROUNDS * (TIMEOUT_MS + STALE_WAIT_MS)},
        .stack = task_stack, .storage = &task_storage,
    };
    return rmec_application_tasks_create(&rmec_motor_example_tasks, &task, 1U, context);
}

const rmec_system_application_t rmec_application = {.create_task = create_task};
