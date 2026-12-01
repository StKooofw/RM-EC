#ifndef RMEC_TOPIC_STARTUP_MOCK_HAL_H
#define RMEC_TOPIC_STARTUP_MOCK_HAL_H

#include <stdint.h>

typedef struct {
    unsigned int PLLState, PLLSource, PLLM, PLLN, PLLP, PLLQ;
} RCC_PLLInitTypeDef;

typedef struct {
    unsigned int OscillatorType, HSEState;
    RCC_PLLInitTypeDef PLL;
} RCC_OscInitTypeDef;

typedef struct {
    unsigned int ClockType, SYSCLKSource, AHBCLKDivider, APB1CLKDivider, APB2CLKDivider;
} RCC_ClkInitTypeDef;

typedef struct {
    uint32_t APB1ENR, AHB1ENR;
} RCC_TypeDef;

enum {
    HAL_OK, TICK_INT_PRIORITY, PWR_REGULATOR_VOLTAGE_SCALE1,
    RCC_OSCILLATORTYPE_HSE, RCC_HSE_ON, RCC_PLL_ON, RCC_PLLSOURCE_HSE, RCC_PLLP_DIV2,
    RCC_SYSCLKSOURCE_PLLCLK, RCC_SYSCLK_DIV1, RCC_HCLK_DIV4, RCC_HCLK_DIV2, FLASH_LATENCY_5,
};
enum {
    RCC_CLOCKTYPE_SYSCLK = 1U, RCC_CLOCKTYPE_HCLK = 2U,
    RCC_CLOCKTYPE_PCLK1 = 4U, RCC_CLOCKTYPE_PCLK2 = 8U,
    RCC_APB1ENR_I2C3EN = 1U << 23, RCC_AHB1ENR_GPIOAEN = 1U, RCC_AHB1ENR_GPIOCEN = 4U,
};

static RCC_TypeDef mock_rcc;
#define RCC (&mock_rcc)
#define SystemCoreClock 168000000U
#define __HAL_RCC_PWR_CLK_ENABLE() ((void)0)
#define __HAL_PWR_VOLTAGESCALING_CONFIG(scale) ((void)(scale))

static inline uint32_t __get_IPSR(void) { return 0U; }
static inline uint32_t __get_PRIMASK(void) { return 0U; }
static inline void __disable_irq(void) {}
static inline void __set_PRIMASK(uint32_t mask) { (void)mask; }
static inline int HAL_Init(void) { return HAL_OK; }
static inline int HAL_InitTick(unsigned int priority) { (void)priority; return HAL_OK; }
static inline uint32_t HAL_GetTick(void) { return 0U; }
static inline uint32_t HAL_RCC_GetPCLK1Freq(void) { return 42000000U; }
static inline int HAL_RCC_OscConfig(const RCC_OscInitTypeDef *config)
{
    (void)config;
    return HAL_OK;
}
static inline int HAL_RCC_ClockConfig(const RCC_ClkInitTypeDef *config, unsigned int latency)
{
    (void)config;
    (void)latency;
    return HAL_OK;
}

#endif
