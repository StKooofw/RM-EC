#include "FreeRTOS.h"
#include "task.h"

#include "rmec_adc.h"
#include "rmec_filter.h"
#include "rmec_system.h"

enum { STACK_WORDS = 256U, INPUT_CAPACITY = 3U, ROUNDS = 32U, SAMPLE_PERIOD_MS = 25U };
static StaticTask_t task_storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t task_stack[STACK_WORDS];

volatile struct {
    uint32_t done, start_status, rounds, inputs;
    struct {
        uint32_t successful, failed, last_status, last_raw;
    } channel[INPUT_CAPACITY];
    rmec_lowpass_t filtered[INPUT_CAPACITY];
} rmec_starter_adc_observation = {.start_status = RMEC_ERROR_NOT_INITIALIZED};

static void run(void *context)
{
    (void)context;
    const unsigned int inputs = rmec_board_adc.input_count;
    rmec_starter_adc_observation.inputs = inputs;
    const rmec_status_t status = inputs > 0U && inputs <= INPUT_CAPACITY
        ? rmec_board_adc.start() : RMEC_ERROR_NOT_SUPPORTED;
    rmec_starter_adc_observation.start_status = status;
    if (status == RMEC_OK) {
        rmec_lowpass_t filters[INPUT_CAPACITY] = {0};
        TickType_t previous = xTaskGetTickCount();
        for (unsigned int round = 0U; round < ROUNDS; ++round) {
            for (unsigned int input = 0U; input < inputs; ++input) {
                uint16_t raw;
                const rmec_status_t sampled = rmec_board_adc.read(input, &raw);
                rmec_starter_adc_observation.channel[input].last_status = sampled;
                if (sampled == RMEC_OK) {
                    rmec_starter_adc_observation.channel[input].last_raw = raw;
                    (void)rmec_lowpass_step(&filters[input], raw, 0.25f);
                    ++rmec_starter_adc_observation.channel[input].successful;
                } else {
                    filters[input] = (rmec_lowpass_t){0};
                    ++rmec_starter_adc_observation.channel[input].failed;
                }
                rmec_starter_adc_observation.filtered[input] = filters[input];
            }
            rmec_starter_adc_observation.rounds = round + 1U;
            (void)xTaskPeriodicDelay(&previous, pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
        }
    }
    rmec_starter_adc_observation.done = 1U;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000U));
    }
}

static rmec_status_t create_task(void *context)
{
    return xTaskCreateStatic(run, "ADC sampling", STACK_WORDS, context, 1U,
                             task_stack, &task_storage) != NULL ? RMEC_OK : RMEC_ERROR_INTERNAL;
}

const rmec_system_application_t rmec_application = {.create_task = create_task};
