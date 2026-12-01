#include "dmmc02_rtos.h"

#include <stddef.h>

#ifdef RMEC_WHEELED_ROBOT
#include "wheeled/assembly.h"

static rmec_status_t create_wheeled_robot_task(void *context)
{
    (void)context;
    return rmec_wheeled_robot_create_task() ? RMEC_OK : RMEC_ERROR_INTERNAL;
}

static const rmec_system_application_t robot_application = {
    .create_task = create_wheeled_robot_task,
};
#elif defined(RMEC_CAN_BENCH)
#include "assembly.h"
#endif

int main(void)
{
#ifdef RMEC_WHEELED_ROBOT
    dmmc02_rtos_start(&robot_application);
#elif defined(RMEC_CAN_BENCH)
    dmmc02_rtos_start(&rmec_can_bench_application);
#else
    dmmc02_rtos_start(NULL);
#endif
}
