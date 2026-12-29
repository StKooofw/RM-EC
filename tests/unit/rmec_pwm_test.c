#include "rmec_pwm_backend.h"
#include "stm32h7_pwm_timing.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(EXIT_FAILURE); \
} } while (0)

typedef struct {
    unsigned int timer, enable_changes;
    bool claimed, enabled, fail, fail_release;
    stm32h7_pwm_timing_t timing;
    uint16_t compare;
} mock_t;

static bool task_context = true;

static bool foreground(void)
{
    return task_context;
}

static rmec_status_t configure(void *binding, const rmec_pwm_config_t *config,
                               bool acquire, rmec_pwm_rate_t *achieved)
{
    mock_t *mock = binding;
    if (mock->timer != 12U) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    if (acquire && mock->claimed) {
        return RMEC_ERROR_BUSY;
    }
    stm32h7_pwm_timing_t timing;
    if (config->frequency_hz < 500U || config->frequency_hz > 5000U ||
        !stm32h7_pwm_timing(64000000U, config->frequency_hz, &timing)) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    mock->claimed = true;
    mock->enabled = false;
    if (mock->fail) {
        return RMEC_ERROR_HARDWARE;
    }
    mock->timing = timing;
    mock->compare = stm32h7_pwm_compare(timing.period_counts, config->duty_permyriad);
    *achieved = (rmec_pwm_rate_t){64000000U, (uint64_t)(timing.prescaler + 1U) * timing.period_counts};
    return RMEC_OK;
}

static rmec_status_t duty(void *binding, uint16_t value)
{
    mock_t *mock = binding;
    mock->compare = stm32h7_pwm_compare(mock->timing.period_counts, value);
    return RMEC_OK;
}

static rmec_status_t output(void *binding, bool enabled)
{
    mock_t *mock = binding;
    ++mock->enable_changes;
    mock->enabled = enabled && !mock->fail;
    return mock->fail ? RMEC_ERROR_HARDWARE : RMEC_OK;
}

static rmec_status_t release(void *binding)
{
    mock_t *mock = binding;
    mock->enabled = false;
    mock->claimed = mock->fail_release;
    return mock->fail_release ? RMEC_ERROR_HARDWARE : RMEC_OK;
}

static bool healthy(void *binding, bool enabled)
{
    return ((mock_t *)binding)->enabled == enabled;
}

static const rmec_pwm_backend_t backend = {foreground, configure, duty, output, release, healthy};
static const rmec_pwm_config_t initial = {5000U, 5000U};

static void lifecycle(void)
{
    mock_t mock = {.timer = 12U};
    rmec_pwm_t pwm = {.backend = &backend, .binding = &mock};
    rmec_pwm_rate_t rate;
    rmec_pwm_backend_t legacy = backend;
    legacy.healthy = NULL;
    rmec_pwm_t unsupported = {.backend = &legacy, .binding = &mock};
    CHECK(rmec_pwm_init(&unsupported, &initial, &rate) == RMEC_ERROR_NOT_SUPPORTED && !mock.claimed);
    CHECK(rmec_pwm_set_enabled(&pwm, false) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_pwm_set_duty(&pwm, 100U) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_pwm_configure(&pwm, &initial, &rate) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_pwm_deinit(&pwm) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_pwm_init(&pwm, &initial, &rate) == RMEC_OK);
    CHECK(mock.claimed && !mock.enabled && mock.compare == 6400U);
    CHECK(rate.numerator_hz == 64000000U && rate.denominator == 12800U);
    CHECK(rmec_pwm_init(&pwm, &initial, &rate) == RMEC_ERROR_BUSY);
    CHECK(rmec_pwm_set_enabled(&pwm, true) == RMEC_OK);
    CHECK(rmec_pwm_set_enabled(&pwm, true) == RMEC_OK && mock.enable_changes == 1U);
    CHECK(rmec_pwm_configure(&pwm, &initial, &rate) == RMEC_ERROR_BUSY);
    CHECK(rmec_pwm_set_duty(&pwm, 0U) == RMEC_OK && mock.compare == 0U);
    CHECK(rmec_pwm_set_duty(&pwm, 10000U) == RMEC_OK && mock.compare == 12800U);
    CHECK(rmec_pwm_set_duty(&pwm, 10001U) == RMEC_ERROR_INVALID_PARAM && mock.compare == 12800U);
    CHECK(rmec_pwm_set_enabled(&pwm, false) == RMEC_OK && !mock.enabled);
    CHECK(rmec_pwm_set_enabled(&pwm, false) == RMEC_OK && mock.enable_changes == 3U);
    CHECK(rmec_pwm_deinit(&pwm) == RMEC_OK && !mock.claimed);
    CHECK(rmec_pwm_deinit(&pwm) == RMEC_ERROR_NOT_INITIALIZED);
    CHECK(rmec_pwm_init(&pwm, &initial, &rate) == RMEC_OK);
    CHECK(rmec_pwm_deinit(&pwm) == RMEC_OK);
}

