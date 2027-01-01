#include "FreeRTOS.h"
#include "task.h"
#include "rmec_can.h"
#include "rmec_dji_motor.h"
#include "stm32f4xx_hal.h"

#ifdef RMEC_CAN_MOTOR_DROP
#include "rmec_services.h"
#include "rmec_motor_dji.h"
#include "board_c_io.h"
#endif

extern const rmec_can_port_t rmec_bench_can;
static StaticTask_t task;
static StackType_t stack[256];
volatile struct {
    uint32_t elapsed_ms, frames, malformed, read_errors, other, max_gap_ms, last_ms, done;
    uint32_t esr, fifo_overrun;
    rmec_status_t start;
    rmec_can_frame_t last_frame;
    rmec_dji_feedback_t last_feedback;
} rmec_can_capture;

#ifdef RMEC_CAN_MOTOR_DROP
static rmec_motor_t motor;
static rmec_motor_service_t service = {.configured = 1U};
static rmec_event_log_t events;
volatile struct {
    uint32_t stage, last_feed, offline, resumed, online, dropped, moving;
    uint32_t disarmed, origin_invalid, reenabled, origin_reset, gpio, uart, pwm, pads;
} rmec_drop_result;

static void io_probe(void)
{
    const rmec_gpio_config_t key = {.direction = RMEC_GPIO_INPUT, .pull = RMEC_GPIO_PULL_UP};
    bool high = false;
    if (rmec_gpio_init(&board_c_user_key, &key) == RMEC_OK) {
        if (rmec_gpio_read(&board_c_user_key, &high) == RMEC_OK) {
            rmec_drop_result.gpio = high ? 2U : 1U;
        }
        (void)rmec_gpio_deinit(&board_c_user_key);
    }
    /* Acquire UART and PWM but leave TX data empty and PWM disabled. */
    const rmec_uart_config_t uart = {.baud_rate = 115200, .data_bits = 8, .stop_bits = 1, .tx_enabled = true};
    const rmec_status_t init = rmec_uart_init(&board_c_console_tx, &uart);
    if (init == RMEC_OK) { rmec_drop_result.uart = USART6->BRR; }
    if (init == RMEC_OK || init == RMEC_ERROR_HARDWARE) {
        (void)rmec_uart_deinit(&board_c_console_tx);
    }
    const rmec_pwm_config_t pwm = {.frequency_hz = 1000, .duty_permyriad = 1000};
    rmec_pwm_rate_t rate;
    if (rmec_pwm_init(&board_c_blue_led_pwm, &pwm, &rate) == RMEC_OK) {
        if (TIM5->CCER == 0U && !(GPIOH->ODR & GPIO_PIN_10)) {
            rmec_drop_result.pwm = TIM5->ARR;
        }
        (void)rmec_pwm_deinit(&board_c_blue_led_pwm);
    }
    rmec_drop_result.pads = RCC->APB1ENR & RCC_APB1ENR_TIM5EN;
    rmec_drop_result.pads |= RCC->APB2ENR & RCC_APB2ENR_USART6EN;
}

static void poll(uint32_t now)
{
    rmec_motor_poll(&service, now, 20, false, &events);
    rmec_motor_check_feedback(&motor, now, false);
    if (rmec_drop_result.stage == 2U && !motor.online && service.watchdogs[0].state == RMEC_LINK_OFFLINE) {
        rmec_drop_result.offline = now;
        rmec_drop_result.disarmed = !motor.enabled;
        rmec_drop_result.origin_invalid = !motor.position_valid;
        rmec_drop_result.stage = 3U;
    }
}

