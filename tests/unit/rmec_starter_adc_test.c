#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>

#include "../../robots/starter/adc_sampling.c"

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); exit(1); } } while (0)

static jmp_buf finished;
static unsigned int round_index, reads;
static void (*worker)(void *);

static rmec_status_t start(void) { return RMEC_OK; }

static rmec_status_t sample(unsigned int input, uint16_t *raw)
{
    CHECK(input == reads++ % 3U);
    if (input == 0U && round_index == 2U) { return RMEC_ERROR_TIMEOUT; }
    if (input == 2U && round_index == 0U) { return RMEC_ERROR_HARDWARE; }
    *raw = input == 0U ? (round_index == 0U ? 100U : round_index == 1U ? 140U : 900U)
                       : input == 1U ? (round_index == 0U ? 200U : 264U) : 700U;
    return RMEC_OK;
}

const rmec_adc_port_t rmec_board_adc = {start, sample, 12U, 3U};

TaskHandle_t xTaskCreateStatic(void (*entry)(void *), const char *name,
                              configSTACK_DEPTH_TYPE words, void *arg, UBaseType_t priority,
                              StackType_t *stack, StaticTask_t *storage)
{
    CHECK(entry && name && words == STACK_WORDS && !arg && priority == 1U && stack && storage);
    worker = entry;
    return storage;
}

TickType_t xTaskGetTickCount(void) { return 0U; }

TickType_t xTaskPeriodicDelay(TickType_t *release, TickType_t period)
{
    CHECK(period == 25U && *release == round_index * period);
    const volatile rmec_lowpass_t *f = rmec_starter_adc_observation.filtered;
    CHECK(f[1].ready);
    CHECK(f[2].ready == (round_index != 0U));
    if (round_index != 0U) { CHECK(f[2].value == 700.0f); }
    if (round_index == 0U) { CHECK(f[0].ready && f[0].value == 100.0f); }
    if (round_index == 1U) { CHECK(f[0].value == 110.0f && f[1].value == 216.0f); }
    if (round_index == 2U) {
        CHECK(!f[0].ready && f[1].value == 228.0f);
        CHECK(rmec_starter_adc_observation.channel[0].last_raw == 140U);
        CHECK(rmec_starter_adc_observation.channel[0].last_status == RMEC_ERROR_TIMEOUT);
    }
    if (round_index >= 3U) { CHECK(f[0].ready && f[0].value == 900.0f); }
    ++round_index;
    *release += period;
    return 0U;
}

void vTaskDelay(TickType_t ticks)
{
    CHECK(ticks == 1000U);
    longjmp(finished, 1);
}

int main(void)
{
    CHECK(rmec_application.create_task(NULL) == RMEC_OK && worker);
    if (setjmp(finished) == 0) { worker(NULL); return 1; }
    CHECK(rmec_starter_adc_observation.done && round_index == 32U && reads == 96U);
    CHECK(rmec_starter_adc_observation.channel[0].successful == 31U);
    CHECK(rmec_starter_adc_observation.channel[1].failed == 0U);
    CHECK(rmec_starter_adc_observation.channel[2].failed == 1U);
    return 0;
}
