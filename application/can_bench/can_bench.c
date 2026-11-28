#include "FreeRTOS.h"
#include "task.h"
#include "bench_control.h"
#include "rmec_time.h"
#ifdef RMEC_CHASSIS_EXAMPLE
#include "rmec_chassis.h"
#ifdef RMEC_WHEELED_ROBOT
#include "robot_serial.h"
#include "referee.h"
static rmec_referee_t referee;
volatile float rmec_chassis_power_scale;
#endif
/* Debugger writes bytes while paused, then sets pending to 1. */
volatile struct { uint8_t bytes[RMEC_REMOTE_PACKET]; uint32_t pending; } rmec_remote_input;
static rmec_chassis_t chassis;
volatile rmec_chassis_t rmec_chassis_diag;
#endif

#ifdef RMEC_CAN_BENCH_BOARD_C
extern const rmec_time_source_t board_c_platform_time;
#define BENCH_TIME board_c_platform_time
#else
#include "dmmc02_platform.h"
#define BENCH_TIME dmmc02_platform_time
#endif

extern const rmec_can_port_t rmec_bench_can;
volatile struct {
    uint32_t armed;
    int16_t target_rpm[4];
    uint32_t received, tx_queued, tx_busy, errors, stops;
    rmec_status_t start_status;
    rmec_dji_bank_t feedback;
} rmec_can_bench_diag;

static StaticTask_t storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t stack[384];
static rmec_motor_pid_t pids[4];
static rmec_dji_bank_t feedback;

