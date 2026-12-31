#include "rmec_application_tasks.h"
#include "rmec_adc.h"
#include "rmec_application_runtime.h"
#include "rmec_system.h"
#include "rmec_topic_rtos.h"

#if defined(STM32F407xx)
#include "board_c_io.h"
static rmec_pwm_t *const output = &board_c_blue_led_pwm;
#elif defined(STM32H723xx)
#include "dmmc02_pwm.h"
static rmec_pwm_t *const output = &dmmc02_buzzer_pwm;
#else
#error "Provide an application PWM binding for this board"
#endif

enum { SUPERVISOR, PRODUCER };
enum { STACK_WORDS = 256U, PERIOD_MS = 25U, FRESH_MS = 125U };
static StaticTask_t producer_tcb, consumer_tcb;
_Alignas(portBYTE_ALIGNMENT) static StackType_t producer_stack[STACK_WORDS];
_Alignas(portBYTE_ALIGNMENT) static StackType_t consumer_stack[STACK_WORDS];
static TaskHandle_t consumer;
rmec_task_registry_t rmec_sensor_guard_tasks;
typedef struct {
    uint32_t sampled_ms;
    uint32_t failures;
    uint16_t raw;
    rmec_status_t status;
} adc_sample_t;

static adc_sample_t sample_storage;
static rmec_topic_t topic = {.storage = &sample_storage, .size = sizeof sample_storage};
static bool fresh;
static bool adc_start_failed;
static bool supervisor_stopped;

static bool sampling_allowed(void)
{
    taskENTER_CRITICAL();
    const bool allowed = !supervisor_stopped;
    taskEXIT_CRITICAL();
    return allowed;
}

static void park(void)
{
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000U));
    }
}

/* These debugger controls are for the board-local example. */
volatile uint32_t rmec_sensor_guard_pause;
volatile uint32_t rmec_sensor_guard_enable;
volatile struct {
    uint32_t adc_start_status, pwm_status, samples, last_raw;
    uint32_t timeouts, recoveries, state, permitted;
    uint32_t adc_read_status, adc_failures, pwm_release_status;
    uint32_t producer_runs, producer_overruns;
} rmec_sensor_guard_observation = {
    .adc_start_status = RMEC_ERROR_NOT_INITIALIZED,
    .pwm_status = RMEC_ERROR_NOT_INITIALIZED,
    .adc_read_status = RMEC_ERROR_NOT_INITIALIZED,
    .pwm_release_status = RMEC_ERROR_NOT_INITIALIZED,
};

