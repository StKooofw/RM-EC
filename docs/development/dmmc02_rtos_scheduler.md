# DM-MC02 FreeRTOS 静态调度器验证

**Phase 06.3A = Software Implementation + Build Validation**

**Phase 06.3B = Authorized Hardware Runtime Verification**

## 启动与调度

```text
Reset → ST Reset_Handler → SystemInit → .data/.bss → __libc_init_array
  → RTOS main → rmec_system_init → Platform (HAL, TIM23) → Board (PA15 input) → READY
  → xTaskCreateStatic(Bootstrap) → vTaskStartScheduler → Static Idle Setup
  → port starts SysTick and issues SVC → Bootstrap (thread mode, PSP)
  → rmec_system_start → RUNNING → sample → block → Idle → wake
```

RTOS `main` 使用已有的 [System Core](../architecture/system_core.md)、DM-MC02 BSP 和 HAL time source。它只调用一次 `rmec_system_init()` 并检查 `READY`。Bootstrap 优先级为 3，在 IPSR 为零、使用 PSP、Scheduler 为运行状态且当前句柄匹配后调用 `rmec_system_start()`。PA15 保持既有输入配置。

Bootstrap 使用 `xTaskDelayUntil()`，周期为 100 tick。绝对释放时间跨计数回绕由内核处理。若已到达或错过预定释放时间，`overruns` 增加一次，任务以 `vTaskDelay()` 阻塞一个周期，再从醒来时的 tick 重置相位。周期按 1 kHz 配置折算，板端实际周期和精度待测。Idle 在优先级 0 执行，Idle Hook 每次只更新单个计数器。

SysTick 更新 FreeRTOS tick，PendSV 切换任务，SVC 恢复首个任务。TIM23 只调用 `HAL_IncTick()`。Bootstrap 分别调用 `xTaskGetTickCount()` 和绑定 HAL 的 `rmec_time_now_ms()`。两路 tick 是独立计数器，启动时刻可以不同。TIM23 逻辑优先级是 15，FreeRTOS `BASEPRI` 门限为 `0x50`。两路 tick 的实测进度、延迟和精度见 Phase 06.3B。

## 静态内存

| 对象 | 元素 | 大小 | 位置 |
|---|---:|---:|---|
| Bootstrap 栈 | 256 words | 1,024 B | DTCM，8 字节对齐 |
| Idle 栈 | 128 words | 512 B | DTCM，8 字节对齐 |
| Bootstrap / Idle TCB | 各一个 | 各 76 B | DTCM，8 字节对齐 |
| MSP | 一段 | 4,096 B | DTCM `0x2001F000` 至 `0x2001FFFF` |

`vApplicationGetIdleTaskMemory()` 提供唯一一份 Idle 栈和 TCB。`configKERNEL_PROVIDED_STATIC_MEMORY=0`，动态分配关闭，两种普通 RTOS 构建的链接器堆为 0 B。`.data`、`.bss` 和全部任务栈在 DTCM，AXI SRAM 使用量为 0 B。

256 words 是 Bootstrap 的初始预算。它覆盖启动检查、System Core 调用、阻塞 API 和诊断采样。对浮点任务，异常基本帧与 R4–R11/EXC_RETURN 共 68 B，扩展浮点帧与 S16–S31 增加 136 B，另有可能的 4 B 对齐填充和任务调用帧。FPU 验证函数本身另有 16 B ABI 保存区。此预算须用实板高水位确认。`uxTaskGetStackHighWaterMark(NULL)` 返回尚未使用的 `StackType_t` 元素数。Idle 可以在暂停时检查从 `idle_stack` 低地址起连续的 `0xA5` 填充值，并按 4 字节折算 word。

## 调试器观察点

普通 RTOS Debug 镜像中查看 `rmec_rtos_diagnostics` 和 `rmec_system`。在断点处读取结构体，或者在自由运行区间前后分别取快照。`volatile` 保留观察用读写。快照中的多个字段可能来自不同更新时刻。

| 字段 | 类型 | 写入点 |
|---|---|---|
| `stage` | `rtos_stage_t` | `main` 和 Bootstrap 依序写入。故障终止路径写入 `RTOS_FAILED` |
| `failure`、`status` | `rtos_failure_t`、`rmec_status_t` | 故障终止路径 |
| `iterations`、`completed_waits`、`overruns` | `uint32_t` | Bootstrap。分别记录迭代、完成的阻塞等待和错过的释放点 |
| `rtos_tick` | `TickType_t` | Bootstrap 读取 Scheduler tick |
| `hal_tick_ms` | `uint32_t` | Bootstrap 读取 TIM23 上的 HAL tick |
| `bootstrap_stack_free_words` | `UBaseType_t` | Bootstrap 采样高水位 |
| `idle_iterations` | `uint32_t` | Idle Hook。计数可能回绕 |
| `assert_file`、`assert_line` | `const char *`、`unsigned int` | `configASSERT()` 失败 |
| `overflow_task` | `TaskHandle_t` | Stack Overflow Hook 记录句柄 |

