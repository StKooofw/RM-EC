#include "rmec_system.h"

rmec_status_t rmec_i2c_starter_create_task(void *context);

const rmec_system_application_t rmec_application = {
    .create_task = rmec_i2c_starter_create_task,
};
