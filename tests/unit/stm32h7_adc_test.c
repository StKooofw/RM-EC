#include "rmec_adc.h"
#include "stm32h7xx_hal.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #test); exit(EXIT_FAILURE); \
} } while (0)

extern const rmec_adc_port_t stm32h7_adc1;
mock_rcc_t mock_rcc = {.AHB1ENR = 1U, .AHB1RSTR = 1U};
mock_adc_common_t mock_adc_common;
static ADC_TypeDef adc;
static bool stall_calibration, stall_ready;
static unsigned int clock_acquires, clock_releases, resets, register_accesses;

ADC_TypeDef *mock_adc1(void)
{
    CHECK((RCC->AHB1ENR & RCC_AHB1ENR_ADC12EN) != 0U);
    ++register_accesses;
    if ((adc.CR & ADC_CR_ADCAL) && !stall_calibration) {
        adc.CR &= ~ADC_CR_ADCAL;
    }
    /* ISR is write-one-to-clear. Clear the initial ADRDY write before ADEN. */
    if ((adc.CR & ADC_CR_ADEN) == 0U) {
        adc.ISR &= ~ADC_ISR_ADRDY;
    } else if (!stall_ready) {
        adc.ISR |= ADC_ISR_ADRDY;
    }
    return &adc;
}

void mock_adc_clock_enable(void)
{
    CHECK((RCC->AHB1ENR & RCC_AHB1ENR_ADC12EN) == 0U);
    RCC->AHB1ENR |= RCC_AHB1ENR_ADC12EN;
    ++clock_acquires;
}

void mock_adc_force_reset(void)
{
    CHECK((RCC->AHB1ENR & RCC_AHB1ENR_ADC12EN) != 0U);
    CHECK((RCC->AHB1RSTR & RCC_AHB1RSTR_ADC12RST) == 0U);
    RCC->AHB1RSTR |= RCC_AHB1RSTR_ADC12RST;
    adc = (ADC_TypeDef){0};
    ADC12_COMMON->CCR = 0U;
    ++resets;
}

void mock_adc_release_reset(void)
{
    CHECK((RCC->AHB1RSTR & RCC_AHB1RSTR_ADC12RST) != 0U);
    RCC->AHB1RSTR &= ~RCC_AHB1RSTR_ADC12RST;
}

void mock_adc_clock_disable(void)
{
    CHECK((RCC->AHB1RSTR & RCC_AHB1RSTR_ADC12RST) == 0U);
    CHECK((RCC->AHB1ENR & RCC_AHB1ENR_ADC12EN) != 0U);
    RCC->AHB1ENR &= ~RCC_AHB1ENR_ADC12EN;
    ++clock_releases;
}

void HAL_Delay(uint32_t ms)
{
    CHECK(ms == 1U && adc.CR == ADC_CR_ADVREGEN && ADC12_COMMON->CCR == ADC_CCR_CKMODE);
}

static void check_success(void)
{
    CHECK(stm32h7_adc1.start() == RMEC_OK);
    CHECK(RCC->AHB1ENR == (1U | RCC_AHB1ENR_ADC12EN));
    CHECK(RCC->AHB1RSTR == 1U && ADC12_COMMON->CCR == ADC_CCR_CKMODE);
    CHECK(adc.CR == (ADC_CR_ADVREGEN | ADC_CR_ADEN) && (adc.ISR & ADC_ISR_ADRDY));
    CHECK(adc.CFGR == 2U << ADC_CFGR_RES_Pos && adc.SMPR1 == 7U << 12U &&
          adc.SMPR2 == 7U << 27U && adc.PCSEL_RES0 == ((1U << 4U) | (1U << 19U)));
    const unsigned int accesses = register_accesses;
    CHECK(stm32h7_adc1.start() == RMEC_ERROR_BUSY && register_accesses == accesses);
    CHECK(clock_acquires == clock_releases + 1U && resets == clock_releases);
}

static void check_timeout(bool calibration)
{
    stall_calibration = calibration;
    stall_ready = !calibration;
    CHECK(stm32h7_adc1.start() == RMEC_ERROR_TIMEOUT);
    uint16_t value = 0x55U;
    CHECK(stm32h7_adc1.read(0U, &value) == RMEC_ERROR_NOT_INITIALIZED && value == 0x55U);
    CHECK(RCC->AHB1ENR == 1U && RCC->AHB1RSTR == 1U);
    CHECK(clock_acquires == clock_releases && resets == clock_acquires);
    CHECK(adc.CR == 0U && adc.ISR == 0U && ADC12_COMMON->CCR == 0U);
    stall_calibration = stall_ready = false;
}

static void check_external_owner(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_ADC12EN;
    ADC12_COMMON->CCR = 0x1234U;
    adc = (ADC_TypeDef){.CR = ADC_CR_ADEN, .ISR = ADC_ISR_ADRDY, .CFGR = 0x5678U};
    CHECK(stm32h7_adc1.start() == RMEC_ERROR_BUSY);
    CHECK(RCC->AHB1ENR == (1U | RCC_AHB1ENR_ADC12EN) && RCC->AHB1RSTR == 1U);
    CHECK(ADC12_COMMON->CCR == 0x1234U && adc.CR == ADC_CR_ADEN &&
          adc.ISR == ADC_ISR_ADRDY && adc.CFGR == 0x5678U);
    CHECK(clock_acquires == 0U && resets == 0U && clock_releases == 0U && register_accesses == 0U);
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    if (strcmp(argv[1], "success") == 0) {
        check_success();
    } else if (strcmp(argv[1], "calibration_timeout") == 0) {
        check_timeout(true);
        check_success();
    } else if (strcmp(argv[1], "ready_timeout") == 0) {
        check_timeout(false);
        check_success();
    } else if (strcmp(argv[1], "external_owner") == 0) {
        check_external_owner();
    } else if (strcmp(argv[1], "repeated_failures") == 0) {
        check_timeout(true);
        check_timeout(false);
        check_timeout(true);
        check_success();
    } else {
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
