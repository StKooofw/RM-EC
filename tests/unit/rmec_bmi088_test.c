#include "rmec_bmi088_port.h"

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Run the production task and observe its private diagnostic snapshot. */
#define RMEC_SPI2_DMA_BENCH
#include "../../application/bmi088_example/bmi088_example.c"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static uint8_t registers[2][128];
static bool selected[2];
static uint32_t ticks;
static unsigned int reads[2], writes[2];
static rmec_status_t failure;
static bool fail_gyro_payload;
static bool ignore_config;
static unsigned int gyro_polls, gyro_ready_after;
static bool advance_clock;
static unsigned int bus_starts, bus_stops;
static rmec_status_t bus_status, stop_status;
static unsigned int transfer_calls, transfers_before_release_retry;
static bool task_retries, task_fatal, task_runtime, task_busy, task_idle;
static bool task_deadline_error;
static unsigned int sampling_cycles;
static uint32_t before_restart_ms;
static unsigned int task_waits;
static jmp_buf task_finished;
static void (*task_entry)(void *);
static void *task_argument;

static rmec_status_t start_bus(void) { ++bus_starts; return bus_status; }
static unsigned int bus_preparations;
static rmec_status_t prepare_bus(void)
{
    ++bus_preparations;
    return RMEC_OK;
}
static rmec_status_t stop_bus(void)
{
    CHECK(!selected[0] && !selected[1]);
    if (task_runtime && bus_stops == 1U) {
        CHECK(transfer_calls == transfers_before_release_retry);
    }
    ++bus_stops;
    return stop_status;
}

static void accel(bool active) { CHECK(!active || !selected[1]); selected[0] = active; }
static void gyro(bool active) { CHECK(!active || !selected[0]); selected[1] = active; }
static void check_runtime_sample(void)
{
    const bool valid = rmec_bmi088_example_output.valid;
    const uint32_t sequence = rmec_bmi088_example_output.sample.sequence;
    if (sampling_cycles == 0U) {
        CHECK(rmec_bmi088_capture.sample.sequence == 0U);
        rmec_bmi088_capture_request = 1U;
    } else if (sampling_cycles == 1U || sampling_cycles == 2U) {
        CHECK(rmec_bmi088_capture_request == 0U && !rmec_bmi088_capture.valid);
        CHECK(rmec_bmi088_capture.status == RMEC_ERROR_TIMEOUT);
        CHECK(rmec_bmi088_capture.sample.sequence == 1U);
    }
    if (sampling_cycles == 0U || sampling_cycles == 2U) {
        CHECK(valid && sequence == (sampling_cycles == 0U ? 1U : 2U));
        CHECK(bus_starts == 1U && bus_stops == 0U);
        if (sampling_cycles == 2U) {
            before_restart_ms = rmec_bmi088_example_output.sample.completed_ms;
            CHECK(rmec_bmi088_window.max_gap_ms == 40U);
        }
        failure = RMEC_ERROR_TIMEOUT;
    } else if (sampling_cycles == 1U) {
        CHECK(!valid && sequence == 1U && bus_stops == 0U);
        failure = RMEC_OK;
    } else if (task_waits != 0U) {
        CHECK(task_waits == 2U && bus_stops == 2U && bus_starts == 2U);
        CHECK(rmec_bmi088_window.success == 3U);
        CHECK(rmec_bmi088_example_output.sample.completed_ms < before_restart_ms);
        CHECK(rmec_bmi088_window.max_gap_ms ==
              rmec_bmi088_example_output.sample.completed_ms - before_restart_ms);
        CHECK(valid && sequence == 3U && rmec_bmi088_example_output.sample.accel_m_s2[0] < 0.0f);
        CHECK(rmec_bmi088_example_output.release_attempts == 2U &&
              rmec_bmi088_example_output.last_release_status == RMEC_OK);
        longjmp(task_finished, 1);
    } else {
        CHECK(!valid && sequence == 2U && bus_stops == 0U);
        if (task_busy && sampling_cycles == 3U) {
            failure = RMEC_OK;
            registers[0][3] = 0U;
        }
        if (task_deadline_error && sampling_cycles == 7U) {
            failure = RMEC_ERROR_HARDWARE;
        }
        CHECK(sampling_cycles <= (task_busy ? 7U : 4U));
    }
    ++sampling_cycles;
}