static void deliver(const rmec_can_frame_t *frame, rmec_dji_feedback_t feedback, uint32_t now)
{
    if (feedback.rpm != 0) { ++rmec_drop_result.moving; }
    if (rmec_drop_result.moving || rmec_drop_result.stage >= 4U) { return; }
    if (rmec_drop_result.stage >= 2U && now - rmec_drop_result.last_feed < 60U) {
        ++rmec_drop_result.dropped;
        return;
    }
    if (!rmec_motor_receive(&service, frame, now, &events)) { return; }
    (void)rmec_motor_feedback(&motor, feedback.angle, feedback.rpm, now);
    if (rmec_drop_result.stage == 3U) {
        rmec_drop_result.resumed = now;
        if (motor.online && service.watchdogs[0].state == RMEC_LINK_ONLINE) { rmec_drop_result.online = now; }
        int16_t output;
        rmec_drop_result.disarmed &= !motor.enabled &&
            rmec_motor_command(&motor, RMEC_MOTOR_EFFORT, 1, 0, 1, &output) == RMEC_ERROR_NOT_INITIALIZED;
        rmec_drop_result.origin_invalid &= !motor.position_valid;
        rmec_drop_result.reenabled = rmec_motor_enable(&motor, true) == RMEC_OK;
        rmec_drop_result.origin_reset = rmec_motor_zero_position(&motor) == RMEC_OK && motor.position_valid;
        (void)rmec_motor_enable(&motor, false);
        rmec_drop_result.stage = 4U;
    } else if (rmec_can_capture.frames >= 250U) {
        if (rmec_motor_enable(&motor, true) == RMEC_OK && rmec_motor_zero_position(&motor) == RMEC_OK) {
            rmec_drop_result.last_feed = now;
            rmec_drop_result.stage = 2U;
        }
    }
}
#endif

static void capture(void *argument)
{
    (void)argument;
#ifdef RMEC_CAN_MOTOR_DROP
    io_probe();
    if (rmec_motor_init(&motor, rmec_motor_dji_capabilities(false, RMEC_DJI_C620),
                        (rmec_pid_t){0}, 20U, 5U) != RMEC_OK) { return; }
#endif
    rmec_can_capture.start = rmec_bench_can.start(false);
    const uint32_t start = HAL_GetTick();
    if (rmec_can_capture.start == RMEC_OK) {
        while (HAL_GetTick() - start < 5000U) {
#ifdef RMEC_CAN_MOTOR_DROP
            poll(HAL_GetTick());
#endif
            if ((CAN1->RF0R & CAN_RF0R_FOVR0) != 0U) {
                ++rmec_can_capture.fifo_overrun;
                CAN1->RF0R = CAN_RF0R_FOVR0;
            }
            for (unsigned int i = 0; i < 16U; ++i) {
                rmec_can_frame_t frame = {0};
                const rmec_status_t status = rmec_bench_can.receive(&frame);
                if (status == RMEC_ERROR_BUSY) { break; }
                if (status != RMEC_OK) { ++rmec_can_capture.read_errors; break; }
                if (frame.id != 0x201U) { ++rmec_can_capture.other; continue; }
                rmec_can_capture.last_frame = frame;
                rmec_dji_feedback_t feedback;
                if (!rmec_dji_feedback(&frame, 1, &feedback)) { ++rmec_can_capture.malformed; continue; }
                const uint32_t now = HAL_GetTick();
                const uint32_t gap = now - rmec_can_capture.last_ms;
                if (rmec_can_capture.frames && gap > rmec_can_capture.max_gap_ms) { rmec_can_capture.max_gap_ms = gap; }
                rmec_can_capture.last_ms = now;
                rmec_can_capture.last_feedback = feedback;
                ++rmec_can_capture.frames;
#ifdef RMEC_CAN_MOTOR_DROP
                deliver(&frame, feedback, now);
#endif
            }
            vTaskDelay(1);
        }
        rmec_can_capture.esr = CAN1->ESR;
    }
    rmec_can_capture.elapsed_ms = HAL_GetTick() - start;
    rmec_can_capture.done = 1;
    for (;;) { vTaskDelay(pdMS_TO_TICKS(1000)); }
}

bool rmec_can_internal_create(void)
{
    return xTaskCreateStatic(capture, "CAN receive", 256, NULL, 1, stack, &task) != NULL;
}
