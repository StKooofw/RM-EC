/* Exercise the firmware observer and its halted debugger snapshot. */
#include "../../application/chassis/wheeled_imu.c"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); exit(1); } } while (0)

static uint32_t ticks;
static bool locked;
static unsigned int writes;
static uint32_t now(void) { CHECK(!locked); return ticks; }
static const rmec_time_source_t clock_source = {.now_ms = now};

void taskENTER_CRITICAL(void) { CHECK(!locked); locked = true; }
void taskEXIT_CRITICAL(void) { CHECK(locked); locked = false; }
int xTaskNotify(TaskHandle_t task, uint32_t value, eNotifyAction action)
{
    (void)task;
    (void)value;
    (void)action;
    abort();
}

static void publish(rmec_imu_sample_t *sample, rmec_status_t status,
                    const float accel[3], const float gyro[3])
{
    const rmec_imu_mount_t mount = {.axis = {1, 2, 3}};
    rmec_imu_update(sample, mount, status, ticks, 100U, accel, gyro);
    rmec_wheeled_imu_publish(sample);
    ++writes;
}

static void check_tilt(void)
{
    rmec_tilt_t tilt = {0};
    const float still[3] = {0, 0, 9.80665f}, level_side[3] = {9.80665f, 0, 0};
    const float high_g[3] = {40, 0, 0}, turn[3] = {0, 1, 0};
    const float nan_g[3] = {NAN, 0, 0}, no_gyro[3] = {0};
    CHECK(!rmec_tilt_step(&tilt, high_g, no_gyro, 0.0f));
    CHECK(rmec_tilt_step(&tilt, still, no_gyro, 0.0f));
    CHECK(tilt.up[2] > 0.999f);
    CHECK(rmec_tilt_step(&tilt, high_g, turn, 0.02f));
    CHECK(tilt.up[0] < -0.019f && tilt.up[2] > 0.99f);
    CHECK(!rmec_tilt_step(&tilt, still, no_gyro, 0.0f));
    CHECK(rmec_tilt_step(&tilt, level_side, no_gyro, 0.0f));
    CHECK(tilt.up[0] > 0.999f && fabsf(tilt.up[2]) < 0.001f);
    CHECK(!rmec_tilt_step(&tilt, nan_g, no_gyro, 0.02f));
    CHECK(rmec_tilt_step(&tilt, still, no_gyro, 0.0f));
    for (unsigned int i = 0; i < 4U; ++i) { CHECK(rmec_tilt_step(&tilt, high_g, turn, 0.1f)); }
    CHECK(!rmec_tilt_step(&tilt, high_g, turn, 0.1f));
    CHECK(rmec_tilt_step(&tilt, still, no_gyro, 0.0f));
    for (unsigned int i = 0; i < 55U; ++i) { CHECK(rmec_tilt_step(&tilt, high_g, turn, 0.009f)); }
    CHECK(!rmec_tilt_step(&tilt, high_g, turn, 0.005f));
    CHECK(rmec_tilt_step(&tilt, still, no_gyro, 0.0f));
}

