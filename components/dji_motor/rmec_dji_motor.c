/* DJI feedback field extraction adapted from HNUYueLuRM/basic_framework
 * c1394f37123a36f58a02cf3ddc60db69725bbd35, DecodeDJIMotor.
 * Copyright (c) 2022 NeoZng. See LICENSE.yuelu.txt. */
#include "rmec_dji_motor.h"

static int16_t signed_word(const uint8_t *bytes)
{
    int32_t value = ((int32_t)bytes[0] << 8) | bytes[1];
    return (int16_t)(value < 32768 ? value : value - 65536);
}

bool rmec_dji_feedback(const rmec_can_frame_t *frame, uint8_t motor, rmec_dji_feedback_t *feedback)
{
    if (motor < 1U || motor > RMEC_DJI_MOTOR_COUNT ||
        frame->id != 0x200U + motor || frame->length != 8U) {
        return false;
    }
    const uint16_t angle = (uint16_t)(((uint16_t)frame->data[0] << 8) | frame->data[1]);
    if (angle >= 8192U) {
        return false;
    }
    *feedback = (rmec_dji_feedback_t){angle, signed_word(&frame->data[2]),
                                      signed_word(&frame->data[4]), frame->data[6]};
    return true;
}

static float clamp(float value, float limit)
{
    if (value > limit) { return limit; }
    if (value < -limit) { return -limit; }
    return value;
}

bool rmec_dji_group_command(uint8_t first_id, const rmec_dji_model_t models[4],
                            const int16_t current[4], rmec_can_frame_t *frame)
{
    if (first_id != 1U && first_id != 5U) {
        return false;
    }
    rmec_can_frame_t command = {.id = first_id == 1U ? 0x200U : 0x1ffU, .length = 8};
    for (unsigned int i = 0; i < 4U; ++i) {
        if (models[i] != RMEC_DJI_C610 && models[i] != RMEC_DJI_C620) {
            return false;
        }
        const float limit = models[i] == RMEC_DJI_C610 ? 10000.0f : 16384.0f;
        const uint16_t encoded = (uint16_t)(int16_t)clamp(current[i], limit);
        command.data[2U * i] = (uint8_t)(encoded >> 8);
        command.data[2U * i + 1U] = (uint8_t)encoded;
    }
    *frame = command;
    return true;
}

rmec_can_frame_t rmec_dji_command(const int16_t current[4])
{
    const rmec_dji_model_t models[4] = {RMEC_DJI_C620, RMEC_DJI_C620, RMEC_DJI_C620, RMEC_DJI_C620};
    rmec_can_frame_t frame = {0};
    (void)rmec_dji_group_command(1U, models, current, &frame);
    return frame;
}

bool rmec_gm6020_feedback(const rmec_can_frame_t *frame, uint8_t id, rmec_dji_feedback_t *feedback)
{
    if (id < 1U || id > 7U || frame->id != 0x204U + id) {
        return false;
    }
    rmec_can_frame_t data = *frame;
    data.id = 0x200U + id;
    return rmec_dji_feedback(&data, id, feedback);
}

bool rmec_gm6020_voltage(uint8_t first_id, const int16_t voltage[4], rmec_can_frame_t *frame)
{
    if (first_id != 1U && first_id != 5U) {
        return false;
    }
    *frame = (rmec_can_frame_t){.id = first_id == 1U ? 0x1ffU : 0x2ffU, .length = 8U};
    const unsigned int count = first_id == 1U ? 4U : 3U;
    for (unsigned int i = 0; i < count; ++i) {
        const uint16_t value = (uint16_t)(int16_t)clamp(voltage[i], 25000.0f);
        frame->data[2U * i] = (uint8_t)(value >> 8);
        frame->data[2U * i + 1U] = (uint8_t)value;
    }
    return true;
}

void rmec_dji_update(rmec_dji_bank_t *bank, uint32_t now, uint32_t timeout_ms, bool transport_gap)
{
    for (unsigned int i = 0; i < RMEC_DJI_MOTOR_COUNT; ++i) {
        rmec_dji_slot_t *slot = &bank->slots[i];
        if (slot->state == RMEC_DJI_ONLINE && (transport_gap || now - slot->feedback_ms >= timeout_ms)) {
            slot->state = RMEC_DJI_TIMED_OUT;
            slot->event_ms = now;
            ++slot->timeouts;
        }
    }
}

bool rmec_dji_accept(rmec_dji_bank_t *bank, const rmec_can_frame_t *frame, uint32_t now)
{
    if (frame->id < 0x201U || frame->id > 0x208U) {
        ++bank->rejected;
        return false;
    }
    const uint8_t id = (uint8_t)(frame->id - 0x200U);
    rmec_dji_slot_t *slot = &bank->slots[id - 1U];
    if (!rmec_dji_feedback(frame, id, &slot->feedback)) {
        ++bank->rejected;
        return false;
    }
    if (slot->model == RMEC_DJI_C610) {
        slot->feedback.temperature = 0U;
    }
    if (slot->state != RMEC_DJI_ONLINE) {
        if (slot->state == RMEC_DJI_TIMED_OUT) {
            ++slot->recoveries;
        }
        slot->state = RMEC_DJI_ONLINE;
        slot->event_ms = now;
    }
    slot->feedback_ms = now;
    return true;
}

int16_t rmec_motor_current(rmec_motor_pid_t *pid, int16_t target_rpm, int16_t measured_rpm,
                           float dt, bool fresh)
{
    /* Bench limit is intentionally lower than the C620 wire-format limit. */
    return (int16_t)rmec_pid_step(pid, (float)target_rpm - (float)measured_rpm, dt, 2000.0f, fresh && dt <= 0.05f);
}