static void limits(void)
{
    mock_t mock = {.timer = 12U};
    rmec_pwm_t pwm = {.backend = &backend, .binding = &mock};
    rmec_pwm_rate_t rate = {1U, 1U};
    CHECK(rmec_pwm_init(NULL, &initial, &rate) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_pwm_init(&pwm, NULL, &rate) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_pwm_init(&pwm, &initial, NULL) == RMEC_ERROR_INVALID_PARAM);
    const rmec_pwm_config_t zero = {0U, 0U}, invalid_duty = {5000U, 10001U};
    CHECK(rmec_pwm_init(&pwm, &zero, &rate) == RMEC_ERROR_INVALID_PARAM);
    CHECK(rmec_pwm_init(&pwm, &invalid_duty, &rate) == RMEC_ERROR_INVALID_PARAM);
    const rmec_pwm_config_t below = {499U, 0U}, above = {5001U, 0U};
    CHECK(rmec_pwm_init(&pwm, &below, &rate) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(rmec_pwm_init(&pwm, &above, &rate) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(!mock.claimed && rate.denominator == 1U);
    const rmec_pwm_config_t low = {500U, 2500U};
    CHECK(rmec_pwm_init(&pwm, &low, &rate) == RMEC_OK);
    CHECK(mock.timing.prescaler == 1U && mock.timing.period_counts == 64000U &&
          mock.compare == 16000U && rate.denominator == 128000U);
    CHECK(rmec_pwm_configure(&pwm, &above, &rate) == RMEC_ERROR_NOT_SUPPORTED);
    CHECK(mock.timing.period_counts == 64000U && mock.compare == 16000U && rate.denominator == 128000U);
    const rmec_pwm_config_t rounded = {3300U, 2000U};
    CHECK(rmec_pwm_configure(&pwm, &rounded, &rate) == RMEC_OK);
    CHECK(mock.timing.period_counts == 19394U && mock.compare == 3879U && rate.denominator == 19394U);
    CHECK(rmec_pwm_set_duty(&pwm, 3000U) == RMEC_OK && mock.compare == 5818U);
    CHECK(rmec_pwm_configure(&pwm, &initial, &rate) == RMEC_OK &&
          mock.compare == 6400U && rate.denominator == 12800U);
}

static void timing(void)
{
    stm32h7_pwm_timing_t result;
    CHECK(!stm32h7_pwm_timing(0U, 1U, &result));
    CHECK(!stm32h7_pwm_timing(64000000U, 0U, &result));
    CHECK(!stm32h7_pwm_timing(64000000U, 32000001U, &result));
    CHECK(!stm32h7_pwm_timing(64000000U, 30000000U, &result));
    CHECK(stm32h7_pwm_timing(64000000U, 32000000U, &result) && result.period_counts == 2U);
    CHECK(stm32h7_pwm_timing(65535U, 1U, &result) && result.period_counts == 65535U);
    CHECK(stm32h7_pwm_compare(result.period_counts, 10000U) == 65535U);
    CHECK(stm32h7_pwm_timing(65536U, 1U, &result) &&
          result.period_counts == 32768U && result.prescaler == 1U);
    CHECK(stm32h7_pwm_timing(240000000U, 5000U, &result) &&
          result.period_counts == 48000U && result.prescaler == 0U);
    CHECK(stm32h7_pwm_timer_hz(64000000U, 64000000U, 0U, false) == 64000000U);
    CHECK(stm32h7_pwm_timer_hz(64000000U, 32000000U, 4U, false) == 64000000U);
    CHECK(stm32h7_pwm_timer_hz(64000000U, 16000000U, 5U, false) == 32000000U);
    CHECK(stm32h7_pwm_timer_hz(64000000U, 16000000U, 5U, true) == 64000000U);
    CHECK(stm32h7_pwm_timer_hz(64000000U, 8000000U, 6U, true) == 32000000U);
}

static void recovery(void)
{
    mock_t mock = {.timer = 12U, .claimed = true};
    rmec_pwm_t pwm = {.backend = &backend, .binding = &mock};
    rmec_pwm_rate_t rate = {12U, 9U};
    CHECK(rmec_pwm_init(&pwm, &initial, &rate) == RMEC_ERROR_BUSY);
    CHECK(mock.claimed && rate.denominator == 9U);
    mock.claimed = false;
    const unsigned int reserved[] = {5U, 23U, 0U};
    for (unsigned int i = 0U; i < sizeof reserved / sizeof reserved[0]; ++i) {
        mock.timer = reserved[i];
        CHECK(rmec_pwm_init(&pwm, &initial, &rate) == RMEC_ERROR_NOT_SUPPORTED && !mock.claimed);
    }
    mock.timer = 12U;
    task_context = false;
    CHECK(rmec_pwm_init(&pwm, &initial, &rate) == RMEC_ERROR_NOT_SUPPORTED && !mock.claimed);
    task_context = true;
    mock.fail = true;
    CHECK(rmec_pwm_init(&pwm, &initial, &rate) == RMEC_ERROR_HARDWARE && !mock.enabled);
    CHECK(rmec_pwm_set_enabled(&pwm, true) == RMEC_ERROR_HARDWARE && rate.denominator == 9U);
    mock.fail_release = true;
    CHECK(rmec_pwm_deinit(&pwm) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_pwm_init(&pwm, &initial, &rate) == RMEC_ERROR_BUSY);
    CHECK(mock.claimed && !mock.enabled && rate.denominator == 9U);
    mock.fail_release = false;
    CHECK(rmec_pwm_deinit(&pwm) == RMEC_OK && !mock.claimed);
    mock.fail = false;
    CHECK(rmec_pwm_init(&pwm, &initial, &rate) == RMEC_OK);
    mock.fail = true;
    CHECK(rmec_pwm_configure(&pwm, &initial, &rate) == RMEC_ERROR_HARDWARE && !mock.enabled);
    CHECK(rmec_pwm_set_duty(&pwm, 1000U) == RMEC_ERROR_HARDWARE);
    CHECK(rmec_pwm_deinit(&pwm) == RMEC_OK);
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    if (strcmp(argv[1], "lifecycle") == 0) {
        lifecycle();
    } else if (strcmp(argv[1], "limits") == 0) {
        limits();
    } else if (strcmp(argv[1], "timing") == 0) {
        timing();
    } else {
        CHECK(strcmp(argv[1], "recovery") == 0);
        recovery();
    }
    return 0;
}
