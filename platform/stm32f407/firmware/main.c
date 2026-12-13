#include "rmec_error_lock.h"
#include "rmec_system.h"
#include "stm32f4xx_hal.h"

#include <stddef.h>

#ifdef RMEC_BOARD_C_RTOS
#include "board_c_rtos.h"
#endif
#ifdef RMEC_BOARD_C_RGB_DIAGNOSTIC
#include "board_c_rgb_observe.h"
#endif
#ifdef RMEC_APPLICATION_GPIO
#include "board_c_io.h"
#endif

#if defined(RMEC_CUSTOM_APPLICATION)
extern const rmec_system_application_t rmec_application;
#elif defined(RMEC_WHEELED_ROBOT)
#include "wheeled/assembly.h"
#ifdef RMEC_BMI088_EXAMPLE
bool rmec_bmi088_example_create_task(void);
#endif

static rmec_status_t create_wheeled_robot_task(void *context)
{
    (void)context;
#ifdef RMEC_BMI088_EXAMPLE
    if (!rmec_bmi088_example_create_task()) {
        return RMEC_ERROR_INTERNAL;
    }
#endif
    return rmec_wheeled_robot_create_task() ? RMEC_OK : RMEC_ERROR_INTERNAL;
}

static const rmec_system_application_t application = {
    .create_task = create_wheeled_robot_task,
};
#elif defined(RMEC_CAN_BENCH)
#include "assembly.h"
#elif defined(RMEC_TOPIC_BOARD_BENCH)
bool rmec_topic_board_create(void);
#elif defined(RMEC_SYSTEM_CORE_ISOLATED_INFRA)
bool rmec_infra_create_task(void);
#elif defined(RMEC_SYSTEM_CORE_ISOLATED_BMI088)
bool rmec_bmi088_example_create_task(void);
#endif

#ifdef RMEC_BOARD_C_IST8310_DIAGNOSTIC
void board_c_ist8310_diagnostic(void);
#endif

enum { CORE_HZ = 168000000U, PCLK1_HZ = 42000000U };

static rmec_system_t system_state;
volatile rmec_status_t board_c_startup_status;
volatile rmec_system_state_t board_c_lifecycle;
volatile uint32_t board_c_heartbeat;

const rmec_time_source_t board_c_platform_time = {
    .now_ms = HAL_GetTick,
#ifdef RMEC_BOARD_C_RTOS
    .delay_ms = board_c_rtos_delay,
#else
    .delay_ms = HAL_Delay,
#endif
};

void _init(void)
{
}

#ifndef RMEC_BOARD_C_RTOS
void SysTick_Handler(void)
{
    HAL_IncTick();
}
#endif

bool rmec_error_lock_enter(uint32_t *previous_state)
{
    if (__get_IPSR() != 0U) {
        return false;
    }
    *previous_state = __get_PRIMASK();
    __disable_irq();
    return true;
}

void rmec_error_lock_leave(uint32_t previous_state)
{
    __set_PRIMASK(previous_state);
}

static rmec_status_t platform_init(void)
{
    if (HAL_Init() != HAL_OK ||
        HAL_InitTick(TICK_INT_PRIORITY) != HAL_OK) {
        return RMEC_ERROR_HARDWARE;
    }
    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);
    RCC_OscInitTypeDef oscillator = {
        .OscillatorType = RCC_OSCILLATORTYPE_HSE,
        .HSEState = RCC_HSE_ON,
        .PLL = {
            .PLLState = RCC_PLL_ON, .PLLSource = RCC_PLLSOURCE_HSE,
            .PLLM = 6U, .PLLN = 168U, .PLLP = RCC_PLLP_DIV2, .PLLQ = 4U,
        },
    };
    RCC_ClkInitTypeDef clocks = {
        .ClockType = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
                     RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2,
        .SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK,
        .AHBCLKDivider = RCC_SYSCLK_DIV1,
        .APB1CLKDivider = RCC_HCLK_DIV4,
        .APB2CLKDivider = RCC_HCLK_DIV2,
    };
    if (HAL_RCC_OscConfig(&oscillator) != HAL_OK ||
        HAL_RCC_ClockConfig(&clocks, FLASH_LATENCY_5) != HAL_OK ||
        SystemCoreClock != CORE_HZ || HAL_RCC_GetPCLK1Freq() != PCLK1_HZ) {
        return RMEC_ERROR_HARDWARE;
    }
    return RMEC_OK;
}

static rmec_status_t board_init(void)
{
    /* The readiness image reserves the I2C pins and leaves them in reset mode. */
    const rmec_status_t status =
        (RCC->APB1ENR & RCC_APB1ENR_I2C3EN) == 0U &&
        (RCC->AHB1ENR & (RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOCEN)) == 0U ?
            RMEC_OK : RMEC_ERROR_BUSY;
#ifdef RMEC_APPLICATION_GPIO
    if (status == RMEC_OK) {
        return board_c_user_key_init();
    }
#endif
    return status;
}

static const rmec_board_info_t board_info = {
    .name = "RoboMaster Board C",
    .revision = "unverified",
    .mcu = "STM32F407IGHx",
    .debug_transport = "SWD",
    .flash_size_bytes = 1024U * 1024U,
};

static const rmec_board_t board = { .info = &board_info, .init = board_init };
static const rmec_system_config_t system_config = {
    .platform_init = platform_init,
    .board = &board,
    .time = &board_c_platform_time,
};

int main(void)
{
    rmec_status_t status = rmec_system_init(&system_state, &system_config);
#ifdef RMEC_BOARD_C_RTOS
#if defined(RMEC_CUSTOM_APPLICATION)
    board_c_rtos_start(&system_state, status, &rmec_application, NULL);
#elif defined(RMEC_WHEELED_ROBOT)
    board_c_rtos_start(&system_state, status, &application, NULL);
#elif defined(RMEC_CAN_BENCH)
    board_c_rtos_start(&system_state, status, &rmec_can_bench_application, NULL);
#elif defined(RMEC_TOPIC_BOARD_BENCH)
    board_c_rtos_start(&system_state, status, NULL, rmec_topic_board_create);
#elif defined(RMEC_SYSTEM_CORE_ISOLATED_INFRA)
    board_c_rtos_start(&system_state, status, NULL, rmec_infra_create_task);
#elif defined(RMEC_SYSTEM_CORE_ISOLATED_BMI088)
    board_c_rtos_start(&system_state, status, NULL, rmec_bmi088_example_create_task);
#else
    board_c_rtos_start(&system_state, status, NULL, NULL);
#endif
#else
    if (status == RMEC_OK) {
        status = rmec_system_start(&system_state);
    }
    board_c_startup_status = status;
    board_c_lifecycle = rmec_system_get_state(&system_state);
    if (status != RMEC_OK) {
        __disable_irq();
        for (;;) {
            __WFI();
        }
    }
#ifdef RMEC_BOARD_C_IST8310_DIAGNOSTIC
    board_c_ist8310_diagnostic();
#endif
#ifdef RMEC_BOARD_C_RGB_DIAGNOSTIC
    board_c_rgb_observe();
#endif
#ifdef RMEC_ADC_BENCH
    extern void rmec_adc_observe(void);
    rmec_adc_observe();
#endif
    for (;;) {
        rmec_delay_ms(system_config.time, 100U);
        ++board_c_heartbeat;
    }
#endif
}
