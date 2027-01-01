#ifndef RMEC_UART_ASYNC_BACKEND_H
#define RMEC_UART_ASYNC_BACKEND_H

#include "rmec_uart_async.h"

/* Private to BSP/platform. Use a single zero-initialized claim per physical USART,
 * shared by every async binding for that USART, across directions. Other users
 * of that USART require BSP arbitration as well, including synchronous V1.
 * Keep a claimed instance at its original address. Never copy its live state
 * or dispatch an IRQ through another descriptor sharing its RX storage. */
typedef struct {
    const void *owner;
} rmec_uart_async_claim_t;

typedef struct {
    rmec_status_t (*context_status)(bool needs_active_scheduler);
    uintptr_t (*enter_critical)(void);
    void (*exit_critical)(uintptr_t previous_mask);
    uint32_t (*now_ms)(const void *hardware);

    /* Configure with interrupts and directions disabled. On an ordinary failure,
     * roll back everything this call acquired. Return HARDWARE when residual
     * ownership or uncertain hardware state requires stop/release to recover. */
    rmec_status_t (*configure)(const void *hardware, const rmec_uart_async_profile_t *profile);
    /* Clear stale hardware data, flags and NVIC pending, then prepare RX with
     * the IRQ masked. An ordinary failure leaves hardware stopped. */
    rmec_status_t (*prepare_rx)(const void *hardware);
    /* Infallible unmask after RUNNING publication. An IRQ can run immediately. */
    void (*enable_irq)(const void *hardware);
    /* Both operations mask this USART IRQ first. stop is retryable after a
     * fault and keeps the hardware leases. release also isolates the port,
     * cleans its resources and releases hardware leases. Return OK only when
     * the requested operation fully completed. Failed release is retryable. */
    rmec_status_t (*stop)(const void *hardware);
    rmec_status_t (*release)(const void *hardware);
    /* Optional bounded check before the first pop, with IRQs masked. On
     * failure mask this port, set the fault timestamp and return false. */
    bool (*check_rx)(const void *hardware, uint32_t *fault_ms);
    /* Optional bounded, non-consuming FIFO observation while RUNNING with IRQs masked. */
    bool (*rx_fifo_pending)(const void *hardware);
} rmec_uart_async_backend_t;

typedef struct {
    const rmec_uart_async_backend_t *backend;
    const void *hardware;
    rmec_uart_async_claim_t *claim;
    rmec_uart_async_capabilities_t capabilities;
} rmec_uart_async_binding_t;

typedef struct {
    uint32_t timestamp_ms;
    uint8_t byte;
    bool idle;
} rmec_uart_async_rx_slot_t;

/* Initialize binding, rx_slots and rx_capacity (usable slots). Each instance has
 * dedicated storage. Keep all other fields zero initially and private afterward.
 * Each critical pair is a common IRQ exclusion and compiler ordering boundary
 * for the target core, and restores its prior mask. No backend callback apart
 * from check_rx, rx_fifo_pending and the critical pair runs inside the critical sections.
 * Context rejects ISR, a pre-existing interrupt mask and suspended scheduling.
 * start/drain also require active scheduling in an RTOS image. The BSP validates
 * the clock is ready before start and supplies ISR timestamps in the same epoch
 * as now_ms. */
struct rmec_uart_async {
    const rmec_uart_async_binding_t *binding;
    rmec_uart_async_rx_slot_t *rx_slots;
    uint32_t rx_capacity;
    rmec_uart_async_profile_t profile;
    rmec_uart_async_status_t status;
    rmec_uart_async_event_t gap;
    uint32_t rx_read;
    uint32_t rx_write;
    uint32_t rx_events;
    uint32_t rx_bytes;
    bool gap_pending;
};

/* One ISR producer per instance. The backend clears hardware flags and submits
 * only trustworthy, ordered DATA/IDLE. On a line error or ambiguous ordering,
 * submit GAP with a nonzero line/ambiguity reason and the number of known bytes
 * discarded by the backend. Set unknown_loss if further bytes could be missing.
 * The common layer adds its own queued DATA to the loss count. Mask the USART
 * IRQ before reporting a terminal fault. Duplicate reports and late pending
 * IRQs after RUNNING ends have no effect. reasons can be zero for a terminal
 * fault with no additional line reason. */
void rmec_uart_async_isr_data(rmec_uart_async_t *uart, uint8_t byte, uint32_t timestamp_ms);
void rmec_uart_async_isr_idle(rmec_uart_async_t *uart, uint32_t timestamp_ms);
void rmec_uart_async_isr_gap(rmec_uart_async_t *uart, uint32_t reasons, uint32_t known_dropped,
                            bool unknown_loss, uint32_t timestamp_ms);
void rmec_uart_async_isr_fault(rmec_uart_async_t *uart, uint32_t reasons, uint32_t known_dropped,
                              bool unknown_loss, uint32_t timestamp_ms);

#endif
