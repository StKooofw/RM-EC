# Phase 05 · System Core

System Core 位于 `components/system/`，以同一份 C11 源码构建 `host-debug` 与 DM-MC02 固件。裸机组合入口给 System Core 传入平台初始化函数、BSP 描述和时间源。BSP 提供板卡身份及操作绑定，HAL、SysTick、寄存器和 GPIO 电气配置由 `dmmc02_platform.c` 负责。`main.c` 管理生命周期并采样用户键。

## 公开接口

| 模块 | 接口与约定 |
| --- | --- |
| Status | `rmec_status_t` 为统一状态类型，`RMEC_OK` 为 0。错误区分参数、未初始化、超时、忙、不支持、硬件和内部失败，通用失败为 `RMEC_ERROR`。状态定义在 `rmec_status.h`。 |
| Error | `rmec_error_init`、`rmec_error_record`、`rmec_error_read`、`rmec_error_clear`。调用方持有记录槽且须在共享前初始化。前台或任务通过 API 访问。同一槽的写入、读取快照和条件清除各为一次串行操作。无记录返回 `RMEC_ERROR_NOT_INITIALIZED`，输出保持原值。显式清除 FATAL 或在 ISR 中操作返回 `RMEC_ERROR_NOT_SUPPORTED`（参数检查优先）。 |
| System | `rmec_system_init`、`rmec_system_start`、`rmec_system_get_state`、`rmec_system_is_ready`。调用方用零初始化实例，查询接口要求实例有效。`READY` 和 `RUNNING` 均可通过 readiness 检查。 |
| Timebase | `rmec_time_now_ms`、`rmec_time_elapsed_ms`、`rmec_delay_ms`。调用方传入已就绪的 `rmec_time_source_t`。计时差使用无符号减法，适用于真实间隔少于一次 `uint32_t` 完整周期。零延时立即返回，其余交给适配器。 |
| Board | `rmec_board_init`、`rmec_board_get_info`、`rmec_board_read_user_key`。板卡描述包含身份、修订、MCU、调试传输和 Flash 容量。空的用户键操作表示所选 BSP 未提供该能力，读取回传 `RMEC_ERROR_NOT_SUPPORTED`。板卡操作在初始化成功后调用。 |

DM-MC02 描述记录原厂 MCU `STM32H723VGT6`、SWD 和 1 MiB Flash。CMSIS-DAP 是 Phase 04.5 使用的外接探头。PCB 修订为 `UNKNOWN`。用户键保持 PA15 输入、无内部上下拉，采样观察保留 `rmec_samples` 及 `rmec_key_high`。

## 生命周期与失败路径

```text
RESET → INITIALIZING → PLATFORM_READY → BOARD_READY → READY → RUNNING
             ↓                 ↓
           ERROR             ERROR
```

`rmec_system_init` 校验配置后初始化 Platform，再初始化 Board。`BOARD_READY` 是板卡初始化完成后进入 `READY` 前的短暂逻辑阶段。初始化成功或失败后再次调用均返回 `RMEC_ERROR_BUSY`，原先保存的状态和错误保持。`rmec_system_start` 只负责 `READY` 到 `RUNNING` 的状态切换。对尚未就绪的实例调用返回 `RMEC_ERROR_NOT_INITIALIZED`，重复启动返回 `RMEC_ERROR_BUSY`。

初始化失败进入 `ERROR`，状态码作为 FATAL 记录，来源为 SYSTEM、PLATFORM 或 BOARD。配置或平台失败时 `timestamp_valid=false`，板卡失败时从已就绪的时间源取时间戳。固件会在 ARM 平台执行故障陷阱以保留 RAM 中的 `rmec_system` 和 `rmec_startup_status`，便于调试器读取错误。启动错误不依赖串口。

## 调用上下文与同步

Error Manager 保留单槽语义。每次成功发布按序替换前一条完整记录，包括前一条 FATAL。结构中的错误码、模块、严重度、调用者采集的时间戳及有效位作为同一条记录发布。`clear` 在同一个临界区内判断严重度和清零，并发发布的 Fatal 不会被一次条件清除抹去。输入和输出由调用方独占，必须独立于管理器存储。调用方通过 API 读取，直接访问 `latest` 或 `has_record` 依然需要自身的同步条件。生命周期的 `state` 继续由启动路径串行维护。

DM-MC02 在两种构建中都先检查 IPSR，再保存 PRIMASK、屏蔽可屏蔽中断并在退出时恢复原值。按相反顺序退出的嵌套屏蔽会保留外层状态，BASEPRI 保持原值。屏蔽区最多初始化或清空一个管理器、复制一条记录或作一次 Fatal 判断。它不等待、不取时间戳、不调用 HAL/FreeRTOS API，也不持有动态内存。硬件可屏蔽中断和调度切换只在这段固定长度内推迟。Host 单测使用 C11 线程互斥替身，实际 IRQ 延迟需板端测量。ISR 暂无错误提交接口，后续 ISR 上报应通过有界的静态交接交给拥有记录的任务。

## DM-MC02 时间与延时

`rmec_time_now_ms()` 在两种模式都读取 HAL 毫秒计数。`rmec_time_elapsed_ms()` 要求同源同一次启动，真实间隔小于 `2^32` 毫秒。`rmec_delay_ms()` 的零值调用直接返回。非零调用要求有效且已初始化的时间源。

| 场景 | 非零 `rmec_delay_ms()` |
| --- | --- |
| 裸机前台，SysTick 可推进 | 由平台转发给原 `HAL_Delay()`，保持既有 20 ms 采样路径 |
| RTOS 已启动且允许阻塞的任务 | 平台使用 `vTaskDelay(ms + 1)`，1 kHz 配置下一个 tick 名义 1 ms。额外一个 tick 避免短请求因入场相位而提前到期，实际恢复还受抢占与调度延迟影响 |
| RTOS 调度尚未启动、已暂停或 SysTick 未使能 | 进入现有平台故障陷阱 |
| ISR 或测得 PRIMASK、BASEPRI、FAULTMASK 已置位 | 进入现有平台故障陷阱，禁止阻塞等待 |
| `UINT32_MAX` | 进入故障陷阱，避免补偿 tick 溢出。`1` 至 `UINT32_MAX-1` 可表示，最大值走有限的 `vTaskDelay` 等待路径 |

延时接口维持 `void` 签名。阻塞任务延时不依赖 TIM23 或 HAL tick 暂停状态。SysTick 控制寄存器读取会清除 `COUNTFLAG`，当前 RTOS 配置关闭 tickless，当前普通延时和内核 tick 服务均无需该标志。调用方仍须保证调度正常和时钟能推进，检查无法诊断时钟硬件停止或调用后的非法配置变更。周期任务需要固定释放相位时继续使用 `xTaskDelayUntil()`。

双时基所有权、HAL 暂停及中断规则见 [DM-MC02 FreeRTOS 构建](../development/dmmc02_rtos_build.md)。

## 验证范围

通过 `cmake --preset host-debug`、`cmake --build --preset host-debug` 与 `ctest --preset host-debug` 运行状态码、错误记录、生命周期成功/失败、Timebase 和 Board 测试。DM-MC02 使用原有 Debug/Release preset，支持 ELF、MAP 和 HEX 静态审查。Debug 镜像的实板结果与验证边界见 [Phase 05.5 验证记录](../hardware/dmmc02_system_core_verification.md)。
