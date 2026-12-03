# 集中硬件验收

此处登记当前候选的现场队列。候选以[项目台账](project-status.md)和[PR 依赖表](pr-dependencies.md)的准确 SHA 为准。镜像构建、目标身份、备份和恢复使用[双板验收流程](dual-board-validation.md)。历史板端结果保留在[执行日志](../architecture/execution-log.md)。

## 2026-12-03 双板现场窗口

| 板卡 | 已取得的证据 | 当前限制 |
| --- | --- | --- |
| Board C | 现场确认 COM11 Horco 接已供电的 Board C，外设断开。250 kHz SWD 核对 MCU `0x100f6413`、1024 KiB 与 OPTCR。写前 S0/S1/S2 各两次完整读取，逐字节匹配可信备份。`develop` `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71` 的 `f407-robot-release` 已写入 S0/S1，两轮写后完整读回匹配候选和擦除尾部，S2 匹配原备份。随后仅复位启动，静默 Release 启动 **PASS**，RTOS、HAL 和 Robot 任务计数推进，`arm=0`，CAN 和两路 UART 初始化状态为 OK。 | 原烧录会话有 Horco 传输计数、轮询及 Cortex CRC 算法错误。独立复核确认字节比较通过。后续擦写与恢复先核实独立调试路径。Debug、真实输入、线路和执行器行为 **NOT TESTED**。 |
| DM-MC02 | COM5 Horco 250 kHz 核对 MCU `0x10016483`、1024 KiB 与保护快照。当前完整 S0 匹配历史普通 RTOS Debug，HAL/RTOS tick 分别推进 262 ms，采样时故障寄存器为零。 | 本次读取属于既有 Horco 链路。#18 独立只读准入和写入仍 **BLOCKED**。新 Robot、BMI088/DMA、UART、CAN、P4 RS485 及其他候选保持 **NOT TESTED**。 |

