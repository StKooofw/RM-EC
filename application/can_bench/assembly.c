#include "assembly.h"
#include <stdbool.h>
bool rmec_can_bench_create_task(void);
static rmec_status_t create_can_bench(void *context)
{
    (void)context;
    return rmec_can_bench_create_task() ? RMEC_OK : RMEC_ERROR_INTERNAL;
}
const rmec_system_application_t rmec_can_bench_application = {
    .create_task = create_can_bench,
};
