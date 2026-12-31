/* Initialization and tuning adapted from Pololu VL53L0X, based on
 * STSW-IMG005. See LICENSE.pololu-vl53l0x.txt. */
#include "rmec_vl53l0x.h"

enum { ADDRESS = 0x29, IO_MS = 10, WAIT_MS = 300 };
enum { UNINITIALIZED, READY, CONTINUOUS, MODE_UNCERTAIN };

typedef struct {
    rmec_vl53l0x_t *sensor;
    rmec_status_t status;
} operation_t;

static bool bound(const rmec_vl53l0x_t *sensor)
{
    return sensor != NULL && sensor->bus != NULL && sensor->time != NULL &&
           sensor->time->now_ms != NULL && sensor->time->delay_ms != NULL;
}

static operation_t operation(rmec_vl53l0x_t *sensor)
{
    sensor->last_io = (rmec_i2c_result_t){0};
    return (operation_t){sensor, RMEC_OK};
}

static void access(operation_t *op, const uint8_t *tx, size_t nt, uint8_t *rx, size_t nr)
{
    if (op->status == RMEC_OK) {
        op->status = rmec_i2c_transfer(op->sensor->bus, ADDRESS, tx, nt, rx, nr,
                                       IO_MS, &op->sensor->last_io);
    }
}

static uint8_t read_reg(operation_t *op, uint8_t reg)
{
    uint8_t value = 0;
    access(op, &reg, 1, &value, 1);
    return value;
}

static void write_reg(operation_t *op, uint8_t reg, uint8_t value)
{
    const uint8_t tx[] = {reg, value};
    access(op, tx, sizeof tx, NULL, 0);
}

static void wait_reg(operation_t *op, uint8_t reg, uint8_t mask, bool set)
{
    const rmec_time_source_t *time = op->sensor->time;
    const uint32_t start = rmec_time_now_ms(time);
    /* The poll ceiling also bounds calls with a stalled clock callback. */
    for (unsigned int poll = 0; poll < WAIT_MS && op->status == RMEC_OK; ++poll) {
        if (rmec_time_elapsed_ms(time, start) >= WAIT_MS) {
            break;
        }
        const uint8_t value = read_reg(op, reg);
        if (op->status != RMEC_OK || rmec_time_elapsed_ms(time, start) >= WAIT_MS) {
            break;
        }
        if (((value & mask) != 0U) == set) {
            return;
        }
        rmec_delay_ms(time, 1);
    }
    if (op->status == RMEC_OK) {
        op->status = RMEC_ERROR_TIMEOUT;
    }
}

