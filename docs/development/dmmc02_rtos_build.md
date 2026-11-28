# DM-MC02 FreeRTOS 构建候选

`rmec_dmmc02_rtos` 是 DM-MC02 的独立 FreeRTOS 候选固件。Phase 06.2 建立了编译和链接链路。Phase 06.3A 在此基础上实现调度器启动和静态任务，并完成构建验证。启动流程、调试器观察点和独立 FPU 诊断见 [Phase 06.3A 调度器验证](dmmc02_rtos_scheduler.md)。

## 固定依赖与构建

FreeRTOS Kernel V11.3.3 来源为 FreeRTOS 官方 GitHub 仓库，固定提交 `89592801dd8b73329a7583719b7e3567b50910e5`。准备脚本将该提交的浅克隆放在忽略目录 `out/deps/FreeRTOS-Kernel-<revision>/`，保留上游 `LICENSE.md`（MIT）。配置会核对缓存的 HEAD 和工作区。目标调用上游的 `freertos_kernel`、`freertos_kernel_port` 和 `freertos_config` 接口，选择 `portable/GCC/ARM_CM4F/port.c` 与 `portmacro.h`。该 port 的名称沿用上游，编译参数为 H723 Cortex-M7、Thumb、FPv5-D16 和 hard-float。

在仓库根目录执行，ARM 工具链通过 `ARM_GNU_TOOLCHAIN_BIN` 或 PATH 选择。

```powershell
cmake -P tools/setup/dmmc02-deps.cmake
cmake -P tools/setup/dmmc02-freertos.cmake
cmake --preset dmmc02-rtos-debug
cmake --build --preset dmmc02-rtos-debug
cmake --preset dmmc02-rtos-release
cmake --build --preset dmmc02-rtos-release
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/debug/dmmc02-inspect.ps1 debug -Rtos
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/debug/dmmc02-inspect.ps1 release -Rtos
```

产物位于 `out/build/dmmc02-rtos-debug/` 和 `out/build/dmmc02-rtos-release/`。每个目录有 ELF、HEX、MAP，检查脚本生成 `elf-inspection.txt` 和 `size-report.txt`。裸机继续使用 `dmmc02-debug` 和 `dmmc02-release`。[现有开发工作流](workflow.md)

## 异常、时基与内存

RTOS 私有 `FreeRTOSConfig.h` 将 SVC、PendSV、SysTick 直接绑定到 GCC port。采用单核、非 MPU、32 位 tick 和 1 kHz 内核 tick，tickless idle 和软件定时器服务关闭。四位 NVIC 优先级下，逻辑优先级 5 对应 `BASEPRI=0x50`，HAL 的 TIM23 IRQ 使用逻辑优先级 15。

TIM23 位于 APB1。按 RM0468 的 `RCC_CFGR.TIMPRE` 和 `RCC_D2CFGR.D2PPRE1` 推导定时器输入。`TIMPRE=0` 时，APB1 分频为 1 或 2 取 HCLK，其他取 `2 × PCLK1`。`TIMPRE=1` 时，分频为 1、2 或 4 取 HCLK，其他取 `4 × PCLK1`。对应说明也见固定 H7 HAL `stm32h7xx_hal_rcc_ex.h` 的 `__HAL_RCC_TIMCLKPRESCALER`。在当前启动配置的名义 HSI 64 MHz、AHB/APB1 均不分频时，TIM23 输入为 64 MHz，`PSC=63` 得 1 MHz 计数，`ARR=999` 得 1 kHz 更新。实际配置如果无法整除 1 MHz 或超出分频范围，`HAL_InitTick` 返回 `HAL_ERROR`。

`HAL_InitTick` 按当前 RCC 设置重新装载 TIM23，清更新标志和 NVIC pending，保留已有暂停状态。Suspend / Resume 控制 TIM23 更新中断。TIM23 IRQ 清标志后直接调用 `HAL_IncTick`，其职责是更新 HAL 时间。FreeRTOS 使用独立 SysTick。时基层实际运行和时钟精度待实板验证。

### 双时基调用契约

平台启动路径是 `HAL_InitTick` 和时钟配置的唯一所有者。启动先配置 TIM23 并启用 HAL tick，再完成板级初始化。FreeRTOS 启动时单独配置 SysTick，内核计数从自己的起点推进，`uwTick` 不清零。当前保持启动后的 RCC、TIM23 和 SysTick 配置固定。运行中调用 `HAL_SetTickFreq()`、`HAL_RCC_ClockConfig()` 或重新初始化时基需要独立实现和验证。

RTOS 镜像的 `HAL_SuspendTick()` 停止 TIM23 更新中断，计数器继续运行。`HAL_ResumeTick()` 清更新标志和 NVIC pending，再使能 TIM23 更新中断。暂停期间不补计，两者均不操作 SysTick。暂停、恢复和重初始化只能在受控的平台所有者上下文中串行进行。`HAL_Delay()` 和包含 `HAL_GetTick()` 超时检查的 HAL RCC 等 API 依赖 HAL tick 前进。应用任务走 [System Core 的延时适配](../architecture/system_core.md)，不得在 ISR 中调用依赖 tick 进度的阻塞操作。

TIM23 逻辑优先级仍为 15，TIM23 ISR 只推进 HAL tick。SysTick 只推进 FreeRTOS tick，按需请求 PendSV。四位 NVIC 优先级下，外设 IRQ 逻辑 0–4 禁止使用 RTOS API，逻辑 5–15 按 API 契约使用 `FromISR`。新增 IRQ 须显式设优先级，检查 API 返回值，并按 `xHigherPriorityTaskWoken` 结果请求 `portYIELD_FROM_ISR`。调度器或 HAL tick 的动态暂停与重配置未在本阶段实板验证。

`configSUPPORT_STATIC_ALLOCATION=1`，`configSUPPORT_DYNAMIC_ALLOCATION=0`。RTOS 入口通过 `vApplicationGetIdleTaskMemory()` 提供对齐的 Idle 静态栈和 TCB。Bootstrap 和 Idle 的任务存储位于 DTCM，MSP 继续保留 4096 B。板端调度、时基、FPU 上下文和实际栈余量统一标为 **NOT TESTED — PHASE 06.3B PENDING USER AUTHORIZATION**。
