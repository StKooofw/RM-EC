#include "rmec_system.h"

bool rmec_bmi088_example_create_task(void);

static rmec_status_t create_tasks(void *context)
{
    (void)context;
    return rmec_bmi088_example_create_task() ? RMEC_OK : RMEC_ERROR_INTERNAL;
}

const rmec_system_application_t rmec_application = {.create_task = create_tasks};