两板的实时供电数值和外设对端均未取得。原始读回、日志、匹配的 ELF/MAP/HEX、全扇区恢复件及哈希单在受控外置证据。详见[执行日志](../architecture/execution-log.md#2026-12-03-双板现场窗口)。

该窗口为后续 CAN 内环回之前的历史记录。Board C 最新板上镜像见下文。

## Issue #15 单帧物理 ACK 对账工具

`codex/can-active-tx-audit` 从 `develop` `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71` 增加 active TX 线侧证据核验。command 3 的序号默认维持 0，台架可在每次命令前写入独一序号，生成可将该次 `tx_last_ticket`、CAN 线侧帧、ACK 槽和唯一对端接收关联的证据。离线 Host 与双板编译结果记录在对应 Issue/PR 交付中。

CAN 现场仍 **HARDWARE VERIFICATION PENDING**。需使用隔离且无执行器的总线，一次只启用指定 ACK 对端。原始分析仪采样须能复核每次 TX 尝试和其 ACK 槽。另保存对端实际 RX 原始记录与板端同一试次的稳定双快照。应用层消费不从链路 ACK 推断。独立有线探针安全门禁只约束 MC02 Flash，新候选写入按 #18 继续 **BLOCKED**。

| Issue / 工作流 | 当前状态与前置条件 | 执行步骤与判定 |
| --- | --- | --- |
| [#14 UART](https://github.com/StKooofw/RM-EC/issues/14) | **NOT TESTED**。Board C 当前以 Horco 序列号和 STM32F407 身份识别，Windows 设备父节点核验为 COM11，MC02 对应 COM5。接入两板真实 DBUS、裁判对端和采样链路后再验收。MC02 新镜像写入受 #18 门禁约束，保持 **BLOCKED**。 | 锁定下文登记的 UART RX 专用候选。Board C 新路径 Sector 0/1 各两份全量读回及当前候选预期见下文。正式写入前按双板流程核对备份、恢复及目标现场条件。真实输入验收记录发送与接收、持续 RX、溢出、错误及恢复，另按工装判据核对 V1 与 MC02 921600。 |
| [#15 CAN](https://github.com/StKooofw/RM-EC/issues/15) | **NOT TESTED**。两板需隔离总线、端接、真实活动对端和抓帧设备。锁定下文登记的 CAN 实例候选。 | 对端核验帧和 ACK。分别记录发送终态、定序接收、接受和拒绝的过滤帧、FIFO 溢出以及硬件报告的 Bus-Off。恢复后重新验证新帧和 ACK。 |
| [#16 RS485](https://github.com/StKooofw/RM-EC/issues/16) | **NOT TESTED**。MC02 P4 新候选受 #18 约束。确认真实对端、终端、差分采样和 P4 模式。使用下文登记的异步 P4 候选，基线已含 #35 的 V1/异步所有权收敛。 | 先同步采集 DE/RE 与 A/B，测外部末位、线路释放和半双工周转。精确 USART2 内部 TC 到 A/B 释放的延迟需经同步校验的观测链路，保持待验，见 [RS485 工装判据](rs485-p4-bench-validation.md)。用真实对端验证应答、部分发送、中止和超时，恢复后对账一条独立的新应答。 |
| [#18 MC02 Flash 安全准入](https://github.com/StKooofw/RM-EC/issues/18) | 独立路径 **NOT TESTED / BLOCKED**，写入 **BLOCKED**。独立有线探针、实际线束和供电待确认。 | 按双板验收流程核对 MCU 身份、两次完整只读备份、哈希及恢复载荷。RA-02 取证附录由专项负责人受控提供。现场准入与写入门禁分别记录。 [双板验收流程](dual-board-validation.md#身份备份下载与恢复) |
| MC02 SPI2 DMA / BMI088 | **NOT TESTED**，当前新镜像受 #18 约束。锁定 DMA 候选、缓存配置及轮询对照。 | 对比同一传感器轮询与 DMA 的有效样本、超时、缓冲区内容和恢复后样本。负载窗口应记录缓存配置、可复现数据来源及错误计数。 |

## 2026-12-03 Board C CAN 内环回实测

Issue #15 的 Board C CAN 控制器内环回已在真实 STM32F407 上使用 Horco 序列号 `8147221232`、FW 2.1.0、SWD 250 kHz 完成 Debug 与 Release 候选验证。Windows 设备父节点核验为 COM11。验证时 MCU ID 为 `0x100f6413`，Flash 1024 KiB。另一只 Horco 序列号 `0340448332` 由 Windows 设备父节点核验为 COM5，只读识别为 Cortex-M7、DBGMCU ID `0x10016483`。SWD 目标由探针序列号和 MCU ID 双重确认。现场负责人确认 Board C 已供电且外设和执行器断开，但本轮没有记录 VTref/3.3 V 数值。测试镜像来自源码提交 `151eb6d9b9280b7207611f55700011abea9b2f7e`，验证工具来自 PR #87 head `7ca816e862b37aac756839668f501588e25f6a94`。Debug HEX SHA-256 `4ddbcf4a48268ea4cfcbb3fe8a10d8e0cec72eb3ed5eda0a37316dab335701da`，Release HEX SHA-256 `6a7a8ae86dd3f8c7ed27b65fcfc312dd4bef9f0a5a0476819ade244b67c023e8`。两者均只影响 Sector 0/1，执行器与外设断开。

两种配置的 command 2 内环回各完成 16/16 发送终态和 16/16 接收，`command_status=OK`、`restore_status=OK`、`tx_errors=0`、`tx_failed=0`、`tx_unconfirmed=0`、`tx_cancelled=0`、`tx_fault=0`、`bus_off_detected=false`，之后恢复静默模式。对应完整板端报告二进制 SHA-256 分别为 Debug `1d3feaaf3944efe21b6b46cde5921c3979be8e30a61b4718928ed9a95c1e34ad` 和 Release `075e14f88abb314fd2d4cf6ac1194246d11a0c4b220196158f0c2e4cc190c49a`。

Debug 写入后的两次全扇区读回均与候选 S0/S1 预期逐字节相同，S2 均与既有保全副本相同。随后恢复正式 Robot Release，恢复会话内 S0/S1 整扇区 Verify 通过。另起会话取得一轮完整 S0–S2 原始转储，S0/S1 匹配 Robot Release 预期，S2 匹配保全副本。随后完成静默运行采样。之后为补做 Release CAN 台架，Release 镜像已写入并通过 HEX Verify 与工具返回成功。首轮完整读回匹配，第二轮因 Horco CMSIS-DAP 传输计数与命令不匹配中断。重连复读完整匹配。异常原始日志和短读文件已保留，根因 **UNKNOWN**。随后以独立的非停机 MEM-AP 会话再次逐扇区对账，S0/S1 匹配 Release，S2 匹配保全副本，HAL 和 RTOS 时基各推进 648 ms，CAN1 保持静默，采样时 CFSR/HFSR 均为零。当前运行 CAN bench Release。后续 Flash 写入前复核链路及恢复副本。

Horco 读回若发生传输中断，保留该会话和短读文件，退出 OpenOCD，再用新会话重读整个扇区。校验完整长度、原生日志和逐字节内容后才登记完整读回。若写入会话中断，先用只读会话核对实际扇区，再依据已保全的恢复副本处理。板端功能按实际运行采样判定。

上述是板载控制器内部环回，不验证外部收发器、连接器、电气终端、物理 ACK、真实对端过滤行为或 Bus-Off 恢复。Issue #15 整体仍 **HARDWARE VERIFICATION PENDING**。外部总线测试待 CAN 对端、端接与 ACK 槽采样设备齐备。完整日志、三扇区读回、候选镜像、写入/恢复命令和比较文件保存在外置 `D:/RM-EC-evidence/2026-12-03-dual-board-live-20261203-103454/` 与 `D:/RM-EC-evidence/2026-12-03-can-active-tx-audit/`。现场报告 SHA-256 `6dc9560ebfd6e1dca8f2cd68ecc569c6695a663eb002c27bdc2128f17571b718`，逐扇区比较 SHA-256 `58b18faa6cd997268ccb2dd801500a791341169db5fb9ae5e29d11ad50f8cdd9`，证据清单 SHA-256 `c73ede388a392a37fe27c343fe5d98ebf4bde5b4e9d78347e05ac156a4c7c3e0`。追加核验在 `2026-12-03-dual-board-live-20261203-103454/readonly-closeout-20261203-141725/`，其中 `closeout.md` 校正旧报告的串口推断、CAN Release 写前镜像和读回顺序，`ports.json` 保留 USB 设备父节点，`sha256.csv` 的 SHA-256 为 `8510d4d6a065c6181589cb65146925aa496671f72987a29aef3daefb8a552971`。

双板 Topic 工装见 [PR #21](https://github.com/StKooofw/RM-EC/pull/21)。独立 RTOS 镜像中核对双订阅者的合并通知、过期和新消息恢复，保存两路调试结果和导出的 timeout、recover 日志。双板 **NOT TESTED**，MC02 受 #18 门禁。

## 2026-12-01 现场接线

2026-12-01 现场记录：两板各接一只 Horco，Windows 枚举 COM5 与 COM11。该日记录将 COM11 关联 Board C。2026-12-03 新一轮按 USB 序列号重新核验，结果为Windows 设备父节点把序列号 `8147221232` 映射到 COM11、序列号 `0340448332` 映射到 COM5。SWD 分别读到 STM32F407 和 STM32H723 的调试 ID，与现场板卡对应。

Board C 使用指定 USB 探针的 Horco FW 2.1.0、250 kHz 和 MEM-AP，只读确认 STM32F407、Flash 1024 KiB 及保护状态匹配。Sector 0 和 1 各采集两次完整读回，每份 16384 字节，各自与可信归档逐字节一致。新读回共享同一探针和线束。按当前 UART 与 CAN 候选 HEX 生成逐扇区写后与恢复预期，原始日志、读回及比对见外置证据目录 `2026-12-01-target-integration/board-c-horco-readiness/`。本轮未擦写或复位。正式上板测试前仍须现场核实执行器隔离、目标供电和对应台架信号源。

真实 UART 输入、CAN 活动对端和 RS485 对端仍待接入。示波器可用于已有信号源的时序采证。MC02 独立有线探针、线束和供电准入证据待补齐，独立路径只读复核与写入保持 **BLOCKED**。

## 2026-12-01 验收候选

候选源码基线为 `67e0e6be260584c5f05c047dbb40dc14f0712ebd`。原组合树 `64700005ced110951940f0c8290bc1964a66336d` 的构建记录保留为历史证据。

| Issue | 现场候选 | 离线核验 | 实板 |
| --- | --- | --- | --- |
| #14 | Board C RX 诊断、MC02 默认与 921600 RX 诊断 | 3 个 Debug 构建、诊断符号、IRQ 向量、环形缓冲区布局 | **NOT TESTED** |
| #15 | Board C 与 MC02 CAN 实例专用台架 | 2 个 Debug 构建、实例台架报告符号 | **NOT TESTED** |
| #16 | MC02 P4 异步 RX-only 与 Echo | 2 个 Debug 构建、异步驱动入口符号 | **NOT TESTED** |

团队外置证据目录 `2026-12-01-target-integration/wire-acceptance-67e0e6b/` 的 `candidates.csv` 记录了完整源码 SHA、构建参数、ELF/MAP/HEX SHA-256 及镜像扇区。7 份 HEX 均与对应 ELF 独立重导出逐字节一致。Board C 的两个候选涉及 Sector 0 和 1，MC02 的五个候选涉及 Sector 0。现场仍须独立确认 Board C 的既有扇区数据与恢复预期。MC02 的独立读回和写入仍按 #18 保持 **BLOCKED**。

UART RX 另按已核验 `develop` `2b4efaf2d2be4c813e034ded8132b15a63e5063b` 的源码包重建三种候选。现用候选和校验文件见外置证据目录 `2026-12-01-target-integration/uart-rx-2b4efaf/sha256.csv`。Board C 仍涉及 Sector 0/1，MC02 默认速率和 921600 仍只涉及 Sector 0。三个 Debug 镜像的中断向量、缓冲区布局和 ELF 重导出均通过，板端 **NOT TESTED**。

每次运行记录板卡版本、固件完整 SHA、构建参数、探针、接线、对端或仪器、输入参数、通过判据和原始日志或波形。Board C 共用窗口先 UART 后 CAN，切换前核对安全状态和备份。保持 Board C Sector 1 原始全量备份。软件结果按 PR 单独追踪。


## 轮式 Robot 电机监督

监督功能随 `a96b02bfa56fde6a9368afc029ee9c48231c81ab` 合入。两板静默和双组 Debug 候选使用源码 `17d09375497f6995a38dc027e834222628e0d416`。团队外置证据目录 `2026-12-01-target-integration/robot-acceptance-17d0937/` 的 `candidates.csv` 登记了构建选项、产物哈希和涉写扇区。四份 HEX 均与各自 ELF 重导出逐字节一致。两板实物验证 **NOT TESTED**。

Board C 的这两份 Robot 候选涉及 Sector 0、1、2。部署前在两个独立会话中分别取得这三个扇区的完整写前读回，逐扇区比较两份原始数据及 SHA-256。按当前 HEX 和已核对的原始数据分别核对每个扇区的写后预期和恢复预期，保全 Sector 1 既有数据。UART/CAN 工装的 Sector 0/1 记录属于各自的历史候选。MC02 的两份候选涉及 Sector 0，独立读回和写入仍按 #18 保持 **BLOCKED**。

2026-12-01 已补采 Board C Sector 2 两份完整读回，并与受控归档的官方 Board C 二进制偏移 `0x8000` 起的相同范围逐字节比对。Sector 0/1 沿用同日新读回与可信归档对账。两份 Robot 候选的三扇区写后和恢复预期见外置 `2026-12-01-target-integration/board-c-robot-sector2/expectations.json`。仍须按当前选定镜像、现场供电和隔离条件安排实板试验。

| 现场阶段 | 观测与判定 |
| --- | --- |
| 默认静默镜像 | 在确认隔离的总线上由对端提供有效反馈。在整个观测窗口采集线端记录与 `rmec_robot_tasks.slots[0].stats.runs`，确认任务计数持续增长且线上无 Robot 命令。记录 `rmec_robot_can_status` 以核对启动结果。 |
| 故障与恢复 | 在已确认隔离、断开电机的台架，使用明确选配的 CAN 活动候选和受控输入。同步记录反馈、命令、`rmec_robot_arm` 和板端故障槽，观察 50 ms 反馈失效、旧命令退出、所有已配置组完成零帧扫尾，以及重新显式使能。标准轮式配置的 ID 1–4 只检查 `0x200`。双组对照使用 `RMEC_ROBOT_FIXTURE=ON` 的 ID 7/2/5/4 配置，检查 `0x200` 和 `0x1FF`。线侧记录须区分板端提出取消、对端实际收到的帧和协议确认。 |
| 周期和栈 | 在相同负载窗口记录 `rmec_robot_tasks.slots[0].stats` 的 `runs`、`max_execution_ms`、`max_jitter_ms`、`overruns` 和 `stack_free_words`，同时记录 `rmec_robot_deadline_fault`。对齐 3 ms 周期、2 ms 预算及 512 words 栈配置，按实际负载记录最小栈余量。 |

启动和板端证据采集沿用[双板验收流程](dual-board-validation.md)。
