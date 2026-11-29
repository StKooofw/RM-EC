# 双板 UART V1 兼容与 RX 候选复验

2026-11-29（北京时间）。工作分支 `feature/uart-bench-validation` 基于 PR #4 的 `d8f7280660deb25b2c680451983eaef3fb3779d8`。当前工作包覆盖 UART 诊断构建与验收，关联 [#2 协作整改](https://github.com/StKooofw/RM-EC/issues/2)及 [#4 UART 软件审阅](https://github.com/StKooofw/RM-EC/pull/4)。

## V1 兼容构建

使用 ARM GCC 13.3.1，各行从独立构建目录运行 `cmake --preset <preset> -B <目录> -D<选项>=ON`、`cmake --build <目录>` 和 `python tools/debug/firmware_evidence.py inspect <board> <hex>`。

| 固件入口 | Preset | 选项 | ARM 结果与 ELF 观察 |
|---|---|---|---|
| Board C RTOS 传感器控制台 | `f407-rtos-debug` | `RMEC_BOARD_C_SENSOR_DIAGNOSTIC` | PASS。USART6 控制台保留 `board_c_console_write` 和同步 `rmec_uart_write`。`USART6_IRQHandler` 为弱入口。 |
| Board C 裸机 IST8310 控制台 | `f407-debug` | `RMEC_BOARD_C_IST8310_DIAGNOSTIC` | PASS。旧控制台保留 `HAL_UART_Transmit`。`USART6_IRQHandler` 为弱入口。 |
| DM-MC02 裸机同步 V1 | `dmmc02-debug`、`dmmc02-release` | `RMEC_DMMC02_UART_DIAGNOSTIC` | 2/2 PASS。保留 `rmec_uart_read`、`rmec_uart_write` 和诊断命令符号。`USART1_IRQHandler` 为弱入口。 |
| DM-MC02 RTOS 同步 V1 | `dmmc02-rtos-debug`、`dmmc02-rtos-release` | `RMEC_DMMC02_UART_DIAGNOSTIC` | 2/2 PASS。同步符号及 `dmmc02_uart_validation_create_task` 保留。`USART1_IRQHandler` 为弱入口。 |

同一选项分别叠加到正式 Robot preset 时，四组冲突均在 CMake 配置期以退出码 1 正确拒绝。`f407-robot-debug` 对传感器控制台及裸机 IST8310 控制台分别报告 `both own USART6`。`dmmc02-robot-debug` 和 `dmmc02-robot-referee-921600-debug` 对同步 V1 分别报告 `both own USART1`。

Host 使用 MSVC 构建后运行 `ctest --test-dir out/uart-bench-validation/host --output-on-failure`，100/100 PASS，覆盖同步 V1、公共异步生命周期、溢出与恢复及两板 Robot 串口替身。V1 结果覆盖编译、链接和 Host 行为。

## RX 候选的向量与缓冲

运行 `./tests/diagnostics/ra03g/build.ps1 -OutputName uart-bench-rx-checked`。脚本从 ELF 提取 `.isr_vector`，通过固定 CMSIS 的外部 IRQ 编号索引实际向量表，核对表项指向独立的强处理函数且带 Thumb 位。脚本同时核对 RAM 中两个缓冲的链接大小和地址范围，并保留逐镜像布局日志。

| 候选 | 实际向量项 | ELF 中的 RX 缓冲 |
|---|---|---|
| Board C 115200 | USART3 IRQ 39 `0x08001fb5`，USART6 IRQ 71 `0x08001fbd` | DBUS `0x200023b0`，63 槽 / 504 B。裁判 `0x200013b8`，511 槽 / 4088 B。 |
| MC02 115200、921600 | UART5 IRQ 53 `0x0800258d`，USART1 IRQ 37 `0x08002595` | DBUS `0x20001fa8`，63 槽 / 504 B。裁判 `0x20000fb0`，511 槽 / 4088 B。 |

三份候选均通过上述检查，HEX SHA-256 与 [RA-03g 备份和镜像记录](ra03g-uart-hardware.md)逐一一致。链接布局验证不覆盖实测水位、IRQ 时序或吞吐。

## 现场状态与交接

本次 Windows 仍枚举到 Board C 既有 ST-LINK 路径对应的 USB 设备和 Horco 的 `COM5`。现场最近确认只有板卡，遥控接收机、裁判设备、回放到板卡 RX 的实际接线和独立信号采样设备均未确认。实板输入、持续 RX、过载、线错及恢复均为 **BLOCKED**，候选启动和 UART 收发均为 **NOT TESTED**。

Board C 最新完整备份和心跳沿用 RA-03g 原始只读归档。当前复验仅执行主机枚举，板卡现场配线、供电入口和执行器隔离待核实。链路到位后，Board C 按 RA-03g 矩阵更新写前独立读回及恢复预期。DM-MC02 由架构与工程工作流协调 RA-02，主控明确放行后进入新固件台架测试。 [现场矩阵](ra03g-uart-hardware.md#实板待验矩阵) · [RA-02 门禁](https://github.com/StKooofw/RM-EC/blob/398ff3d3649c1fa043a26104fc1810ce393c5eae/docs/development/ra02-independent-probe-readiness.md)

Host 与 V1 原始构建、冲突和符号输出位于忽略目录 `out/uart-bench-validation/`。RX 候选的 `*-rx-layout.log`、`*-nm.log`、`*-flash.json`、`*-sha256.csv` 和构建日志位于 `out/uart-bench-rx-checked/`。
