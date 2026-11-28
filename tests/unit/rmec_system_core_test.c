#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "rmec_system.h"

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                        \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static uint32_t tick_ms;
static unsigned int delay_calls;
static unsigned int now_calls;
static rmec_system_t *active_system;
static rmec_system_state_t platform_state;
static rmec_system_state_t board_state;
static rmec_status_t platform_result;
static rmec_status_t board_result;
static unsigned int platform_calls;
static unsigned int board_calls;

static uint32_t mock_now(void)
{
    ++now_calls;
    return tick_ms;
}

static void mock_delay(uint32_t duration_ms)
{
    ++delay_calls;
    tick_ms += duration_ms;
}

static rmec_status_t mock_platform_init(void)
{
    ++platform_calls;
    platform_state = rmec_system_get_state(active_system);
    return platform_result;
}

static rmec_status_t mock_board_init(void)
{
    ++board_calls;
    board_state = rmec_system_get_state(active_system);
    return board_result;
}

static bool mock_key_high(void)
{
    return true;
}

static const rmec_time_source_t time_source = {mock_now, mock_delay};
static const rmec_board_info_t board_info = {.name = "TEST", .revision = "UNKNOWN"};
static const rmec_board_t board = {&board_info, mock_board_init, mock_key_high};
static const rmec_system_config_t config = {mock_platform_init, &board, &time_source};

static int test_status(void)
{
    const rmec_status_t codes[] = {RMEC_OK,
                                   RMEC_ERROR,
                                   RMEC_ERROR_INVALID_PARAM,
                                   RMEC_ERROR_NOT_INITIALIZED,
                                   RMEC_ERROR_TIMEOUT,
                                   RMEC_ERROR_BUSY,
                                   RMEC_ERROR_NOT_SUPPORTED,
                                   RMEC_ERROR_HARDWARE,
                                   RMEC_ERROR_INTERNAL};
    for (unsigned int i = 0; i < sizeof(codes) / sizeof(codes[0]); ++i) {
        CHECK((unsigned int)codes[i] == i);
    }
    CHECK(rmec_board_init(NULL) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_system_start(NULL) == RMEC_ERROR_INVALID_PARAM);
    return 0;
}

