#include "rmec_services.h"

static bool configured(const rmec_motor_service_t *service, unsigned int id)
{
    return id >= 1U && id <= (service->gm6020 ? 7U : 8U) &&
           (service->configured & (1U << (id - 1U))) != 0U;
}

void rmec_motor_poll(rmec_motor_service_t *service, uint32_t now, uint32_t timeout,
                     bool transport_lost, rmec_event_log_t *log)
{
    for (unsigned int i = 0; i < 8U; ++i) {
        rmec_daemon_poll(&service->watchdogs[i], now, timeout, transport_lost, (uint16_t)(i + 1U), log);
        if (service->watchdogs[i].state != RMEC_LINK_ONLINE) { service->requests[i] = 0; }
    }
}

bool rmec_motor_receive(rmec_motor_service_t *service, const rmec_can_frame_t *frame,
                        uint32_t now, rmec_event_log_t *log)
{
    const unsigned int base = service->gm6020 ? 0x204U : 0x200U;
    if (frame->id <= base || !configured(service, frame->id - base)) { return false; }
    const uint8_t id = (uint8_t)(frame->id - base);
    rmec_dji_feedback_t *feedback = &service->feedback[id - 1U];
    if (!(service->gm6020 ? rmec_gm6020_feedback(frame, id, feedback) : rmec_dji_feedback(frame, id, feedback))) {
        return false;
    }
    if (!service->gm6020 && service->models[id - 1U] == RMEC_DJI_C610) { feedback->temperature = 0; }
    rmec_daemon_feed(&service->watchdogs[id - 1U], now, id, log);
    return true;
}

bool rmec_motor_request(rmec_motor_service_t *service, uint8_t id, int16_t command)
{
    if (!configured(service, id) || service->watchdogs[id - 1U].state != RMEC_LINK_ONLINE) { return false; }
    service->requests[id - 1U] = command;
    return true;
}

bool rmec_motor_group(const rmec_motor_service_t *service, uint8_t first_id,
                      bool enabled, rmec_can_frame_t *frame)
{
    if (first_id != 1U && first_id != 5U) { return false; }
    int16_t commands[4] = {0};
    for (unsigned int i = 0; i < 4U; ++i) {
        const unsigned int id = first_id + i;
        if (enabled && configured(service, id) && service->watchdogs[id - 1U].state == RMEC_LINK_ONLINE) {
            commands[i] = service->requests[id - 1U];
        }
    }
    return service->gm6020 ? rmec_gm6020_voltage(first_id, commands, frame) :
                             rmec_dji_group_command(first_id, &service->models[first_id - 1U], commands, frame);
}
