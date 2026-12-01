#ifndef RMEC_SERVICES_H
#define RMEC_SERVICES_H
#include "rmec_common_services.h"
#include "rmec_dji_motor.h"

/* One static service per bus. Configure masks/models before use. A GM6020 bus
 * uses legacy voltage commands and IDs 1..7. Otherwise use C610/C620 IDs 1..8. */
typedef struct {
    rmec_dji_model_t models[8];
    rmec_dji_feedback_t feedback[8];
    rmec_daemon_t watchdogs[8];
    int16_t requests[8];
    uint8_t configured;
    bool gm6020;
} rmec_motor_service_t;
/* Poll before RX and each control cycle. A recovered device requires a new request. */
void rmec_motor_poll(rmec_motor_service_t *service, uint32_t now, uint32_t timeout,
                     bool transport_lost, rmec_event_log_t *log);
bool rmec_motor_receive(rmec_motor_service_t *service, const rmec_can_frame_t *frame,
                        uint32_t now, rmec_event_log_t *log);
bool rmec_motor_request(rmec_motor_service_t *service, uint8_t id, int16_t command);
bool rmec_motor_group(const rmec_motor_service_t *service, uint8_t first_id,
                      bool enabled, rmec_can_frame_t *frame);
#endif
