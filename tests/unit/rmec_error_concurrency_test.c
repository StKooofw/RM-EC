#include <stdio.h>
#include <stdlib.h>
#include <threads.h>

#include "rmec_error.h"

enum { WRITER_A, WRITER_B, READER, CLEARER, WORKERS, ROUNDS = 50000 };

static rmec_error_manager_t manager;
static mtx_t start_lock;
static cnd_t start_cv;
static unsigned int ready;

typedef struct {
    unsigned int role;
    bool fatal;
    unsigned int snapshots;
} worker_t;

static void require(bool ok)
{
    if (!ok) {
        abort();
    }
}

static rmec_error_record_t make_record(unsigned int writer, bool fatal, uint32_t sequence)
{
    return (rmec_error_record_t){
        .code = writer == WRITER_A ? RMEC_ERROR_TIMEOUT : RMEC_ERROR_HARDWARE,
        .module = writer == WRITER_A ? RMEC_MODULE_PLATFORM : RMEC_MODULE_BOARD,
        .severity = fatal ? RMEC_SEVERITY_FATAL
                          : (writer == WRITER_A ? RMEC_SEVERITY_INFO : RMEC_SEVERITY_WARNING),
        .timestamp_ms = (sequence << 1) | writer,
        .timestamp_valid = writer == WRITER_A,
    };
}

static void check_record(const rmec_error_record_t *record, bool fatal)
{
    const uint32_t sequence = record->timestamp_ms >> 1;
    require(sequence <= ROUNDS);
    const rmec_error_record_t expected = make_record(record->timestamp_ms & 1U, fatal, sequence);
    require(record->code == expected.code && record->module == expected.module &&
            record->severity == expected.severity &&
            record->timestamp_valid == expected.timestamp_valid);
}

static void await_workers(unsigned int count)
{
    require(mtx_lock(&start_lock) == thrd_success);
    ++ready;
    require(cnd_broadcast(&start_cv) == thrd_success);
    while (ready < count) {
        require(cnd_wait(&start_cv, &start_lock) == thrd_success);
    }
    require(mtx_unlock(&start_lock) == thrd_success);
}

static int exercise(void *argument)
{
    worker_t *const worker = argument;
    await_workers(WORKERS);
    for (uint32_t sequence = 1U; sequence <= ROUNDS; ++sequence) {
        if (worker->role <= WRITER_B) {
            const rmec_error_record_t record = make_record(worker->role, worker->fatal, sequence);
            require(rmec_error_record(&manager, &record) == RMEC_OK);
        } else if (worker->role == READER) {
            rmec_error_record_t record = {.timestamp_ms = UINT32_MAX};
            const rmec_status_t status = rmec_error_read(&manager, &record);
            if (status == RMEC_OK) {
                check_record(&record, worker->fatal);
                ++worker->snapshots;
            } else {
                require(!worker->fatal && status == RMEC_ERROR_NOT_INITIALIZED &&
                        record.timestamp_ms == UINT32_MAX);
            }
        } else {
            const rmec_status_t expected = worker->fatal ? RMEC_ERROR_NOT_SUPPORTED : RMEC_OK;
            require(rmec_error_clear(&manager) == expected);
        }
        if ((sequence & 63U) == 0U) {
            thrd_yield();
        }
    }
    return 0;
}

static void run_phase(bool fatal)
{
    ready = 0U;
    require(rmec_error_init(&manager) == RMEC_OK);
    const rmec_error_record_t seed = make_record(WRITER_A, fatal, 0U);
    require(rmec_error_record(&manager, &seed) == RMEC_OK);
    thrd_t threads[WORKERS];
    worker_t workers[WORKERS] = {0};
    for (unsigned int i = 0U; i < WORKERS; ++i) {
        workers[i].role = i;
        workers[i].fatal = fatal;
        require(thrd_create(&threads[i], exercise, &workers[i]) == thrd_success);
    }
    for (unsigned int i = 0U; i < WORKERS; ++i) {
        require(thrd_join(threads[i], NULL) == thrd_success);
    }
    rmec_error_record_t final;
    if (fatal) {
        require(workers[READER].snapshots == ROUNDS);
        require(rmec_error_read(&manager, &final) == RMEC_OK);
        check_record(&final, true);
        require((final.timestamp_ms >> 1) == ROUNDS);
    }
    printf("fatal=%u writes=%u reads=%u clears=%u complete_snapshots=%u\n", (unsigned int)fatal,
           2U * ROUNDS, (unsigned int)ROUNDS, (unsigned int)ROUNDS, workers[READER].snapshots);
}

static int clear_initial_record(void *argument)
{
    (void)argument;
    await_workers(2U);
    const rmec_status_t status = rmec_error_clear(&manager);
    require(status == RMEC_OK || status == RMEC_ERROR_NOT_SUPPORTED);
    return 0;
}

static void test_fatal_publication(void)
{
    const rmec_error_record_t initial = make_record(WRITER_A, false, 0U);
    const rmec_error_record_t fatal = make_record(WRITER_B, true, 1U);
    for (unsigned int i = 0U; i < 128U; ++i) {
        require(rmec_error_record(&manager, &initial) == RMEC_OK);
        ready = 0U;
        thrd_t clearer;
        require(thrd_create(&clearer, clear_initial_record, NULL) == thrd_success);
        await_workers(2U);
        require(rmec_error_record(&manager, &fatal) == RMEC_OK);
        require(thrd_join(clearer, NULL) == thrd_success);
        rmec_error_record_t final;
        require(rmec_error_read(&manager, &final) == RMEC_OK);
        check_record(&final, true);
        require(final.timestamp_ms == fatal.timestamp_ms);
    }
    puts("fatal_publish_clear_races=128");
}

int main(void)
{
    require(mtx_init(&start_lock, mtx_plain) == thrd_success);
    require(cnd_init(&start_cv) == thrd_success);
    run_phase(false);
    run_phase(true);
    test_fatal_publication();
    cnd_destroy(&start_cv);
    mtx_destroy(&start_lock);
    return 0;
}
