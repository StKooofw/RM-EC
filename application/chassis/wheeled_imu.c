#include "wheeled_imu.h"
#include "rmec_inertial_tilt.h"
#include "rmec_topic_rtos.h"

enum { MAX_AGE_MS = 100U };

typedef struct {
    rmec_imu_sample_t sample;
    uint32_t epoch;
} inertial_sample_t;

static inertial_sample_t storage;
static rmec_topic_t topic = {.storage = &storage, .size = sizeof storage};
static uint32_t epoch;
static bool publishing_fresh;

static rmec_subscription_t cursor;
static rmec_tilt_t estimate;
static uint32_t last_sequence, last_ms, last_epoch;
static bool last_sample_seen;

/* Debugger observes a halted snapshot. No output or authorization reads it. */
volatile struct {
    float up[3];
    uint32_t completed_ms, sequence;
    bool valid;
} rmec_wheeled_tilt;

void rmec_wheeled_imu_publish(const rmec_imu_sample_t *sample)
{
    const bool fresh = sample->state == RMEC_IMU_FRESH && sample->has_sample && sample->status == RMEC_OK;
    if (!fresh && (sample->state == RMEC_IMU_HELD || !publishing_fresh)) { return; }
    if (!fresh) { ++epoch; }
    publishing_fresh = fresh;
    const inertial_sample_t message = {.sample = *sample, .epoch = epoch};
    rmec_topic_publish_wake(&topic, &message, sample->completed_ms, NULL, 0U);
}

void rmec_wheeled_imu_observe(const rmec_time_source_t *time)
{
    inertial_sample_t message;
    const rmec_topic_result_t result = rmec_topic_read_locked(&topic, &cursor, &message, 0U, 0U);
    /* Read the clock after the snapshot so a preempting producer cannot make
     * its completion timestamp appear to be one tick in the future. */
    const uint32_t now = rmec_time_now_ms(time);
    if (result != RMEC_TOPIC_NEW) {
        if (now - last_ms >= MAX_AGE_MS) {
            estimate.valid = false;
            rmec_wheeled_tilt.valid = false;
        }
        return;
    }
    if (message.sample.state != RMEC_IMU_FRESH || !message.sample.has_sample ||
        message.sample.status != RMEC_OK || now - message.sample.completed_ms >= MAX_AGE_MS) {
        estimate.valid = false;
        rmec_wheeled_tilt.valid = false;
        return;
    }
    if (last_sample_seen && last_epoch == message.epoch && last_sequence == message.sample.sequence) {
        if (now - last_ms >= MAX_AGE_MS) {
            estimate.valid = false;
            rmec_wheeled_tilt.valid = false;
        }
        return;
    }
    rmec_wheeled_tilt.valid = false;
    const uint32_t dt = message.sample.completed_ms - last_ms;
    if (last_sample_seen && last_epoch == message.epoch && dt == 0U) {
        estimate.valid = false;
        return;
    }
    if (last_epoch != message.epoch || message.sample.sequence - last_sequence != 1U ||
        dt >= MAX_AGE_MS) {
        estimate.valid = false;
    }
    last_sample_seen = true;
    last_epoch = message.epoch;
    last_sequence = message.sample.sequence;
    last_ms = message.sample.completed_ms;
    if (!rmec_tilt_step(&estimate, message.sample.accel_m_s2, message.sample.gyro_rad_s,
                        estimate.valid ? dt * 0.001f : 0.0f)) { return; }
    for (unsigned int axis = 0; axis < 3U; ++axis) { rmec_wheeled_tilt.up[axis] = estimate.up[axis]; }
    rmec_wheeled_tilt.completed_ms = last_ms;
    rmec_wheeled_tilt.sequence = last_sequence;
    rmec_wheeled_tilt.valid = true;
}