static int test_error(void)
{
    rmec_error_manager_t manager;
    rmec_error_record_t readback = {.timestamp_ms = 42U};
    CHECK(rmec_error_init(&manager) == RMEC_OK);
    CHECK(rmec_error_read(&manager, &readback) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(readback.timestamp_ms == 42U);
    rmec_error_record_t record = {RMEC_ERROR_HARDWARE, RMEC_MODULE_BOARD, RMEC_SEVERITY_INFO, 100U,
                                  true};
    for (unsigned int severity = RMEC_SEVERITY_INFO; severity <= RMEC_SEVERITY_FATAL; ++severity) {
        record.severity = (rmec_error_severity_t)severity;
        ++record.timestamp_ms;
        CHECK(rmec_error_record(&manager, &record) == RMEC_OK);
        CHECK(rmec_error_read(&manager, &readback) == RMEC_OK);
        CHECK(readback.code == record.code && readback.module == record.module);
        CHECK(readback.severity == record.severity);
        CHECK(readback.timestamp_ms == record.timestamp_ms && readback.timestamp_valid);
    }
    CHECK(rmec_error_clear(&manager) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(rmec_error_read(&manager, &readback) == RMEC_OK);
    CHECK(readback.severity == RMEC_SEVERITY_FATAL);
    record.severity = RMEC_SEVERITY_WARNING;
    CHECK(rmec_error_record(&manager, &record) == RMEC_OK);
    CHECK(rmec_error_clear(&manager) == RMEC_OK);
    CHECK(rmec_error_read(&manager, &readback) == RMEC_ERROR_NOT_INITIALIZED);
    record.code = RMEC_OK;
    CHECK(rmec_error_record(&manager, &record) == RMEC_ERROR_INVALID_PARAM);
    return 0;
}

static int test_lifecycle(void)
{
    rmec_system_t system = {0};
    active_system = &system;
    CHECK(rmec_system_get_state(&system) == RMEC_SYSTEM_RESET);
    CHECK(!rmec_system_is_ready(&system));
    CHECK(rmec_system_start(&system) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_system_init(&system, &config) == RMEC_OK);
    CHECK(platform_state == RMEC_SYSTEM_INITIALIZING);
    CHECK(board_state == RMEC_SYSTEM_PLATFORM_READY);
    CHECK(rmec_system_get_state(&system) == RMEC_SYSTEM_READY);
    CHECK(rmec_system_is_ready(&system));
    CHECK(rmec_system_init(&system, &config) == RMEC_ERROR_BUSY);
    CHECK(platform_calls == 1U && board_calls == 1U);
    CHECK(rmec_system_start(&system) == RMEC_OK);
    CHECK(rmec_system_get_state(&system) == RMEC_SYSTEM_RUNNING);
    CHECK(rmec_system_is_ready(&system));
    CHECK(rmec_system_start(&system) == RMEC_ERROR_BUSY);
    return 0;
}

static int test_lifecycle_failure(void)
{
    rmec_system_t invalid = {0};
    CHECK(rmec_system_init(&invalid, NULL) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_system_get_state(&invalid) == RMEC_SYSTEM_ERROR);
    rmec_error_record_t record;
    CHECK(rmec_error_read(&invalid.errors, &record) == RMEC_OK);
    CHECK(record.module == RMEC_MODULE_SYSTEM && !record.timestamp_valid);

    rmec_system_t system = {0};
    active_system = &system;
    platform_result = RMEC_ERROR_HARDWARE;
    CHECK(rmec_system_init(&system, &config) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_system_get_state(&system) == RMEC_SYSTEM_ERROR);
    CHECK(!rmec_system_is_ready(&system));
    CHECK(rmec_system_start(&system) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_system_init(&system, &config) == RMEC_ERROR_BUSY);
    CHECK(platform_calls == 1U && board_calls == 0U && now_calls == 0U);
    CHECK(rmec_error_read(&system.errors, &record) == RMEC_OK);
    CHECK(record.code == RMEC_ERROR_HARDWARE && record.module == RMEC_MODULE_PLATFORM);
    CHECK(record.severity == RMEC_SEVERITY_FATAL && !record.timestamp_valid);

    rmec_system_t board_failure = {0};
    active_system = &board_failure;
    platform_result = RMEC_OK;
    board_result = RMEC_ERROR_TIMEOUT;
    tick_ms = 7U;
    CHECK(rmec_system_init(&board_failure, &config) == RMEC_ERROR_TIMEOUT);
    CHECK(rmec_system_get_state(&board_failure) == RMEC_SYSTEM_ERROR);
    CHECK(rmec_error_read(&board_failure.errors, &record) == RMEC_OK);
    CHECK(record.code == RMEC_ERROR_TIMEOUT && record.module == RMEC_MODULE_BOARD);
    CHECK(record.severity == RMEC_SEVERITY_FATAL && record.timestamp_valid);
    CHECK(record.timestamp_ms == 7U && now_calls == 1U);
    return 0;
}

static int test_timebase(void)
{
    tick_ms = 1000U;
    uint32_t start = rmec_time_now_ms(&time_source);
    CHECK(start == 1000U);
    ++tick_ms;
    CHECK(rmec_time_now_ms(&time_source) == 1001U);
    CHECK(rmec_time_elapsed_ms(&time_source, start) == 1U);
    rmec_delay_ms(&time_source, 20U);
    CHECK(rmec_time_elapsed_ms(&time_source, start) == 21U);
    CHECK(delay_calls == 1U);
    rmec_delay_ms(&time_source, 0U);
    rmec_delay_ms(NULL, 0U);
    CHECK(delay_calls == 1U && rmec_time_now_ms(&time_source) == 1021U);

    tick_ms = UINT32_MAX - 2U;
    start = rmec_time_now_ms(&time_source);
    rmec_delay_ms(&time_source, 7U);
    CHECK(rmec_time_now_ms(&time_source) == 4U);
    CHECK(rmec_time_elapsed_ms(&time_source, start) == 7U);
    return 0;
}

static int test_board(void)
{
    bool key = false;
    rmec_system_t system = {0};
    active_system = &system;
    CHECK(rmec_board_init(&board) == RMEC_OK);
    CHECK(rmec_board_get_info(&board) == &board_info);
    CHECK(strcmp(rmec_board_get_info(&board)->revision, "UNKNOWN") == 0);
    CHECK(rmec_board_read_user_key(&board, &key) == RMEC_OK && key);
    const rmec_board_t no_key = {&board_info, mock_board_init, NULL};
    CHECK(rmec_board_read_user_key(&no_key, &key) == RMEC_ERROR_NOT_SUPPORTED && key);
    CHECK(rmec_board_read_user_key(&board, NULL) == RMEC_ERROR_INVALID_PARAM);
    return 0;
}

int main(int argc, char **argv)
{
    const struct {
        const char *name;
        int (*run)(void);
    } tests[] = {{"status", test_status},       {"error", test_error},
                 {"lifecycle", test_lifecycle}, {"lifecycle_failure", test_lifecycle_failure},
                 {"timebase", test_timebase},   {"board", test_board}};
    if (argc == 2) {
        for (unsigned int i = 0; i < sizeof(tests) / sizeof(tests[0]); ++i) {
            if (strcmp(argv[1], tests[i].name) == 0) {
                return tests[i].run();
            }
        }
    }
    return 1;
}
