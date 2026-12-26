# SPI V1

`rmec_spi.h` exposes `rmec_spi_init`, `rmec_spi_deinit` and `rmec_spi_transfer`. The BSP provides a static, opaque bus instance. V1 is a synchronous, polled, 8-bit MSB-first master. Device code owns chip select for the entire transaction, including setup, hold, recovery and release. It can keep CS asserted across calls when the device permits pauses between segments.

## API and transfers

Initialize with `rmec_spi_config_t`, selecting Mode 0–3 and a positive nominal SCK ceiling in hertz. The platform chooses the highest available nominal rate within the ceiling. A device with a strict electrical limit needs margin for clock tolerance. Each transfer accepts 0–256 bytes and a mandatory `completed` output separate from the buffers and bus instance.

| Buffer arguments | Behavior |
| --- | --- |
| TX and RX | Exchanges bytes in order. The buffers may be disjoint or the same buffer. Partial overlaps are outside the contract |
| TX only | Sends bytes and drains the corresponding RX frames |
| RX only | Sends `0xFF` for each received byte. Supply an explicit TX buffer to use other fill bytes |
| Both null | Valid only at zero length |

Zero length with an initialized bus and a valid context succeeds without starting SPI. A nonempty zero-timeout request returns `RMEC_ERROR_TIMEOUT` without starting SPI. Positive timeout 1–1000 ms provides one deadline from the System Core time source, including the final hardware completion check. Millisecond quantization and task preemption affect observed return times. If a BUSY step sees 100,000 polls without a timebase advance it returns `RMEC_ERROR_HARDWARE`. Error recovery adds bounded cleanup after the deadline.

The driver clears `completed` before processing, then counts consumed RX frames, including discarded RX for TX-only. An error preserves the uncompleted RX suffix. The wire may have shifted an additional frame, and a failure in final completion can leave `completed == len`. Use the status to decide whether the whole device transaction succeeded.

## Ownership and recovery

Use a single foreground or task owner for the bus, its CS pins and any shared clock configuration. Atomic state transitions reject overlapping calls and reentry with `RMEC_ERROR_BUSY`. The scope of a device transaction can span multiple bus calls and stays with its owner. H723 rejects ISR and interrupt-masked callers. RTOS transfers require a running scheduler and enabled HAL TIM23 timebase. Bare-metal transfers use the HAL SysTick timebase. Polling consumes task CPU time.

An uninitialized instance returns `RMEC_ERROR_NOT_INITIALIZED` for transfer and deinit. A duplicate init returns `RMEC_ERROR_BUSY`. A failed initial setup releases the SPI resources it acquired. A failed transfer attempts to stop the SPI and clear flags. If cleanup succeeds the instance remains ready. On cleanup failure it enters a faulted state. Recover with a successful deinit followed by init. Device code must deassert CS when ending the transaction and reestablish protocol state before retry.

If the Board C SPI1 or DM-MC02 SPI2 peripheral clock is off during a polled transfer and remains off at abort, the driver returns `RMEC_ERROR_HARDWARE` and latches the fault. Restoring the clock alone does not unlock the bus. For BMI088, distinguish the sensor suspend result from bus release. The device can release the bus even if the suspend command could not be sent. Only a new successful start and fresh sample establish recovery.

## DM-MC02 candidate

Enable `RMEC_DMMC02_SPI_DIAGNOSTIC=ON` to build an isolated SPI2 candidate. The Platform configures RCC, SYSCFG and SPI registers. The BSP binds PB13 SCK, PC1 MOSI, PC2_C MISO, PC0 accelerometer CS and PC3_C gyroscope CS. The GPIO signal profile is AF5, low drive speed and no internal pull for bus lines. The active-low device selects are push-pull and initialized high by separate BSP functions. Ordinary SPI API calls never operate either CS.

The backend uses the current HSI/div1 startup, selects the shared SPI123 `per_ck` only while SPI1/2/3 clock gates are clear, and restores the prior mux on release. It requires HSI as the existing peripheral-clock source. It verifies the MISO analog switch in setup and restores its previous state on release. The device CS path keeps PC3_C connected and both CS pins high at transaction end.

The generic diagnostic starts idle and accepts TX bytes and length through `rmec_spi_validation`. The host publishes `request_bytes` last and waits for `finished` before reusing any buffer. Set `finished` to zero before a new request. Phase 09.2W used a separate diagnostic entry with a RAM command and per-transaction records.

## DM-MC02 closeout

Phase 09.3 closes SPI V1 first-board validation as **PASS WITH CONDITIONS** and freezes the three public APIs above. Phase 09.2W validated the H723 Rev Z fix that sets `CR1.SSI` before `CFG2.MASTER|SSM`. The subsequent initialization kept `MASTER` set. The Mode 3, nominal 500 kHz full-duplex diagnostic read gyro `0x0F` and accelerometer `0x1E`, with 1,000 successful repeats for each device. GPIO samples verified chip-select boundaries. The run showed no MODF, OVR or unexpected timeout. FreeRTOS and HAL ticks advanced during the 61.11 s observation window, which included the repeated reads and idle observation. Ordinary RTOS Debug was restored and verified by full Sector 0 byte comparison and a runtime check. See the local `out/phase092w/phase092w-report.md` and `out/phase093/phase093-report.md`.

Host coverage and ARM builds cover TX-only, RX-only and full-duplex semantics and Bare-Metal/FreeRTOS targets. The board acceptance covers the specific RTOS full-duplex BMI088 transactions. Bare-Metal board use, other SPI devices, concurrent bus access, SPI3/SPI6, DMA, IRQ transfers and electrical waveforms remain **NOT TESTED**. The G431 SPI backend awaits board selection and integration. The meaning of the disabled-state `SR=0xC007` FIFO indications remains **UNKNOWN**. Historical Flash bit discrepancies and long-term Flash stability remain separate Flash diagnostic items with status **UNKNOWN**.

## External application binding

Select `RMEC_APPLICATION_COMPONENTS=spi` for a plain dual-board RTOS application. This links the Board C SPI1 or DM-MC02 SPI2 binding without the BMI088 component. The application uses the board's existing chip-select callbacks and owns the bus and device transaction. The [gyroscope ID example](../../robots/starter/spi_gyro_id.c) sends a read of register `0x00`, checks the expected ID `0x0F`, and releases the bus. For the device transaction see the Bosch BMI088 datasheet, sections 5.5.1 and 6.1.1. For pin and clock configuration see the [Board C](../hardware/board_c_reference_analysis.md) and [DM-MC02](../hardware/dmmc02_reference_analysis.md) fixed reference audits.

## Future platform and DMA work

F407 platform DMA expansion uses fixed stream/channel mappings. G431 needs its own clock, pins, registers and DMAMUX adaptation. H723 DMA1/2 cannot directly use DTCM, where the current linker places ordinary stack and data. A future DMA backend must validate target-specific SRAM reachability and preserve buffer ownership until stop or completion. With cacheable H723 buffers, use exclusive 32-byte-aligned cache lines and Platform-owned TX clean and RX cache maintenance. Completion must confirm SPI serialization as well as DMA completion. An IRQ may notify the task using the applicable `FromISR` priority contract. The synchronous API can keep its existing buffer lifetime and deadline when the backend gains DMA.
