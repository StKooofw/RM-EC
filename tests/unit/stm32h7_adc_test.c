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
void rmec_adc_observe(void);
mock_rcc_t mock_rcc = {.AHB1ENR = 1U, .AHB1RSTR = 1U};
mock_adc_common_t mock_adc_common;
GPIO_TypeDef mock_gpioa, mock_gpioc;
static ADC_TypeDef adc;
static bool stall_calibration, stall_ready;
static bool fail_first_start, stall_conversion, stall_stop;
static unsigned int stop_polls;
static unsigned int clock_acquires, clock_releases, resets, register_accesses, conversions;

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
    if ((adc.CR & ADC_CR_ADSTP) != 0U && ++stop_polls >= 3U && !stall_stop) {
        adc.CR &= ~(ADC_CR_ADSTP | ADC_CR_ADSTART);
    }
    if ((adc.CR & ADC_CR_ADSTART) != 0U && stall_conversion) {
        adc.ISR &= ~ADC_ISR_EOC;
    }
    if ((adc.CR & ADC_CR_ADSTART) != 0U && !stall_conversion) {
        const unsigned int channel = adc.SQR1 >> ADC_SQR1_SQ1_Pos;
        CHECK(channel == (conversions % 2U == 0U ? 4U : 19U));
        ++conversions;
        adc.DR = channel;
        adc.ISR |= ADC_ISR_EOC;
        adc.CR &= ~ADC_CR_ADSTART;
    }
    return &adc;
}

void mock_adc_clock_enable(void)
{
    CHECK((RCC->AHB1ENR & RCC_AHB1ENR_ADC12EN) == 0U);
    RCC->AHB1ENR |= RCC_AHB1ENR_ADC12EN;
    ++clock_acquires;
    if (fail_first_start) { stall_calibration = clock_acquires == 1U; }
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

void HAL_GPIO_Init(GPIO_TypeDef *port, const GPIO_InitTypeDef *pins)
{
    CHECK(adc.CR == (ADC_CR_ADVREGEN | ADC_CR_ADEN) && (adc.ISR & ADC_ISR_ADRDY) != 0U);
    CHECK(pins->Mode == GPIO_MODE_ANALOG && pins->Pull == GPIO_NOPULL);
    port->configured |= pins->Pin;
}

static void check_observe(const char *scenario)
{
    fail_first_start = strcmp(scenario, "observe_retry") == 0;
    stall_ready = strcmp(scenario, "observe_timeout") == 0;
    if (!fail_first_start && !stall_ready) { RCC->AHB1ENR |= RCC_AHB1ENR_ADC12EN; }

    rmec_adc_observe();

    CHECK(clock_acquires == (fail_first_start || stall_ready ? 2U : 0U));
    CHECK(clock_releases == (fail_first_start ? 1U : stall_ready ? 2U : 0U));
    CHECK(resets == clock_releases && RCC->AHB1RSTR == 1U);
    CHECK(mock_gpioa.configured == (fail_first_start ? GPIO_PIN_5 : 0U));
    CHECK(mock_gpioc.configured == (fail_first_start ? GPIO_PIN_4 : 0U));
    CHECK(conversions == (fail_first_start ? 64U : 0U));
    CHECK(RCC->AHB1ENR == (1U | (stall_ready ? 0U : RCC_AHB1ENR_ADC12EN)));
    if (!fail_first_start && !stall_ready) { CHECK(register_accesses == 0U); }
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

static void check_conversion_timeout(bool stop_fails)
{
    check_success();
    stall_conversion = true;
    stall_stop = stop_fails;
    uint16_t raw = 0xbeefU;
    CHECK(stm32h7_adc1.read(0U, &raw) == (stop_fails ? RMEC_ERROR_HARDWARE : RMEC_ERROR_TIMEOUT));
    CHECK(raw == 0xbeefU && stop_polls >= 3U);
    CHECK(clock_acquires == 1U && clock_releases == 0U && resets == 0U);
    if (stop_fails) {
        CHECK(stm32h7_adc1.read(1U, &raw) == RMEC_ERROR_BUSY && raw == 0xbeefU);
        CHECK(adc.SQR1 == (4U << ADC_SQR1_SQ1_Pos));
        stall_stop = false;
        (void)mock_adc1(); /* The pending stop completes before a later read. */
    }
    CHECK((adc.CR & (ADC_CR_ADSTART | ADC_CR_ADSTP)) == 0U);
    stall_conversion = false;
    CHECK(stm32h7_adc1.read(0U, &raw) == RMEC_OK && raw == 4U);
    CHECK(stm32h7_adc1.read(1U, &raw) == RMEC_OK && raw == 19U);
    CHECK(conversions == 2U && resets == 0U && clock_releases == 0U);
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
    } else if (strcmp(argv[1], "conversion_stop") == 0 || strcmp(argv[1], "conversion_stop_timeout") == 0) {
        check_conversion_timeout(strcmp(argv[1], "conversion_stop_timeout") == 0);
    } else if (strcmp(argv[1], "external_owner") == 0) {
        check_external_owner();
    } else if (strcmp(argv[1], "repeated_failures") == 0) {
        check_timeout(true);
        check_timeout(false);
        check_timeout(true);
        check_success();
    } else if (strcmp(argv[1], "observe_retry") == 0 || strcmp(argv[1], "observe_timeout") == 0 ||
               strcmp(argv[1], "observe_busy") == 0) {
        check_observe(argv[1]);
    } else {
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
