#include "FreeRTOS.h"
#include "task.h"
#include "rmec_system.h"

#if defined(STM32F407xx)
#include "board_c_diagnostics.h"
#include "board_c_i2c.h"
#include "rmec_ist8310.h"
static rmec_i2c_t *const bus = &board_c_i2c3;
static const rmec_i2c_config_t config = {.scl_hz = 400000U};
static void delay_ms(uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms)); }
static const rmec_time_source_t timebase = {.delay_ms = delay_ms};
#define read_identity rmec_ist8310_read_id
enum { EXPECTED_ID = RMEC_IST8310_WHO_AM_I };
#elif defined(STM32H723xx)
#include "dmmc02_i2c.h"
#include "rmec_vl53l0x.h"
static rmec_i2c_t *const bus = &dmmc02_i2c2;
static const rmec_i2c_config_t config = {.scl_hz = 100000U};
#define read_identity rmec_vl53l0x_read_id
enum { EXPECTED_ID = RMEC_VL53L0X_MODEL_ID };
#else
#error "Provide an I2C device binding for this board"
#endif

static StaticTask_t storage;
_Alignas(portBYTE_ALIGNMENT) static StackType_t stack[320];
volatile struct {
    rmec_status_t init, read, release;
    rmec_i2c_result_t io;
    uint8_t id;
    bool matched, done;
} rmec_device_id = {.init = RMEC_ERROR_NOT_INITIALIZED, .read = RMEC_ERROR_NOT_INITIALIZED,
                    .release = RMEC_ERROR_NOT_INITIALIZED};

static void run(void *context)
{
    (void)context;
    rmec_device_id.init = rmec_i2c_init(bus, &config);
    if (rmec_device_id.init == RMEC_OK) {
#if defined(STM32F407xx)
        board_c_ist8310_reset(&timebase);
#endif
        uint8_t id;
        rmec_i2c_result_t io;
        rmec_device_id.read = read_identity(bus, &id, 10U, &io);
        rmec_device_id.io = io;
        if (rmec_device_id.read == RMEC_OK) {
            rmec_device_id.id = id;
            rmec_device_id.matched = id == EXPECTED_ID;
        }
        rmec_device_id.release = rmec_i2c_deinit(bus);
    }
    rmec_device_id.done = true;
    for (;;) { vTaskDelay(pdMS_TO_TICKS(1000U)); }
}

static rmec_status_t create_task(void *context)
{
    return xTaskCreateStatic(run, "I2C identity", 320U, context, 1U, stack, &storage) != NULL
               ? RMEC_OK : RMEC_ERROR_INTERNAL;
}

const rmec_system_application_t rmec_application = {.create_task = create_task};