`RTOS_WAITING` 表示 Bootstrap 即将调用阻塞 API。应通过 `pxCurrentTCB`、PendSV 或 Idle 断点确认实际上发生了切换。若 `RTOS_STARTING_SCHEDULER` 持续且 `iterations` 为零，在调试器中检查 SVC、PSP 和 `pxCurrentTCB`。本阶段通过观察点定位首任务未进入的情况。

## 故障诊断

- `rmec_system_init()` 失败时保留 System Core 记录中的 Platform 或 Board 模块、错误码及时间戳有效位。
- 静态任务创建失败、调度器返回、任务上下文检查失败或 System Start 失败时，终止路径将 System 设为 `ERROR`，用现有 Error Manager 写入无有效时间戳的 Fatal 记录。
- `configASSERT()` 保留源文件名和行号。栈溢出检查级别 2 保留任务句柄。两条 Hook 路径屏蔽可屏蔽中断并发布诊断，随后调用既有的 `dmmc02_platform_stop()` 陷阱。栈可能已损坏，Hook 只写必要的诊断字段。
- Scheduler 若在内核内部断言，故障分类为 `RTOS_FAILURE_ASSERT`。只有实际返回 `main` 时，才进入 `RTOS_FAILURE_SCHEDULER_RETURN`。

## 独立 FPU 诊断镜像

`dmmc02-rtos-fpu-debug` 生成 `rmec_dmmc02_rtos_fpu`，在 Bootstrap 和 Idle 之外加上两个仅执行一次的静态任务 FPU-A、FPU-B。两者各分配 256 words 栈和独立 TCB。任务优先级分别为 2、1。

1. A 在 `d8`（`s16:s17`）中执行双精度 `1 + 1`，在汇编函数仍持有 `d8` 时阻塞等待 B。
2. B 将同一物理寄存器写为 `2 + 2`，通知并唤醒优先级更高的 A。
3. A 恢复后用 `vcmp.f64` 检查 `d8 == 2.0`，记录结果，通知 B 并自挂起。
4. B 在收到 A 的确认后检查 `d8 == 4.0`，记录结果并自挂起。任一通知超时都标记 `FPU_HANDOFF_FAILED`。

汇编入口保存并恢复调用方的 `d8`，测试值在通知 API 调用期间驻留于该寄存器。ELF 可检查 `vadd.f64`、`vcmp.f64`、通知和阻塞调用，以及 PendSV 的 `vstmdbeq`/`vldmiaeq` 对 S16–S31 的条件保存与恢复。分别检查 `rmec_fpu_results[0]` 和 `[1]`，并记录 `rmec_fpu_stack_free_words`。这个诊断针对活跃的高浮点寄存器上下文。

## 构建和产物检查

依赖准备和工具链选择见 [DM-MC02 FreeRTOS 构建](dmmc02_rtos_build.md)。从仓库根目录运行。Host 需使用 MSVC Developer PowerShell。

```powershell
cmake --preset host-debug
cmake --build --preset host-debug
ctest --preset host-debug

foreach ($preset in 'dmmc02-debug', 'dmmc02-release', 'dmmc02-rtos-debug', 'dmmc02-rtos-release', 'dmmc02-rtos-fpu-debug') {
    cmake --preset $preset
    cmake --build --preset $preset
}

./tools/debug/dmmc02-inspect.ps1 -Configuration debug -Rtos
./tools/debug/dmmc02-inspect.ps1 -Configuration release -Rtos
./tools/debug/dmmc02-inspect.ps1 -Configuration debug -FpuDiagnostic
```

Phase 06.3A 的验证使用 `-B out/phase063a/build/<preset>` 和脚本的 `-BuildDirectory` 选项。该目录保存 ELF、HEX、MAP 和反汇编。审计检查 SVC、PendSV、SysTick、TIM23 向量归属，ARM ELF 与 hard-float ABI，HEX 数据字节、内存范围与构建警告。Phase 05.6 的两份裸机 HEX SHA-256 比对通过。

## Phase 06.3B 实板验收

取得单独授权后，确认目标板和 Flash 当前内容，备份和校验指定扇区，核实实际使用的镜像、哈希与写入范围。仅擦除指定扇区，烧录后执行 Verify 并保留日志。

1. 对普通 RTOS Debug 镜像记录 `main`、`READY`、`vTaskStartScheduler`、首次 SVC、`bootstrap_run` 和 `RUNNING`。
2. 记录 Bootstrap 阻塞期间的 Idle 调度与再次唤醒。连续自由运行，再取两路 tick、迭代、等待和 Idle 计数的快照。精度需有独立时间基准，并记录暂停和采样误差。
3. 记录 PSP、MSP、栈高水位和实际剩余空间。检查故障观测点，并遵守实板授权范围。
4. 在诊断镜像也获得授权后，记录 A 阻塞、B 写入 `d8`、A 恢复比较、B 恢复比较的顺序及两个结果。保留 PendSV 和寄存器证据。

调度器运行、首次 SVC、首任务、Bootstrap、Idle、上下文切换、FreeRTOS/HAL Tick、时基精度、等待周期、运行时故障、浮点上下文、栈高水位及实际余量均为 **NOT TESTED — PHASE 06.3B PENDING USER AUTHORIZATION**。
