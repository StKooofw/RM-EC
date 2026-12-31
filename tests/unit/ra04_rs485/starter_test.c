#include <string.h>

#include "check.h"
#include "rmec_rs485_backend.h"

#include "../../../robots/starter/rs485_rx_lifecycle.c"

#include "../starter_bus_task.h"
static TickType_t tick;
static unsigned reads;
static enum { SILENT, DATA, FAULT } mode;
static bool fail_start;
static bool claimed;
static unsigned failures_left;
static unsigned isolation_attempts;

static rmec_status_t claim(const void *hardware)
{
    CHECK(hardware == &claimed && !claimed);
    claimed = true;
    return RMEC_OK;
}

static void release(const void *hardware)
{
    CHECK(hardware == &claimed && claimed && failures_left == 0U);
    claimed = false;
}

static rmec_status_t start(const void *hardware, bool tx, bool *rolled_back)
{
    CHECK(hardware == &claimed && claimed && !tx);
    *rolled_back = false;
    return fail_start ? RMEC_ERROR_HARDWARE : RMEC_OK;
}

static rmec_status_t quiesce(const void *hardware, rmec_rs485_link_t *link)
{
    CHECK(hardware == &claimed && claimed);
    ++isolation_attempts;
    if (failures_left > 0U) {
        --failures_left;
        return RMEC_ERROR_HARDWARE;
    }
    link->de = RMEC_RS485_DE_LOW;
    return RMEC_OK;
}

static rmec_rs485_sample_t sample(const void *hardware)
{
    (void)hardware;
    CHECK(false);
    return (rmec_rs485_sample_t){0};
}

static uint32_t write_byte(const void *hardware, uint8_t byte, bool flush)
{
    (void)hardware;
    (void)byte;
    (void)flush;
    CHECK(false);
    return 0U;
}

static rmec_status_t receive(const void *hardware, bool tx_enabled, rmec_rs485_rx_event_t *event)
{
    CHECK(hardware == &claimed && claimed && !tx_enabled);
    ++reads;
    if (mode == FAULT) { return RMEC_ERROR_HARDWARE; }
    if (mode == SILENT || reads == 1U) { return RMEC_ERROR_BUSY; }
    if (reads == 2U) { event->gap = RMEC_RS485_GAP_OVERRUN; }
    else if (reads == 3U) { event->gap = RMEC_RS485_GAP_NOISE; }
    else { event->byte = 0xA5U; }
    return RMEC_OK;
}

rmec_status_t dmmc02_rs485_p4_init(rmec_rs485_async_t *instance)
{
    static const rmec_rs485_backend_t backend = {claim, release, start, quiesce, sample,
                                                 write_byte, receive};
    static const rmec_rs485_binding_t binding = {&backend, &claimed, 2U};
    return rmec_rs485_async_init(instance, &binding);
}

TickType_t xTaskGetTickCount(void) { return tick; }

void vTaskDelay(TickType_t ticks)
{
    if (ticks == 1U) { ++tick; return; }
    CHECK(ticks == 1000U);
    longjmp(task_finished, 1);
}

static void exercise(bool start_fault, unsigned failures, bool recovery_ok)
{
    mode = DATA;
    fail_start = start_fault;
    failures_left = failures;
    isolation_attempts = 0U;
    exercise_task(&rmec_starter_rs485_tasks, RMEC_TASK_BACKGROUND, 1U);
    CHECK(rmec_starter_rs485_observation.done);
    CHECK(rmec_starter_rs485_observation.init_status == RMEC_OK);
    CHECK(rmec_starter_rs485_observation.start_status ==
          (start_fault ? RMEC_ERROR_HARDWARE : RMEC_OK));
    CHECK(rmec_starter_rs485_observation.stop_status == RMEC_ERROR_HARDWARE);
    CHECK(isolation_attempts == (start_fault ? 1U : 2U));
    const rmec_status_t result = recovery_ok ? RMEC_OK : RMEC_ERROR_HARDWARE;
    CHECK(rmec_starter_rs485_observation.isolation_status == result);
    CHECK(rmec_starter_rs485_observation.deinit_status == result);
    CHECK(claimed == !recovery_ok);
}

int main(int argc, char **argv)
{
    const char *scenario = argc > 1 ? argv[1] : "silent";
    if (strcmp(scenario, "start_failure") == 0) { exercise(true, 0U, true); return 0; }
    if (strcmp(scenario, "stop_failure") == 0) { exercise(false, 1U, true); return 0; }
    if (strcmp(scenario, "isolation_failure") == 0) { exercise(false, 2U, false); return 0; }
    if (strcmp(scenario, "data") == 0) { mode = DATA; }
    else if (strcmp(scenario, "fault") == 0) { mode = FAULT; }
    else { CHECK(strcmp(scenario, "silent") == 0); }
    tick = UINT32_MAX - 3U;
    exercise_task(&rmec_starter_rs485_tasks, RMEC_TASK_BACKGROUND, 1U);
    CHECK(rmec_starter_rs485_observation.first_gap == RMEC_RS485_GAP_START);
    CHECK(rmec_starter_rs485_observation.deinit_status == RMEC_OK && !claimed);
    if (mode == FAULT) {
        CHECK(rmec_starter_rs485_observation.byte_status == RMEC_ERROR_HARDWARE);
        CHECK(isolation_attempts == 2U);
    } else if (mode == DATA) {
        CHECK(reads == 4U && rmec_starter_rs485_observation.byte_status == RMEC_OK);
        CHECK(rmec_starter_rs485_observation.first_byte == 0xA5U);
        CHECK(rmec_starter_rs485_observation.line_gaps ==
              (RMEC_RS485_GAP_OVERRUN | RMEC_RS485_GAP_NOISE));
    } else {
        CHECK(rmec_starter_rs485_tasks.slots[0].stats.elapsed_execution_ms == LISTEN_MS);
        CHECK(reads == 5000U && rmec_starter_rs485_observation.byte_status == RMEC_ERROR_TIMEOUT);
        CHECK(rmec_starter_rs485_observation.stop_status == RMEC_OK);
    }
    return 0;
}
