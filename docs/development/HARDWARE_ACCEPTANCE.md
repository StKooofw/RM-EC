# 集中硬件验收

此处登记当前候选的现场队列。候选以[项目台账](project-status.md)和[PR 依赖表](pr-dependencies.md)的准确 SHA 为准。镜像构建、目标身份、备份和恢复使用[双板验收流程](dual-board-validation.md)。历史板端结果保留在[执行日志](../architecture/execution-log.md)。

## 2026-12-04 双板运行与 Flash 复核

| 板卡与配置 | 当次结论 | 待验范围 |
| --- | --- | --- |
| Board C，Robot 静默 Release，源码 `303b77cd0dc39e06d48248d49c7dcbfedb43d6ec`，HEX SHA-256 `e7f1289578eefc958a2dec71e11ad73e39ec87141b726c4b5af8e3d8657eb02c` | **PASS**。Horco / COM11、250 kHz 识别 STM32F407。S0–S2 两次写前整扇区读取与历史恢复件逐字节一致。候选写入和 Verify 完成，三扇区共 49,152 字节写后读回与完整预期一致。System Core 为 RUNNING，HAL/RTOS 时基各推进 3,196 ms，Robot 周期计数 `31952 → 33018`，七次采样均为 `arm=0`、CAN monitor-only 且硬件 `SILM=1`、CFSR/HFSR 为零。已恢复原 CAN 台架镜像，S0–S2 逐字节匹配写前归档，复位后双时基推进。 | 真实 DBUS/裁判输入、CAN 对端及 ACK、恢复与重使能仍 **HARDWARE VERIFICATION PENDING**。RGB 实际波形安排到集中验收。 |
| Board C，Robot 静默 Debug，同源码，HEX SHA-256 `0305ac606e075aab2a5154d12ddf1ee07d433f8a27f9311bdb4de79ad79ee9ef` | **PASS**。该 Debug 构建关闭 active 和 fixture 选项，ELF 重导出与 HEX 逐字节一致。重新写前双读，限定 S0–S2 写入并 Verify，三扇区完整读回匹配候选。HAL/RTOS 各推进 3,195 ms，Robot 周期计数 `72 → 1137`，七次采样均为 `arm=0`、CAN monitor-only 且硬件 `SILM=1`、CFSR/HFSR 为零。原镜像三扇区逐字节恢复，复位后双时基推进。 | 验收范围为静默启动、运行、读回和回退。真实线侧与故障恢复继续集中验收。 |
| DM-MC02，历史普通 RTOS Debug，HEX SHA-256 `ea32d49c292a9c9d0418bf8e4aa71cc3ee9095e524463019acea25d6e63f8b73` | **PASS**，限历史镜像识别和非破坏性运行观察。Horco / COM5、250 kHz 识别 STM32H723，S0/S1 各两轮完整读取，逐字节一致。S0 与历史有线恢复原件一致。12 次采样中 HAL/RTOS 各推进 6,128 ms，System Core 持续为 RUNNING，Bootstrap 和 Idle 计数推进，CFSR/HFSR 为零。 | 历史镜像只有普通 RTOS 和外设弱向量，SPI2 时钟门保持关闭。当前 UART、CAN、P4 RS485、BMI088、SPI2 DMA、I2C 候选 **HARDWARE VERIFICATION PENDING**。当前有线独立路径 **NOT TESTED**，涉及 Flash 的破坏性操作 **BLOCKED**。 |

