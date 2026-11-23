# Phase 05 · System Core

System Core 位于 `components/system/`，以同一份 C11 源码构建 `host-debug` 与 DM-MC02 固件。裸机组合入口给 System Core 传入平台初始化函数、BSP 描述和时间源。BSP 提供板卡身份及操作绑定，HAL、SysTick、寄存器和 GPIO 电气配置由 `dmmc02_platform.c` 负责。`main.c` 管理生命周期并采样用户键。

## 公开接口

| 模块 | 接口与约定 |
| --- | --- |
| Status | `rmec_status_t` 为统一状态类型，`RMEC_OK` 为 0。错误区分参数、未初始化、超时、忙、不支持、硬件和内部失败，通用失败为 `RMEC_ERROR`。状态定义在 `rmec_status.h`。 |
| Error | `rmec_error_init`、`rmec_error_record`、`rmec_error_read`、`rmec_error_clear`。调用方静态持有记录槽，`init` 后可写入。`read` 复制最近记录，无记录返回 `RMEC_ERROR_NOT_INITIALIZED`。每次写入替换前一条，显式清除 FATAL 返回 `RMEC_ERROR_NOT_SUPPORTED`。 |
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

## 裸机时间与 RTOS 演进

DM-MC02 继续使用现有 HSI、HAL SysTick 和 20 ms 延时调用；`HAL_GetTick` 和 `HAL_Delay` 绑定在 Platform Adapter。延时为前台阻塞调用，需要 tick 中断继续运行。Host mock 只在测试可执行文件中，通过确定性计数验证毫秒、延时委派及回绕。

当前生命周期和错误记录由前台单一调用者访问，SysTick 只维护 HAL tick。切换到 RTOS 时，应指定生命周期的拥有任务，并在错误记录跨任务共享前定义短临界区或单写入者转发策略。还需明确 tick 所有者、调度启动前后时间源和延时语义、IRQ 优先级及可调用上下文。RTOS、Logger 和其他外设驱动的接入独立于目前的错误保留路径。

## 验证范围

通过 `cmake --preset host-debug`、`cmake --build --preset host-debug` 与 `ctest --preset host-debug` 运行状态码、错误记录、生命周期成功/失败、Timebase 和 Board 测试。DM-MC02 使用原有 Debug/Release preset，支持 ELF、MAP 和 HEX 静态审查。Debug 镜像的实板结果与验证边界见 [Phase 05.5 验证记录](../hardware/dmmc02_system_core_verification.md)。