int main(void)
{
    check_tilt();
    rmec_imu_sample_t sample = {.sequence = UINT32_MAX - 1U};
    const float up_z[3] = {0, 0, 9.80665f}, up_x[3] = {9.80665f, 0, 0};
    const float gyro[3] = {0, 1, 0}, still[3] = {0};
    ticks = UINT32_MAX - 10U;
    rmec_wheeled_imu_observe(&clock_source);
    CHECK(!rmec_wheeled_tilt.valid);
    publish(&sample, RMEC_OK, up_z, still);
    rmec_wheeled_imu_observe(&clock_source);
    CHECK(rmec_wheeled_tilt.valid && rmec_wheeled_tilt.sequence == UINT32_MAX);
    ticks += 20U;
    publish(&sample, RMEC_OK, up_z, gyro);
    rmec_wheeled_imu_observe(&clock_source);
    CHECK(rmec_wheeled_tilt.valid && rmec_wheeled_tilt.sequence == 0U);
    CHECK(rmec_wheeled_tilt.up[0] < -0.018f && rmec_wheeled_tilt.up[2] > 0.99f);
    const float before = rmec_wheeled_tilt.up[0];
    ticks += 20U;
    publish(&sample, RMEC_ERROR_BUSY, NULL, NULL);
    rmec_wheeled_imu_observe(&clock_source);
    CHECK(rmec_wheeled_tilt.valid && rmec_wheeled_tilt.up[0] == before);

    /* Fault and fresh sample can overwrite each other before the Robot polls. */
    publish(&sample, RMEC_ERROR_TIMEOUT, NULL, NULL);
    ticks += 20U;
    publish(&sample, RMEC_OK, up_x, gyro);
    rmec_wheeled_imu_observe(&clock_source);
    CHECK(rmec_wheeled_tilt.valid && rmec_wheeled_tilt.sequence == 1U);
    CHECK(rmec_wheeled_tilt.up[0] > 0.999f && fabsf(rmec_wheeled_tilt.up[2]) < 0.001f);
    ticks += 5U;
    rmec_wheeled_imu_publish(&sample);
    rmec_wheeled_imu_observe(&clock_source);
    CHECK(rmec_wheeled_tilt.completed_ms == ticks - 5U);
    ticks += 95U;
    rmec_wheeled_imu_observe(&clock_source);
    CHECK(!rmec_wheeled_tilt.valid);
    rmec_wheeled_imu_publish(&sample);
    rmec_wheeled_imu_observe(&clock_source);
    CHECK(!rmec_wheeled_tilt.valid);
    ticks += 20U;
    publish(&sample, RMEC_OK, up_z, still);
    rmec_wheeled_imu_observe(&clock_source);
    CHECK(rmec_wheeled_tilt.valid && rmec_wheeled_tilt.up[2] > 0.999f);
    publish(&sample, RMEC_OK, up_x, still); /* New sequence with a stalled clock. */
    rmec_wheeled_imu_observe(&clock_source);
    CHECK(!rmec_wheeled_tilt.valid);
    ++ticks;
    publish(&sample, RMEC_OK, up_z, still);
    rmec_wheeled_imu_observe(&clock_source);
    CHECK(rmec_wheeled_tilt.valid && rmec_wheeled_tilt.up[2] > 0.999f);
    ticks += 20U;
    publish(&sample, RMEC_OK, up_z, gyro);
    ticks += 20U;
    publish(&sample, RMEC_OK, up_x, gyro);
    rmec_wheeled_imu_observe(&clock_source);
    CHECK(rmec_wheeled_tilt.valid && rmec_wheeled_tilt.up[0] > 0.999f &&
          fabsf(rmec_wheeled_tilt.up[2]) < 0.001f);
    publish(&sample, RMEC_ERROR_HARDWARE, NULL, NULL);
    rmec_wheeled_imu_observe(&clock_source);
    CHECK(!rmec_wheeled_tilt.valid && !locked && writes == 11U);

    /* Four 20 ms intervals followed by twenty 21 ms intervals total 500 ms. */
    const float high_g[3] = {40, 0, 0};
    for (unsigned int window = 499U; window <= 500U; ++window) {
        ticks += 20U;
        publish(&sample, RMEC_OK, up_z, still);
        rmec_wheeled_imu_observe(&clock_source);
        CHECK(rmec_wheeled_tilt.valid);
        for (unsigned int i = 0; i < 24U; ++i) {
            ticks += i < 4U ? 20U : (i == 23U ? window - 479U : 21U);
            publish(&sample, RMEC_OK, high_g, still);
            rmec_wheeled_imu_observe(&clock_source);
            CHECK(rmec_wheeled_tilt.valid == (i < 23U || window < 500U));
        }
    }
    ticks += 20U;
    publish(&sample, RMEC_OK, up_x, still);
    rmec_wheeled_imu_observe(&clock_source);
    CHECK(rmec_wheeled_tilt.valid && rmec_wheeled_tilt.up[0] > 0.999f);
    return 0;
}