static void delay(uint32_t ms)
{
    ticks += ms;
    if (task_runtime && ms == 20U) { check_runtime_sample(); }
    if (task_idle && ms == 20U) {
        CHECK(bus_starts == 1U && bus_stops == 0U);
        const rmec_imu_state_t state = rmec_bmi088_example_output.sample.state;
        if (sampling_cycles == 0U) {
            CHECK(state == RMEC_IMU_FRESH && rmec_bmi088_example_output.valid);
            registers[0][3] = 0U;
        } else if (sampling_cycles <= 8U) {
            CHECK(!rmec_bmi088_example_output.valid);
            CHECK(state == (sampling_cycles < 5U ? RMEC_IMU_HELD : RMEC_IMU_STALE));
            if (sampling_cycles == 8U) { registers[0][3] = 0x80U; }
        } else {
            CHECK(state == RMEC_IMU_FRESH && rmec_bmi088_example_output.valid);
            CHECK(rmec_bmi088_example_output.valid_samples == 2U && task_waits == 0U);
            longjmp(task_finished, 1);
        }
        ++sampling_cycles;
    }
    if (task_retries && rmec_bmi088_example_output.valid) {
        CHECK(ms == 20U && bus_starts == 3U && bus_stops == 1U && task_waits == 2U);
        CHECK(rmec_bmi088_example_output.startup_attempts == 3U &&
              rmec_bmi088_example_output.valid_samples == 1U &&
              rmec_bmi088_example_output.sample.state == RMEC_IMU_FRESH &&
              rmec_bmi088_example_output.sample.accel_m_s2[0] > 0.0f);
        CHECK(!selected[0] && !selected[1]);
        longjmp(task_finished, 1);
    }
}
static uint32_t now(void) { return advance_clock ? ticks++ : ticks; }

static rmec_status_t transfer(void *context, const uint8_t *tx, uint8_t *rx,
                              size_t length, uint32_t timeout)
{
    CHECK(context == registers && selected[0] != selected[1] && timeout == 10);
    const unsigned int chip = selected[0] ? 0U : 1U;
    const uint8_t reg = tx[0] & 0x7fU;
    ++transfer_calls;
    if (failure != RMEC_OK) { return failure; }
    if (fail_gyro_payload && chip == 1U && reg == 0x02U && rx != NULL) {
        fail_gyro_payload = false;
        return RMEC_ERROR_TIMEOUT;
    }
    if (rx != NULL) {
        const size_t offset = chip == 0U ? 2U : 1U;
        CHECK((tx[0] & 0x80U) && length > offset && reg + length - offset <= 128);
        memset(rx, 0x55, offset);
        memcpy(rx + offset, &registers[chip][reg], length - offset);
        if (chip == 1U && reg == 0x0aU && ++gyro_polls == gyro_ready_after) {
            rx[offset] = 0x80U;
        }
        ++reads[chip];
    } else {
        CHECK(tx[0] == reg && length == 2);
        if (!ignore_config || chip != 0U || reg != 0x40U) { registers[chip][reg] = tx[1]; }
        ++writes[chip];
    }
    return RMEC_OK;
}

static const rmec_time_source_t time = {.delay_ms = delay, .now_ms = now};
const rmec_bmi088_port_t rmec_board_bmi088 = {
    .sensor = {registers, transfer, accel, gyro, &time},
    .start_bus = start_bus, .stop_bus = stop_bus, .mount = {{1, 2, 3}},
};

static BaseType_t scheduler = taskSCHEDULER_NOT_STARTED;
static unsigned create_calls;
BaseType_t xTaskGetSchedulerState(void) { return scheduler; }

TaskHandle_t xTaskCreateStatic(void (*entry)(void *), const char *name,
                               configSTACK_DEPTH_TYPE words, void *arg,
                               UBaseType_t priority, StackType_t *stack_words,
                               StaticTask_t *storage_ptr)
{
    CHECK(strcmp(name, "BMI088") == 0 && words == 320U && priority == 1U);
    CHECK(arg == &rmec_board_bmi088 && stack_words != NULL && storage_ptr != NULL);
    if (++create_calls == 1U) { return NULL; }
    task_entry = entry;
    task_argument = arg;
    return storage_ptr;
}