static void run(void *argument)
{
    (void)argument;
#ifdef RMEC_CAN_BENCH_ACTIVE
    const bool silent = false;
#else
    const bool silent = true;
#endif
#ifdef RMEC_WHEELED_ROBOT
    rmec_robot_serial_start();
#endif
    rmec_can_bench_diag.start_status = rmec_bench_can.start(silent);
    for (unsigned int i = 0; i < RMEC_BENCH_MOTORS; ++i) {
        pids[i].kp = 2.0f;
        pids[i].ki = 1.0f;
    }
    uint32_t previous = rmec_time_now_ms(&BENCH_TIME);
    bool sent_nonzero = false;
    rmec_can_rx_t rx = {0};
    while (rmec_can_bench_diag.start_status == RMEC_OK) {
        const uint32_t now = rmec_time_now_ms(&BENCH_TIME);
        const uint32_t elapsed = now - previous;
        previous = now;
        rmec_dji_update(&feedback, now, RMEC_BENCH_TIMEOUT_MS, elapsed >= RMEC_BENCH_TIMEOUT_MS);
        unsigned int timed_out = 0U;
        for (unsigned int i = 0; i < RMEC_BENCH_MOTORS; ++i) {
            if (feedback.slots[i].state == RMEC_DJI_TIMED_OUT) {
                timed_out |= 1U << i;
            }
        }
        unsigned int accepted;
        const rmec_status_t rx_status = rmec_bench_read_can(&feedback, &rmec_bench_can, &rx, now, &accepted);
        const bool rx_error = rx_status != RMEC_OK;
        rmec_can_bench_diag.received += accepted;
        if (rx_error && rx_status != RMEC_ERROR_NOT_INITIALIZED) {
            ++rmec_can_bench_diag.errors;
        }
        rmec_dji_update(&feedback, now, RMEC_BENCH_TIMEOUT_MS, rx_error);
        rmec_can_bench_diag.feedback = feedback;
        bool armed = !silent && rmec_can_bench_diag.armed == 1U;
        int16_t targets[4];
#ifdef RMEC_CHASSIS_EXAMPLE
        (void)rmec_chassis_targets(&chassis, now, targets);
        const bool remote_lost = chassis.links[0] == RMEC_LOST;
#ifdef RMEC_WHEELED_ROBOT
        uint8_t dbus[18], byte;
        uint32_t stamp;
        if (rmec_robot_dbus_read(dbus, &stamp) && now - stamp < RMEC_REMOTE_TIMEOUT_MS) {
            (void)rmec_chassis_ingest_dbus(&chassis, dbus, stamp);
        }
        for (unsigned int i = 0; i < 128U; ++i) {
            bool stream_gap;
            const bool ready = rmec_robot_referee_read(&byte, &stamp, &stream_gap);
            if (stream_gap) { referee.used = 0; }
            if (!ready) { break; }
            rmec_referee_feed(&referee, byte, stamp);
        }
#else
        if (rmec_remote_input.pending == 1U) {
            uint8_t packet[RMEC_REMOTE_PACKET];
            for (unsigned int i = 0; i < sizeof packet; ++i) { packet[i] = rmec_remote_input.bytes[i]; }
            rmec_remote_input.pending = 0U;
            (void)rmec_chassis_ingest(&chassis, packet, sizeof packet, now);
        }
#endif
        armed = rmec_chassis_targets(&chassis, now, targets) && armed && !remote_lost;
#ifdef RMEC_WHEELED_ROBOT
        const float power_scale = rmec_referee_scale(&referee, now);
        rmec_chassis_power_scale = power_scale;
        armed = armed && power_scale > 0.0f;
#endif
#endif
        for (unsigned int i = 0; i < RMEC_BENCH_MOTORS; ++i) {
#ifndef RMEC_CHASSIS_EXAMPLE
            targets[i] = rmec_can_bench_diag.target_rpm[i];
#else
            rmec_can_bench_diag.target_rpm[i] = targets[i];
            const rmec_dji_state_t state = feedback.slots[i].state;
            if ((timed_out & (1U << i)) != 0U) {
                rmec_chassis_link(&chassis, (uint8_t)(i + 1U), RMEC_LOST, now);
            }
            rmec_chassis_link(&chassis, (uint8_t)(i + 1U), state == RMEC_DJI_ONLINE ? RMEC_ONLINE :
                              state == RMEC_DJI_TIMED_OUT ? RMEC_LOST : RMEC_WAITING, now);
            if (state != RMEC_DJI_ONLINE || (timed_out & (1U << i)) != 0U) { armed = false; }
#endif
            if (targets[i] != 0 && ((timed_out & (1U << i)) != 0U ||
                feedback.slots[i].state != RMEC_DJI_ONLINE ||
                targets[i] < -RMEC_BENCH_MAX_RPM || targets[i] > RMEC_BENCH_MAX_RPM)) {
                armed = false;
            }
        }
#ifdef RMEC_CHASSIS_EXAMPLE
        rmec_chassis_diag = chassis;
#endif
        rmec_can_frame_t command = rmec_bench_step(pids, &feedback, targets, elapsed, armed && !rx_error);
#ifdef RMEC_WHEELED_ROBOT
        for (unsigned int i = 0; i < 8U; i += 2U) {
            const int32_t raw = ((int32_t)command.data[i] << 8) | command.data[i + 1U];
            const uint16_t limited = (uint16_t)(int16_t)((raw < 32768 ? raw : raw - 65536) * power_scale);
            command.data[i] = (uint8_t)(limited >> 8);
            command.data[i + 1U] = (uint8_t)limited;
        }
#endif
        if (!silent && (!armed || rx_error)) {
            rmec_can_bench_diag.armed = 0;
            if (sent_nonzero) {
                rmec_bench_can.cancel_tx();
                ++rmec_can_bench_diag.stops;
            }
            sent_nonzero = false;
        }
        if (!silent) {
            const rmec_status_t status = rmec_bench_can.send(&command);
            if (status == RMEC_OK) {
                ++rmec_can_bench_diag.tx_queued;
                for (unsigned int i = 0; i < 8U; ++i) {
                    sent_nonzero |= command.data[i] != 0U;
                }
            } else if (status == RMEC_ERROR_BUSY) {
                ++rmec_can_bench_diag.tx_busy;
            } else {
                ++rmec_can_bench_diag.errors;
                rmec_can_bench_diag.armed = 0;
                rmec_bench_can.cancel_tx();
            }
        }
        rmec_delay_ms(&BENCH_TIME, 2U);
    }
    for (;;) { vTaskDelay(pdMS_TO_TICKS(1000)); }
}

bool rmec_can_bench_create_task(void)
{
    return xTaskCreateStatic(run, "CAN bench", 384U, NULL, 1U, stack, &storage) != NULL;
}