static void configure_sensor(operation_t *op, bool io_2v8)
{
    if (io_2v8) {
        write_reg(op, 0x89, read_reg(op, 0x89) | 1U);
    }
    write_reg(op, 0x88, 0);
    write_reg(op, 0x80, 1);
    write_reg(op, 0xff, 1);
    write_reg(op, 0, 0);
    op->sensor->stop_variable = read_reg(op, 0x91);
    write_reg(op, 0, 1);
    write_reg(op, 0xff, 0);
    write_reg(op, 0x80, 0);
    write_reg(op, 0x60, read_reg(op, 0x60) | 0x12U);
    write_reg(op, 0x44, 0);
    write_reg(op, 0x45, 32);
    write_reg(op, 1, 0xff);

    write_reg(op, 0x80, 1);
    write_reg(op, 0xff, 1);
    write_reg(op, 0, 0);
    write_reg(op, 0xff, 6);
    write_reg(op, 0x83, read_reg(op, 0x83) | 4U);
    write_reg(op, 0xff, 7);
    write_reg(op, 0x81, 1);
    write_reg(op, 0x80, 1);
    write_reg(op, 0x94, 0x6b);
    write_reg(op, 0x83, 0);
    wait_reg(op, 0x83, 0xff, true);
    write_reg(op, 0x83, 1);
    const uint8_t spad = read_reg(op, 0x92);
    write_reg(op, 0x81, 0);
    write_reg(op, 0xff, 6);
    write_reg(op, 0x83, read_reg(op, 0x83) & 0xfbU);
    write_reg(op, 0xff, 1);
    write_reg(op, 0, 1);
    write_reg(op, 0xff, 0);
    write_reg(op, 0x80, 0);

    uint8_t map[7] = {0xb0};
    access(op, map, 1, map + 1, 6);
    write_reg(op, 0xff, 1);
    write_reg(op, 0x4f, 0);
    write_reg(op, 0x4e, 0x2c);
    write_reg(op, 0xff, 0);
    write_reg(op, 0xb6, 0xb4);
    unsigned int enabled = 0;
    for (unsigned int i = 0; i < 48; ++i) {
        uint8_t *const row = &map[1U + i / 8U];
        const uint8_t bit = (uint8_t)(1U << (i % 8U));
        if (((spad & 0x80U) != 0U && i < 12U) || enabled >= (spad & 0x7fU)) {
            *row &= (uint8_t)~bit;
        } else if ((*row & bit) != 0U) {
            ++enabled;
        }
    }
    if (op->status == RMEC_OK && (enabled == 0U || enabled != (spad & 0x7fU))) {
        op->status = RMEC_ERROR_HARDWARE;
        return;
    }
    access(op, map, sizeof map, NULL, 0);
    static const uint8_t tuning[][2] = {
#include "vl53l0x_tuning.inc"
    };
    for (size_t i = 0; i < sizeof tuning / sizeof tuning[0] && op->status == RMEC_OK; ++i) {
        access(op, tuning[i], 2, NULL, 0);
    }
    write_reg(op, 0x0a, 4);
    write_reg(op, 0x84, read_reg(op, 0x84) & 0xefU);
    write_reg(op, 0x0b, 1);
    for (uint8_t phase = 1; phase <= 2; ++phase) {
        write_reg(op, 1, phase);
        write_reg(op, 0, phase == 1 ? 0x41 : 1);
        wait_reg(op, 0x13, 7, true);
        write_reg(op, 0x0b, 1);
        write_reg(op, 0, 0);
    }
    write_reg(op, 1, 0xe8);
    const uint8_t sequence = read_reg(op, 1);
    const uint8_t interrupt = read_reg(op, 0x0a);
    if (op->status == RMEC_OK && (sequence != 0xe8 || interrupt != 4)) {
        op->status = RMEC_ERROR_HARDWARE;
    }
}

static void start_range(operation_t *op, uint8_t mode)
{
    write_reg(op, 0x80, 1);
    write_reg(op, 0xff, 1);
    write_reg(op, 0, 0);
    write_reg(op, 0x91, op->sensor->stop_variable);
    write_reg(op, 0, 1);
    write_reg(op, 0xff, 0);
    write_reg(op, 0x80, 0);
    write_reg(op, 0, mode);
}

static void read_sample(operation_t *op, rmec_vl53l0x_sample_t *sample)
{
    wait_reg(op, 0x13, 7, true);
    const uint8_t reg = 0x14;
    uint8_t data[12];
    access(op, &reg, 1, data, sizeof data);
    write_reg(op, 0x0b, 1);
    if (op->status == RMEC_OK) {
        const uint8_t status = (data[0] >> 3U) & 15U;
        *sample = (rmec_vl53l0x_sample_t){
            .distance_mm = (uint16_t)(((uint16_t)data[10] << 8U) | data[11]),
            .raw_status = status,
            .valid = status == 11U,
        };
    }
}

rmec_status_t rmec_vl53l0x_read_id(rmec_i2c_t *bus, uint8_t *id, uint32_t timeout_ms,
                                  rmec_i2c_result_t *result)
{
    const uint8_t reg = 0xc0;
    return rmec_i2c_transfer(bus, ADDRESS, &reg, 1U, id, 1U, timeout_ms, result);
}

