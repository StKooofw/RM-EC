# UART V1

The UART component provides synchronous, byte-oriented I/O. Firmware composition receives a
statically bound instance from the BSP. The application includes `rmec_uart.h` and the BSP
instance header. The private H723 backend owns HAL. The board binding uses CMSIS pin and
peripheral identities.

UART V1 is the reference polling driver for RM-EC. It supports byte transfers with
finite deadlines in bare-metal foreground and FreeRTOS task contexts. The qualified
hardware profile is DM-MC02 REV V1.0, USART1, 115200 8N1, and same-board loopback
under FreeRTOS.

## Operations

Call `rmec_uart_init` after platform initialization and check its result before any transfer.
Repeated init returns `RMEC_ERROR_BUSY`. `rmec_uart_configure` changes a ready instance.
`rmec_uart_deinit` releases the pins and peripheral clocks. Both return `RMEC_ERROR_BUSY`
while a healthy transmitter has yet to complete. Retry from the same owner once the remaining bytes can drain.
Either call on an uninitialized instance returns `RMEC_ERROR_NOT_INITIALIZED`.
Successful reconfiguration discards unread RX data. A setup acknowledgement failure shuts
down the peripheral, reports `RMEC_UART_FAULTED`, and requires deinit before retry.
`rmec_uart_get_status` works before init in an allowed context. It reports the lifecycle,
the last non-empty transfer outcome, and the last non-empty RX fault mask. Rejected and
empty transfers preserve that history. Successful setup and deinit clear it.

The initial validation configuration is 115200 baud, 8 data bits, 1 stop bit, no parity, TX and RX.
The H723 backend accepts 7 or 8 payload bits, one or two stop bits, none/even/odd parity, and either
or both directions. A 9-bit payload requires a wider buffer API and returns `NOT_SUPPORTED`.
Zero baud, no enabled direction, or invalid enum values return `INVALID_PARAM`. The H723 backend
rejects unsupported dividers or a nominal baud error above 2%. In 7-bit mode the upper bit of a
buffer byte is ignored on TX and zero on RX.

The caller owns and preserves the buffer until return. Transfers of 0–256 bytes require a
non-null progress output that cannot alias the buffer or instance. The driver zeros that
output before checking the remaining arguments. A zero-length transfer allows a null buffer,
requires a ready instance and an allowed transfer context, and performs no byte I/O.
`RMEC_OK` means the requested bytes were accepted by TX or copied to the RX buffer. TX can
still be on the wire. On timeout or error, the count describes the completed prefix and the
rest of the RX buffer is preserved. A non-empty transfer on a disabled direction returns
`RMEC_ERROR_NOT_SUPPORTED`.

`RMEC_ERROR_TIMEOUT` means progress stopped at the deadline or the zero-wait probe found the
peripheral unready. RX faults report overrun, framing, noise, or parity as a mask with
`RMEC_ERROR_HARDWARE`. The H723 backend clears the flags and flushes unread FIFO data. The
owner may then retry or resynchronize its protocol. I/O faults leave the lifecycle ready.
If the peripheral or required time base is unavailable, check the platform and use
deinit/init to regain a configured instance. The UART driver returns local status for the
caller to handle or record in the System Core error manager.

If the clock, peripheral enable or requested direction is lost after setup, the F407
console TX and H723 USART1 byte probes return `RMEC_ERROR_HARDWARE` without counting
that byte. On H723 the probe also checks TEACK or REACK for the requested direction.
An asynchronous USART1 or UART5 receiver that loses REACK masks its interrupt and
reports a hardware gap, including any queued bytes discarded at the fault boundary.
The owner should deinitialize and initialize again. On MC02, the board selects
D2PCLK2 for the shared USART1/6/9/10 group. The driver rejects other sources and
remembers a detected source change until the instance is closed and reopened.

Both polling adapters check the configured PCLK2 frequency, baud divider, sampling
mode and frame settings before byte I/O. H723 also checks the USART prescaler.
A detected mismatch prevents further byte transfers even if the setting is restored.
Close and reopen the instance to discard stale data. Changes between checks can go undetected.

The polling adapters verify GPIO clock access, alternate-function mode and routing for
each enabled pin at setup and for the requested direction before a byte transfer.
TX also requires push-pull drive. Board C checks USART6 CR3 against its reset configuration.
A detected routing fault blocks further bytes in that direction until fresh setup.
On H723 an RX-only routing fault leaves a healthy TX free to drain. A missing shared
GPIO clock prevents both directions from being verified. These checks cannot detect
an unplugged cable or prove the remote device received a frame.

If TX has accepted bytes since setup and the transmitter, line settings or clock are lost,
`rmec_uart_deinit` releases the resources and returns `RMEC_ERROR_HARDWARE`.
The instance is now uninitialized. Discard the interrupted transaction and
resynchronize with the peer. A healthy transmitter with TC clear still returns
`RMEC_ERROR_BUSY` and retains ownership. TC alone cannot prove peer reception.