static uint32_t now_ms(void)
{
    return (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
}

static rmec_status_t set_inhibit(void *context, bool inhibited,
                                rmec_application_safety_reason_t reason)
{
    (void)reason;
    return rmec_pwm_set_enabled(context, !inhibited);
}

static bool recovery_ready(void *context)
{
    (void)context;
    return fresh;
}

static void publish(void *context)
{
    (void)context;
    /* The higher-priority supervisor can fail before the producer first runs. */
    if (!sampling_allowed()) { park(); }
    const rmec_status_t status = rmec_board_adc.start();
    rmec_sensor_guard_observation.adc_start_status = status;
    if (status != RMEC_OK) {
        /* Startup failure is permanent and must not expire like a sample. */
        taskENTER_CRITICAL();
        adc_start_failed = true;
        taskEXIT_CRITICAL();
        park();
    }
    TickType_t release = xTaskGetTickCount();
    static uint32_t failures;
    while (sampling_allowed()) {
        rmec_application_task_begin(&rmec_sensor_guard_tasks, PRODUCER);
        if (rmec_sensor_guard_pause == 0U) {
            adc_sample_t value = {0};
            /* Preemption during conversion must not renew an old reading. */
            value.sampled_ms = now_ms();
            value.status = rmec_board_adc.read(0U, &value.raw);
            if (value.status != RMEC_OK) { ++failures; }
            value.failures = failures;
            if (sampling_allowed()) {
                rmec_topic_publish_wake(&topic, &value, value.sampled_ms, &consumer, 1U);
            }
        }
        rmec_application_task_end(&rmec_sensor_guard_tasks, PRODUCER);
        (void)xTaskPeriodicDelay(&release, pdMS_TO_TICKS(PERIOD_MS));
    }
    park();
}

static void supervise(void *context)
{
    (void)context;
    const rmec_application_runtime_binding_t binding = {
        .set_output_inhibit = set_inhibit, .recovery_ready = recovery_ready,
        .context = output,
    };
    const rmec_pwm_config_t config = {.frequency_hz = 2000U, .duty_permyriad = 2000U};
    rmec_application_runtime_t runtime = {0};
    rmec_subscription_t cursor = {0};
    uint32_t last_sampled_ms = 0U, failures = 0U;
    bool received = false;
    rmec_pwm_rate_t rate;
    rmec_status_t status = rmec_pwm_init(output, &config, &rate);
    const bool owns_output = status == RMEC_OK || status == RMEC_ERROR_HARDWARE;
    if (status == RMEC_OK) {
        status = rmec_application_runtime_init(&runtime, &binding, now_ms());
    }
    if (status == RMEC_OK) {
        status = rmec_application_runtime_ready(&runtime, now_ms());
    }
    rmec_sensor_guard_observation.pwm_status = status;
    rmec_sensor_guard_observation.state = runtime.state;

    while (status == RMEC_OK && runtime.state != RMEC_APPLICATION_FAULT) {
        /* The sample can expire between two periodic checks. */
        uint32_t wait_ms = PERIOD_MS;
        if (fresh) {
            const uint32_t age = now_ms() - last_sampled_ms;
            const uint32_t remaining = age < FRESH_MS ? FRESH_MS - age : 0U;
            if (remaining < wait_ms) { wait_ms = remaining; }
        }
        (void)rmec_topic_wait(pdMS_TO_TICKS(wait_ms));
        rmec_application_task_begin(&rmec_sensor_guard_tasks, SUPERVISOR);
        uint32_t now;
        adc_sample_t value;
        const bool had_sample = received;
        const rmec_topic_result_t sample =
            rmec_topic_consume_current_locked(&topic, &cursor, &value, now_ms, &now, FRESH_MS);
        bool conversion_failed = false;
        bool missed_deadline = false;
        if (sample == RMEC_TOPIC_NEW) {
            /* Coalescing can replace an expired sample before the receiver runs. */
            missed_deadline = had_sample && value.sampled_ms - last_sampled_ms >= FRESH_MS;
            last_sampled_ms = value.sampled_ms;
            received = true;
            /* A newer successful publication must not hide a failed conversion. */
            conversion_failed = value.failures != failures;
            failures = value.failures;
            rmec_sensor_guard_observation.adc_read_status = value.status;
            rmec_sensor_guard_observation.adc_failures = failures;
            fresh = value.status == RMEC_OK;
            if (fresh) {
                rmec_sensor_guard_observation.last_raw = value.raw;
                ++rmec_sensor_guard_observation.samples;
            }
        } else if (sample != RMEC_TOPIC_SAME) {
            fresh = false;
        }

        const bool enable = rmec_sensor_guard_enable != 0U && rmec_sensor_guard_pause == 0U;
        rmec_sensor_guard_enable = 0U;
        const rmec_application_state_t previous = runtime.state;
        taskENTER_CRITICAL();
        const bool startup_failed = adc_start_failed;
        taskEXIT_CRITICAL();
        if (startup_failed) {
            status = rmec_application_runtime_fault(&runtime, RMEC_APPLICATION_SAFETY_DEVICE_FAULT, now);
        } else if (conversion_failed) {
            if (previous != RMEC_APPLICATION_SAFE_STOP) {
                status = rmec_application_runtime_stop(&runtime, RMEC_APPLICATION_SAFETY_DEVICE_FAULT, now);
            }
        } else if ((!fresh || missed_deadline) &&
            (previous == RMEC_APPLICATION_RUNNING ||
             (had_sample && previous == RMEC_APPLICATION_READY))) {
            status = rmec_application_runtime_stop(&runtime, RMEC_APPLICATION_SAFETY_INPUT_STALE, now);
            ++rmec_sensor_guard_observation.timeouts;
        } else if (fresh && sample == RMEC_TOPIC_NEW && previous == RMEC_APPLICATION_SAFE_STOP) {
            status = rmec_application_runtime_recover(&runtime, now);
            if (status == RMEC_OK) {
                ++rmec_sensor_guard_observation.recoveries;
            }
        } else if (enable && had_sample && fresh && previous == RMEC_APPLICATION_READY) {
            status = rmec_application_runtime_start(&runtime, now);
        } else if (previous == RMEC_APPLICATION_RUNNING) {
            /* The sole owner rechecks the enabled channel without restarting it. */
            status = rmec_pwm_set_enabled(output, true);
            if (status != RMEC_OK) {
                (void)rmec_application_runtime_fault(
                    &runtime, RMEC_APPLICATION_SAFETY_OUTPUT_ACTION_FAILED, now);
            }
        }
        rmec_sensor_guard_observation.pwm_status = status;
        rmec_sensor_guard_observation.state = runtime.state;
        rmec_sensor_guard_observation.permitted = rmec_application_runtime_outputs_permitted(&runtime);
        /* The producer may still be inside publish when the supervisor wakes. */
        static rmec_task_slot_t producer;
        if (rmec_application_task_snapshot(&rmec_sensor_guard_tasks, PRODUCER, &producer)) {
            rmec_sensor_guard_observation.producer_runs = producer.stats.runs;
            rmec_sensor_guard_observation.producer_overruns = producer.stats.overruns;
        }
        rmec_application_task_end(&rmec_sensor_guard_tasks, SUPERVISOR);
    }
    taskENTER_CRITICAL();
    supervisor_stopped = true;
    taskEXIT_CRITICAL();
    if (owns_output) {
        rmec_sensor_guard_observation.pwm_release_status = rmec_pwm_deinit(output);
    }
    park();
}

static rmec_status_t create_tasks(void *context)
{
    static const rmec_application_task_t tasks[] = {
        {
            .entry = supervise, .kind = RMEC_TASK_EVENT,
            .contract = {.name = "ADC supervisor", .stack_words = STACK_WORDS,
                         .priority = 2U, .budget_ms = PERIOD_MS},
            .stack = consumer_stack, .storage = &consumer_tcb, .handle = &consumer,
        },
        {
            .entry = publish, .kind = RMEC_TASK_PERIODIC,
            .contract = {.name = "ADC producer", .stack_words = STACK_WORDS,
                         .priority = 1U, .budget_ms = PERIOD_MS, .period_ms = PERIOD_MS},
            .stack = producer_stack, .storage = &producer_tcb,
        },
    };
    return rmec_application_tasks_create(&rmec_sensor_guard_tasks, tasks,
                                         sizeof tasks / sizeof tasks[0], context);
}

const rmec_system_application_t rmec_application = {.create_task = create_tasks};