rmec_status_t rmec_vl53l0x_init(rmec_vl53l0x_t *sensor, bool io_2v8)
{
    if (!bound(sensor)) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (sensor->state == CONTINUOUS || sensor->state == MODE_UNCERTAIN) {
        return RMEC_ERROR_BUSY;
    }
    operation_t op = operation(sensor);
    sensor->state = UNINITIALIZED;
    uint8_t model_id;
    op.status = rmec_vl53l0x_read_id(sensor->bus, &model_id, IO_MS, &sensor->last_io);
    if (op.status != RMEC_OK) {
        return op.status;
    }
    if (model_id != RMEC_VL53L0X_MODEL_ID) {
        return RMEC_ERROR_NOT_SUPPORTED;
    }
    configure_sensor(&op, io_2v8);
    if (op.status == RMEC_OK) {
        sensor->state = READY;
    }
    return op.status;
}

rmec_status_t rmec_vl53l0x_read_single(rmec_vl53l0x_t *sensor, rmec_vl53l0x_sample_t *sample)
{
    if (!bound(sensor) || sample == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (sensor->state != READY) {
        return sensor->state == UNINITIALIZED ? RMEC_ERROR_NOT_INITIALIZED : RMEC_ERROR_BUSY;
    }
    operation_t op = operation(sensor);
    start_range(&op, 1);
    wait_reg(&op, 0, 1, false);
    read_sample(&op, sample);
    if (op.status != RMEC_OK) {
        sensor->state = MODE_UNCERTAIN;
    }
    return op.status;
}

rmec_status_t rmec_vl53l0x_start_continuous(rmec_vl53l0x_t *sensor)
{
    if (!bound(sensor)) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (sensor->state != READY) {
        return sensor->state == UNINITIALIZED ? RMEC_ERROR_NOT_INITIALIZED : RMEC_ERROR_BUSY;
    }
    operation_t op = operation(sensor);
    start_range(&op, 2);
    sensor->state = op.status == RMEC_OK ? CONTINUOUS : MODE_UNCERTAIN;
    return op.status;
}

rmec_status_t rmec_vl53l0x_read_continuous(rmec_vl53l0x_t *sensor, rmec_vl53l0x_sample_t *sample)
{
    if (!bound(sensor) || sample == NULL) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (sensor->state != CONTINUOUS) {
        return sensor->state == MODE_UNCERTAIN ? RMEC_ERROR_BUSY : RMEC_ERROR_NOT_INITIALIZED;
    }
    operation_t op = operation(sensor);
    read_sample(&op, sample);
    return op.status;
}

rmec_status_t rmec_vl53l0x_stop(rmec_vl53l0x_t *sensor)
{
    if (!bound(sensor)) {
        return RMEC_ERROR_INVALID_PARAM;
    }
    if (sensor->state == UNINITIALIZED) {
        return RMEC_ERROR_NOT_INITIALIZED;
    }
    operation_t op = operation(sensor);
    if (sensor->state == READY) {
        return RMEC_OK;
    }
    if (sensor->state == MODE_UNCERTAIN) {
        /* Recover the register page if the previous sequence failed midway. */
        write_reg(&op, 0xff, 0);
    }
    write_reg(&op, 0, 1);
    write_reg(&op, 0xff, 1);
    write_reg(&op, 0, 0);
    write_reg(&op, 0x91, 0);
    write_reg(&op, 0, 1);
    /* ST GetStopCompletedStatus reads page 1 register 0x04. A Stop
     * request can be accepted before the device has finished ranging. */
    wait_reg(&op, 0x04, 0xff, false);
    write_reg(&op, 0xff, 0);
    write_reg(&op, 0x80, 0);
    write_reg(&op, 0x0b, 1);
    sensor->state = op.status == RMEC_OK ? READY : MODE_UNCERTAIN;
    return op.status;
}