## Timing and ownership

Each instance has one foreground or task owner. The owner serializes setup, reconfiguration,
TX, RX, status and teardown. A different owner can take over only after all calls return and
the handoff is externally synchronized. Same-instance concurrent calls are outside the API
contract. ISR and interrupt-masked calls are rejected, including zero-timeout I/O.

Timeout 0 repeats immediate probes while each one progresses and returns at the first
not-ready result. A positive timeout of 1–1000 ms uses one deadline for the full transfer.

The Board C TX console polls USART6. Positive timeouts use the millisecond HAL
tick scaled to microseconds and require TIM7, its update interrupt and its NVIC
line to be enabled. The RTOS port supplies this tick through TIM7. If any of
these prerequisites is disabled, a timed transfer returns `RMEC_ERROR_NOT_SUPPORTED`.
Zero-timeout probes do not require TIM7.

DM-MC02 measures elapsed time by unsigned subtraction of a free-running 1 MHz TIM5 count.
Hardware timer quantization is nominally 1 µs. The deadline is checked before each positive-timeout
byte probe. The count wraps approximately every 71.6 minutes. The modulo comparison assumes the
call is observed again within one full timer cycle. Bare-metal actively polls. RTOS yields via
`vTaskDelay(1)` on each unavailable-byte poll, then checks the same hardware deadline. Return
can lag the deadline by a scheduler tick and any additional scheduling delay. RTOS operations
require the scheduler running for I/O. A suspended scheduler is rejected with
`RMEC_ERROR_BUSY`. Setup is allowed after platform initialization and before scheduler
startup. TIM5 supplies the timeout in both modes independently of HAL Tick. RTOS I/O still
requires an enabled, advancing kernel SysTick. Keep the timer and UART configuration and
clocks active for each operation.

A positive-timeout transfer returns `RMEC_ERROR_HARDWARE` if the deadline clock
stops advancing while byte probes stay busy. The H723 RTOS port checks for
progress over two consecutive one-tick waits. Bare polling and Board C allow
100000 consecutive waits without a clock change. The progress count still
identifies the accepted prefix. This check requires control to return from
each wait and cannot detect a scheduler that never wakes the caller.

The FIFO and one-tick polling are suited to short bursts. Sustained 115200 RX can outrun
the FIFO while a task sleeps. The application must keep traffic within the qualified profile.

## DM-MC02 Validation

Build the existing `dmmc02-debug`, `dmmc02-release`, `dmmc02-rtos-debug`, or
`dmmc02-rtos-release` preset in a separate binary directory with
`-DRMEC_DMMC02_UART_DIAGNOSTIC=ON`. The resulting ELF, HEX and MAP have a `_uart` suffix.
The existing normal and FPU builds leave the option off.

```powershell
cmake --preset dmmc02-rtos-debug -B out/build/dmmc02-rtos-uart-debug -DRMEC_DMMC02_UART_DIAGNOSTIC=ON
cmake --build out/build/dmmc02-rtos-uart-debug
ctest --preset host-debug --output-on-failure
```

USART1 uses PA9 TX and PA10 RX, both AF7, with D2PCLK2. TIM5 is reserved for the diagnostic
instance and requires APB1 `/1`. The firmware owner also reserves both GPIO pins and the
USART kernel clock configuration for the duration of the binding. USART1 and TIM5 are reset
and clocked by the platform adapter. Initial setup returns `RMEC_ERROR_BUSY` if either
peripheral clock is already enabled. A failed hardware setup releases its resources
before returning. Deinitializing that faulted instance only clears its software state.
On the verified REV V1.0 board, with the yellow XT30
below P10 as in the reference photo, the three positions from top to bottom are GND,
PA10 RX, and PA9 TX. The REV V1.0 silkscreen and schematic agree. The V1.1 manual table
lists a conflicting order.

After validated Sector 0 backup and candidate programming, select diagnostic command `1`
for disconnected RX timeout (RX-only with an internal pull-up), or `2` for a confirmed
TX-to-RX loopback. Set `rmec_uart_validation_command` through the debugger and let the core run.
The diagnostic result records progress, counts and elapsed HAL milliseconds. In the RTOS build
the normal Bootstrap and Idle diagnostics remain available alongside the single UART task.
Reset between modes. Archive scope/logic-analyzer evidence for timing and return to the normal
RTOS Debug image after running the candidates.

Phase 07.3T qualified same-board data integrity, no-data and partial RX timeouts,
ORE reporting with subsequent recovery, and RTOS blocking and progress. External UART
peers, instrument measurements of electrical levels or waveforms, bare-metal hardware
loopback, other baud rates or frame formats, and gap-free full-rate traffic are NOT TESTED.
Bound checks and counter wraparound are covered by native tests.
