#include "stm32h7_uart_async.h"
#include "stm32h7xx_hal.h"

#ifdef RMEC_DMMC02_RTOS
#include "task.h"
BaseType_t xTaskGetSchedulerState(void) { return taskSCHEDULER_RUNNING; }
#endif

USART_TypeDef mock_uart5;
USART_TypeDef mock_usart1;
GPIO_TypeDef mock_gpiod;
GPIO_TypeDef mock_gpioa;
RCC_TypeDef mock_rcc;
SysTick_Type mock_systick;
TIM_TypeDef mock_tim23;
uint32_t uart_dmmc02_mock_tick = 1234U;

static uint32_t ipsr;
static uint32_t primask;
static uint32_t enabled_irqs[TIM23_IRQn + 1U];
static uint32_t pending_irqs[TIM23_IRQn + 1U];
static uint32_t priorities[TIM23_IRQn + 1U];
static void (*irq_enable_hook)(IRQn_Type irq);
static bool acknowledge_configured_rx;
static void (*refill_fifo)(void);

void uart_dmmc02_set_refill_hook(void (*hook)(void)) { refill_fifo = hook; }

uint32_t uart_dmmc02_read_reg(volatile uint32_t *reg) {
  const uint32_t value = *reg;
  if (reg == &mock_usart1.RDR && (mock_usart1.CR1 & USART_CR1_FIFOEN)) {
    mock_usart1.ISR &= ~USART_ISR_RXNE_RXFNE;
    if (refill_fifo != NULL) { refill_fifo(); }
  }
  return value;
}

typedef struct {
  GPIO_TypeDef *port;
  GPIO_InitTypeDef config;
} gpio_record_t;

static gpio_record_t initialized_gpio;

void HAL_GPIO_Init(void *port, const GPIO_InitTypeDef *config) {
  if (acknowledge_configured_rx) {
    USART_TypeDef *uart = port == GPIOD ? UART5 : USART1;
    uart->ISR = USART_ISR_REACK;
  }
  initialized_gpio.port = port;
  initialized_gpio.config = *config;
  GPIO_TypeDef *gpio = port;
  uint32_t pin_number = 0U;
  while ((config->Pin & (1U << pin_number)) == 0U) {
    ++pin_number;
  }
  const uint32_t pin_shift = pin_number * 2U;
  const uint32_t af_index = pin_number / 8U;
  const uint32_t af_shift = (pin_number % 8U) * 4U;
  gpio->MODER = (gpio->MODER & ~(3U << pin_shift)) | (2U << pin_shift);
  gpio->PUPDR = (gpio->PUPDR & ~(3U << pin_shift)) |
                ((uint32_t)config->Pull << pin_shift);
  gpio->AFR[af_index] = (gpio->AFR[af_index] & ~(15U << af_shift)) |
                        (config->Alternate << af_shift);
}

void HAL_GPIO_DeInit(void *port, uint32_t pins) {
  GPIO_TypeDef *gpio = port;
  uint32_t pin_number = pins == GPIO_PIN_2 ? 2U : 10U;
  const uint32_t pin_shift = pin_number * 2U;
  const uint32_t af_index = pin_number / 8U;
  const uint32_t af_shift = (pin_number % 8U) * 4U;
  gpio->MODER &= ~(3U << pin_shift);
  gpio->PUPDR &= ~(3U << pin_shift);
  gpio->AFR[af_index] &= ~(15U << af_shift);
}

uint32_t HAL_RCC_GetPCLK1Freq(void) { return 64000000U; }
uint32_t HAL_RCC_GetPCLK2Freq(void) { return 64000000U; }
uint32_t HAL_GetTick(void) { return uart_dmmc02_mock_tick; }
uint32_t HAL_GetTickPrio(void) { return 5U; }
uint32_t __get_IPSR(void) { return ipsr; }
uint32_t __get_PRIMASK(void) { return primask; }
uint32_t __get_BASEPRI(void) { return 0U; }
uint32_t __get_FAULTMASK(void) { return 0U; }
void __disable_irq(void) { primask = 1U; }
void __set_PRIMASK(uint32_t value) { primask = value; }

void NVIC_SetPriority(IRQn_Type irq, uint32_t priority) {
  priorities[irq] = priority;
}

void NVIC_SetPendingIRQ(IRQn_Type irq) { pending_irqs[irq] = 1U; }

void NVIC_ClearPendingIRQ(IRQn_Type irq) { pending_irqs[irq] = 0U; }

void NVIC_EnableIRQ(IRQn_Type irq) {
  enabled_irqs[irq] = 1U;
  if (irq_enable_hook != NULL) {
    irq_enable_hook(irq);
  }
}

void NVIC_DisableIRQ(IRQn_Type irq) {
#ifdef RMEC_ROBOT_SERIAL_HOST
  USART_TypeDef *uart = irq == UART5_IRQn ? UART5 : USART1;
  if (enabled_irqs[irq]) { uart->ISR &= ~USART_ISR_REACK; }
#endif
  enabled_irqs[irq] = 0U;
}

uint32_t NVIC_GetEnableIRQ(IRQn_Type irq) { return enabled_irqs[irq]; }

GPIO_TypeDef *uart_dmmc02_last_gpio_port(void) { return initialized_gpio.port; }

const GPIO_InitTypeDef *uart_dmmc02_last_gpio_config(void) {
  return &initialized_gpio.config;
}

uint32_t uart_dmmc02_irq_priority(IRQn_Type irq) { return priorities[irq]; }

void uart_dmmc02_set_irq_pending(IRQn_Type irq) { pending_irqs[irq] = 1U; }

uint32_t uart_dmmc02_irq_pending(IRQn_Type irq) { return pending_irqs[irq]; }

void uart_dmmc02_set_irq_enable_hook(void (*hook)(IRQn_Type irq)) {
  irq_enable_hook = hook;
}

void uart_dmmc02_acknowledge_configured_rx(bool enable) {
  acknowledge_configured_rx = enable;
}