实测 VTref 数值未采集。Board C 使用现场已确认的供电、隔离和接线。日志、回退镜像、完整扇区及哈希索引保存在受控外置批次 `dual-board-readonly-issue18-20261204-121033`。`evidence-manifest.csv` 的 SHA-256 为 `58d33f807c73de20ae185197efcfd740883b992ddc3d2553b9d60551438f1244`。 [执行日志](../architecture/execution-log.md#2026-12-04-双板运行与-flash-复核)

## 2026-12-06 双板现存镜像只读复核

两只 Horco FW 2.1.0 分别按 USB 序列绑定，SWD 250 kHz。COM11 对应 Board C STM32F407，COM5 对应 DM-MC02 STM32H723。两板均识别为 1024 KiB，保护快照匹配可信归档。使用 `3cc265e831cf0e1974c648aabcdb1e401d6c235f` 中的 MEM-AP 只读入口，共十个独立进程。采集未暂停或复位核心，未执行 Flash 写入、擦除或保护配置修改。

| 板卡 | 完整扇区复核 | 已安装镜像运行观察 |
| --- | --- | --- |
| Board C | S0–S2 各读两份，每份 16,384 B，与 2026-12-04 恢复的 CAN 台架镜像逐字节一致。S2 保留读回原件。 | 三次快照中 HAL、RTOS 各推进 636 ms。CAN BTR `0x80290002` 保持静默，CFSR/HFSR 为零。 |
| DM-MC02 | S0/S1 各读两份，每份 131,072 B。S0 匹配可信历史 09.2W 恢复件，S1 匹配既有完整归档。 | 普通 RTOS 历史镜像十二次快照中 HAL、RTOS 各推进 6,141 ms，Bootstrap 增加 61，Idle 计数推进。CFSR/HFSR 为零。 |

本批只读镜像身份、保护及上述运行观测 **PASS**。双板真实 UART、CAN 和 P4 线侧及当前候选仍为 **HARDWARE VERIFICATION PENDING**。数字 SWD 连接和 PWR 寄存器只覆盖其观测范围。MC02 新镜像写入 **BLOCKED**，待取得现场供电实测、测点及执行器物理隔离记录。原始日志、整扇区、逐字节对账及运行摘要批次 `dual-board-readonly-refresh-20261206` 已镜像到另一块物理磁盘。`sha256.csv` SHA-256 `fac1c2d625d4e1c4b63e6c0d0c7a7ccc6957be067b7f90bba013277661dee854`。 [Issue #18](https://github.com/StKooofw/RM-EC/issues/18)

## 2026-12-03 双板现场窗口

| 板卡 | 已取得的证据 | 当前限制 |
| --- | --- | --- |
| Board C | 现场确认 COM11 Horco 接已供电的 Board C，外设断开。250 kHz SWD 核对 MCU `0x100f6413`、1024 KiB 与 OPTCR。写前 S0/S1/S2 各两次完整读取，逐字节匹配可信备份。`develop` `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71` 的 `f407-robot-release` 已写入 S0/S1，两轮写后完整读回匹配候选和擦除尾部，S2 匹配原备份。随后仅复位启动，静默 Release 启动 **PASS**，RTOS、HAL 和 Robot 任务计数推进，`arm=0`，CAN 和两路 UART 初始化状态为 OK。 | 原烧录会话有 Horco 传输计数、轮询及 Cortex CRC 算法错误。独立复核确认字节比较通过。后续擦写与恢复先核实独立调试路径。Debug、真实输入、线路和执行器行为 **NOT TESTED**。 |
| DM-MC02 | COM5 Horco 250 kHz 核对 MCU `0x10016483`、1024 KiB 与保护快照。当前完整 S0 匹配历史普通 RTOS Debug，HAL/RTOS tick 分别推进 262 ms，采样时故障寄存器为零。 | 本次读取属于既有 Horco 链路。#18 独立只读准入和写入仍 **BLOCKED**。新 Robot、BMI088/DMA、UART、CAN、P4 RS485 及其他候选保持 **NOT TESTED**。 |

两板的实时供电数值和外设对端均未取得。原始读回、日志、匹配的 ELF/MAP/HEX、全扇区恢复件及哈希单在受控外置证据。详见[执行日志](../architecture/execution-log.md#2026-12-03-双板现场窗口)。

| Issue / 工作流 | 当前状态与前置条件 | 执行步骤与判定 |
| --- | --- | --- |
| [#14 UART](https://github.com/StKooofw/RM-EC/issues/14) | **NOT TESTED**。Board C 探针已改为 Horco。COM11 探针映射和 Board C 只读已验证。现场核实供电与隔离后，接入两板真实 DBUS、裁判对端和采样链路。MC02 新镜像写入受 #18 门禁约束，保持 **BLOCKED**。 | 锁定下文登记的 UART RX 专用候选。Board C 新路径 Sector 0/1 各两份全量读回及当前候选预期见下文。正式写入前按双板流程核对备份、恢复及目标现场条件。真实输入验收记录发送与接收、持续 RX、溢出、错误及恢复，另按工装判据核对 V1 与 MC02 921600。 |
| [#15 CAN](https://github.com/StKooofw/RM-EC/issues/15) | **NOT TESTED**。两板需隔离总线、端接、真实活动对端和抓帧设备。锁定下文登记的 CAN 实例候选。 | 对端核验帧和 ACK。分别记录发送终态、定序接收、接受和拒绝的过滤帧、FIFO 溢出以及硬件报告的 Bus-Off。恢复后重新验证新帧和 ACK。 |
| [#16 RS485](https://github.com/StKooofw/RM-EC/issues/16) | **NOT TESTED**。MC02 P4 新候选受 #18 约束。确认真实对端、终端、差分采样和 P4 模式。使用下文登记的异步 P4 候选，基线已含 #35 的 V1/异步所有权收敛。 | 先同步采集 DE/RE 与 A/B，测外部末位、线路释放和半双工周转。精确 USART2 内部 TC 到 A/B 释放的延迟需经同步校验的观测链路，保持待验，见 [RS485 工装判据](rs485-p4-bench-validation.md)。用真实对端验证应答、部分发送、中止和超时，恢复后对账一条独立的新应答。 |
| [#18 MC02 Flash 安全准入](https://github.com/StKooofw/RM-EC/issues/18) | 独立路径 **NOT TESTED / BLOCKED**，写入 **BLOCKED**。独立有线探针、实际线束和供电待确认。 | 按双板验收流程核对 MCU 身份、两次完整只读备份、哈希及恢复载荷。RA-02 取证附录由专项负责人受控提供。现场准入与写入门禁分别记录。 [双板验收流程](dual-board-validation.md#身份备份下载与恢复) |
| MC02 SPI2 DMA / BMI088 | **NOT TESTED**，当前新镜像受 #18 约束。锁定 DMA 候选、缓存配置及轮询对照。 | 对比同一传感器轮询与 DMA 的有效样本、超时、缓冲区内容和恢复后样本。负载窗口应记录缓存配置、可复现数据来源及错误计数。 |

双板 Topic 工装见 [PR #21](https://github.com/StKooofw/RM-EC/pull/21)。独立 RTOS 镜像中核对双订阅者的合并通知、过期和新消息恢复，保存两路调试结果和导出的 timeout、recover 日志。双板 **NOT TESTED**，MC02 受 #18 门禁。

## 2026-12-01 现场接线

现场确认两块板各接一只 Horco，Board C 原 ST-LINK 接线为历史记录。Windows 17:15（UTC+08:00）仅枚举到 COM5 对应的 Horco。现场重接后，17:22 枚举到 COM5 和 COM11，各对应独立的 Horco USB 复合设备及其 HID 接口。经现场对应关系和只读 SWD 核实，COM11 所属 Horco 连接 Board C。当前实物只有板卡与探针，示波器可按需增配。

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