void vTaskDelay(TickType_t interval)
{
    CHECK(!rmec_bmi088_example_output.valid);
    CHECK(!selected[0] && !selected[1]);
    ++task_waits;
    if (task_runtime) {
        CHECK(rmec_bmi088_example_output.valid_samples == 2U);
        CHECK(!rmec_bmi088_example_output.sample.has_sample &&
              rmec_bmi088_example_output.sample.accel_m_s2[0] == 0.0f);
        CHECK(interval == pdMS_TO_TICKS(100U) && bus_starts == 1U && task_waits <= 2U);
        CHECK(sampling_cycles == (task_busy ? 8U : 5U));
        if (task_deadline_error) {
            CHECK(rmec_bmi088_example_output.status == RMEC_ERROR_HARDWARE);
        }
        if (task_waits == 1U) {
            CHECK(bus_stops == 0U);
            stop_status = RMEC_ERROR_BUSY;
        } else {
            CHECK(bus_stops == 1U && rmec_bmi088_example_output.last_release_status == RMEC_ERROR_BUSY);
            transfers_before_release_retry = transfer_calls;
            stop_status = failure = RMEC_OK;
            registers[0][3] = 0x80U;
            registers[0][0x12] = 0x00U;
            registers[0][0x13] = 0xffU;
        }
    } else if (task_fatal) {
        CHECK(rmec_bmi088_example_output.valid_samples == 0U);
        CHECK(interval == pdMS_TO_TICKS(1000U) && bus_starts == 1U && bus_stops == 1U);
        CHECK(rmec_bmi088_example_output.status == RMEC_ERROR_NOT_SUPPORTED);
        CHECK(rmec_bmi088_example_output.startup_attempts == 1U);
        if (task_waits == 2U) { longjmp(task_finished, 1); }
    } else {
        CHECK(rmec_bmi088_example_output.valid_samples == 0U);
        CHECK(task_retries && interval == pdMS_TO_TICKS(100U));
        CHECK(bus_starts == task_waits && rmec_bmi088_example_output.startup_attempts == task_waits);
        CHECK(task_waits <= 2U && bus_stops == task_waits - 1U);
        CHECK(rmec_bmi088_example_output.status == (task_waits == 1U ? RMEC_ERROR_BUSY : RMEC_ERROR_TIMEOUT));
        bus_status = RMEC_OK;
        failure = task_waits == 1U ? RMEC_ERROR_TIMEOUT : RMEC_OK;
    }
    ticks += interval;
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    rmec_bmi088_binding_t binding = { registers, transfer, accel, gyro, &time };
    rmec_bmi088_t sensor = {0};
    rmec_bmi088_sample_t sample = {0};
    registers[0][0] = 0x1e;
    registers[1][0] = 0x0f;
    CHECK(rmec_bmi088_read(&sensor, &sample) == RMEC_ERROR_NOT_INITIALIZED);
    task_retries = strcmp(argv[1], "task-retry") == 0;
    task_fatal = strcmp(argv[1], "task-unsupported") == 0;
    task_deadline_error = strcmp(argv[1], "task-runtime-deadline-error") == 0;
    task_busy = task_deadline_error || strcmp(argv[1], "task-runtime-busy") == 0;
    task_runtime = task_busy || strcmp(argv[1], "task-runtime") == 0;
    task_idle = strcmp(argv[1], "task-data-pending") == 0;
    if (task_retries || task_fatal || task_runtime || task_idle) {
        ticks = UINT32_MAX - (task_runtime ? 300U : 55U);
        registers[0][3] = registers[1][0x0a] = 0x80U;
        registers[0][0x12] = 0x10U;
        if (task_fatal) { registers[1][0] = 0xffU; }
        if (task_retries) { bus_status = RMEC_ERROR_BUSY; }
        scheduler = taskSCHEDULER_RUNNING;
        CHECK(!rmec_bmi088_example_create_task() && create_calls == 0U);
        scheduler = taskSCHEDULER_SUSPENDED;
        CHECK(!rmec_bmi088_example_create_task() && create_calls == 0U);
        scheduler = taskSCHEDULER_NOT_STARTED;
        CHECK(!rmec_bmi088_example_create_task() && create_calls == 1U);
        CHECK(rmec_bmi088_example_create_task() && task_entry != NULL);
        CHECK(!rmec_bmi088_example_create_task() && create_calls == 2U);
        scheduler = taskSCHEDULER_RUNNING;
        if (setjmp(task_finished) == 0) { task_entry(task_argument); }
        CHECK(task_waits == (task_idle ? 0U : 2U));
        return 0;
    }
    if (strcmp(argv[1], "errors") == 0) {
        binding.select_gyro = accel;
        CHECK(rmec_bmi088_init(&sensor, &binding) == RMEC_ERROR_INVALID_PARAM);
        binding.select_gyro = gyro;
        registers[1][0] = 0xff;
        CHECK(rmec_bmi088_init(&sensor, &binding) == RMEC_ERROR_NOT_SUPPORTED);
        CHECK(!selected[0] && !selected[1] && !sensor.ready);
        CHECK(rmec_bmi088_deinit(&sensor) == RMEC_OK);
        registers[1][0] = 0x0f;
        ignore_config = true;
        registers[0][0x40] = 0;
        CHECK(rmec_bmi088_init(&sensor, &binding) == RMEC_ERROR_HARDWARE);
        failure = RMEC_ERROR_TIMEOUT;
        CHECK(rmec_bmi088_deinit(&sensor) == RMEC_ERROR_TIMEOUT);
        CHECK(!selected[0] && !selected[1] && !sensor.ready);
        failure = RMEC_OK;
        CHECK(rmec_bmi088_deinit(&sensor) == RMEC_OK);
        ignore_config = false;
    }
    CHECK(rmec_bmi088_init(&sensor, &binding) == RMEC_OK);
    CHECK(registers[0][0x7D] == 4 && registers[0][0x40] == 0xab);
    CHECK(registers[1][0x10] == 0x82 && registers[1][0x15] == 0x80);
    CHECK(reads[0] >= 7 && reads[1] >= 5 && writes[0] >= 5 && writes[1] >= 5 && ticks >= 200);
    CHECK(rmec_bmi088_init(&sensor, &binding) == RMEC_ERROR_BUSY);
    if (strcmp(argv[1], "sample") == 0) {
        sample.accel_raw[0] = 77;
        CHECK(rmec_bmi088_read(&sensor, &sample) == RMEC_ERROR_BUSY && sample.accel_raw[0] == 77);
        registers[0][3] = 0x80;
        advance_clock = true;
        ticks = UINT32_MAX - 1U;
        CHECK(rmec_bmi088_read(&sensor, &sample) == RMEC_ERROR_BUSY && gyro_polls == 3);
        advance_clock = false;
        gyro_polls = 0;
        CHECK(rmec_bmi088_read(&sensor, &sample) == RMEC_ERROR_BUSY && gyro_polls == 256);
        gyro_polls = 0;
        gyro_ready_after = 3;
        const uint8_t data[] = {0, 0x80, 0xff, 0x7f, 0xff, 0xff};
        memcpy(&registers[0][0x12], data, sizeof data);
        memcpy(&registers[1][2], data, sizeof data);
        CHECK(rmec_bmi088_read(&sensor, &sample) == RMEC_OK && gyro_polls == 3);
        CHECK(sample.accel_raw[0] == -32768 && sample.accel_raw[1] == 32767 && sample.gyro_raw[2] == -1);
        CHECK(sample.accel_m_s2[0] < -29.41f && sample.accel_m_s2[0] > -29.43f);
        CHECK(sample.gyro_rad_s[1] > 34.90f && sample.gyro_rad_s[1] < 34.92f);
        failure = RMEC_ERROR_HARDWARE;
        CHECK(rmec_bmi088_read(&sensor, &sample) == failure && sample.accel_raw[0] == -32768);
        failure = RMEC_ERROR_TIMEOUT;
        CHECK(rmec_bmi088_read(&sensor, &sample) == failure && !selected[0] && !selected[1]);
        failure = RMEC_OK;
        registers[1][0x0a] = 0x80;
        registers[0][0x12] = 0x01;
        registers[0][0x13] = 0;
        registers[1][0x02] = 0x02;
        registers[1][0x03] = 0;
        uint8_t previous[sizeof sample];
        memcpy(previous, &sample, sizeof previous);
        fail_gyro_payload = true;
        CHECK(rmec_bmi088_read(&sensor, &sample) == RMEC_ERROR_TIMEOUT);
        CHECK(!fail_gyro_payload && !selected[0] && !selected[1]);
        CHECK(memcmp(&sample, previous, sizeof previous) == 0);
        CHECK(rmec_bmi088_read(&sensor, &sample) == RMEC_OK);
        CHECK(!selected[0] && !selected[1] && sample.accel_raw[0] == 1 && sample.gyro_raw[0] == 2);
    }
    CHECK(rmec_bmi088_deinit(&sensor) == RMEC_OK && !selected[0] && !selected[1]);
    CHECK(registers[0][0x7d] == 0 && registers[1][0x11] == 0x80);
    CHECK(rmec_bmi088_deinit(&sensor) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_bmi088_init(&sensor, &binding) == RMEC_OK);
    if (strcmp(argv[1], "errors") == 0) {
        CHECK(rmec_bmi088_deinit(&sensor) == RMEC_OK);
        const rmec_bmi088_port_t port = {.sensor = binding, .start_bus = start_bus, .stop_bus = stop_bus,
                                        .mount = {.axis = {-1, -2, 3}}};
        rmec_bmi088_device_t device = {0};
        rmec_imu_sample_t output = {0};
        const rmec_time_source_t no_delay = {.now_ms = now};
        const rmec_bmi088_binding_t invalid_bindings[] = {
            {.context = registers, .select_accel = accel, .select_gyro = gyro, .time = &time},
            {registers, transfer, NULL, gyro, &time},
            {registers, transfer, accel, NULL, &time},
            {registers, transfer, accel, accel, &time},
            {registers, transfer, accel, gyro, &no_delay},
        };
        const unsigned int before_invalid = transfer_calls;
        for (size_t i = 0; i < sizeof invalid_bindings / sizeof invalid_bindings[0]; ++i) {
            rmec_bmi088_port_t invalid = port;
            invalid.sensor = invalid_bindings[i];
            invalid.prepare_bus = prepare_bus;
            CHECK(rmec_bmi088_device_start(&device, &invalid) == RMEC_ERROR_INVALID_PARAM);
            CHECK(bus_starts == 0U && bus_preparations == 0U && bus_stops == 0U);
            CHECK(transfer_calls == before_invalid && device.port == NULL &&
                  device.sensor.binding == NULL && !device.sensor.ready);
        }
        bus_status = RMEC_ERROR_BUSY;
        CHECK(rmec_bmi088_device_start(&device, &port) == RMEC_ERROR_BUSY && bus_stops == 0);
        bus_status = RMEC_OK;
        failure = RMEC_ERROR_TIMEOUT;
        CHECK(rmec_bmi088_device_start(&device, &port) == RMEC_ERROR_TIMEOUT && bus_stops == 1);
        failure = RMEC_OK;
        CHECK(rmec_bmi088_device_start(&device, &port) == RMEC_OK && bus_starts == 3);
        CHECK(rmec_bmi088_device_start(&device, &port) == RMEC_ERROR_BUSY && bus_starts == 3);
        registers[0][3] = registers[1][0x0a] = 0x80;
        registers[0][0x12] = 0x01;
        CHECK(rmec_bmi088_device_sample(&device, &output, 100) == RMEC_OK);
        CHECK(output.state == RMEC_IMU_FRESH && output.completed_ms == ticks && output.accel_m_s2[0] < 0);
        CHECK(rmec_bmi088_device_stop(&device) == RMEC_OK && bus_stops == 2);
        CHECK(rmec_bmi088_device_sample(&device, &output, 100) == RMEC_ERROR_NOT_INITIALIZED);

        failure = RMEC_ERROR_TIMEOUT;
        stop_status = RMEC_ERROR_BUSY;
        CHECK(rmec_bmi088_device_start(&device, &port) == RMEC_ERROR_TIMEOUT);
        CHECK(device.port == &port && bus_starts == 4U && bus_stops == 3U);
        const unsigned int before_release = transfer_calls;
        CHECK(rmec_bmi088_device_sample(&device, &output, 100) == RMEC_ERROR_NOT_INITIALIZED);
        CHECK(rmec_bmi088_device_start(&device, &port) == RMEC_ERROR_BUSY);
        CHECK(transfer_calls == before_release && bus_starts == 4U);
        stop_status = RMEC_OK;
        CHECK(rmec_bmi088_device_stop(&device) == RMEC_OK && device.port == NULL);
        CHECK(transfer_calls == before_release && bus_stops == 4U);
    }
    return 0;
}
