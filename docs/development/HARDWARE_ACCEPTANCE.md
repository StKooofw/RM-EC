# 集中硬件验收

此处登记当前候选的现场队列。候选以[项目台账](project-status.md)和[PR 依赖表](pr-dependencies.md)的准确 SHA 为准。镜像构建、目标身份、备份和恢复使用[双板验收流程](dual-board-validation.md)。历史板端结果保留在[执行日志](../architecture/execution-log.md)。

| Issue / 工作流 | 当前状态与前置条件 | 执行步骤与判定 |
| --- | --- | --- |
| [#14 UART](https://github.com/StKooofw/RM-EC/issues/14) | **NOT TESTED**。Board C 探针已改为 Horco。COM11 探针映射和 Board C 只读已验证。现场核实供电与隔离后，接入两板真实 DBUS、裁判对端和采样链路。MC02 新镜像写入受 #18 门禁约束，保持 **BLOCKED**。 | 锁定下文登记的 UART RX 专用候选。Board C 新路径 Sector 0/1 各两份全量读回及当前候选预期见下文。正式写入前按双板流程核对备份、恢复及目标现场条件。真实输入验收记录发送与接收、持续 RX、溢出、错误及恢复，另按工装判据核对 V1 与 MC02 921600。 |
| [#15 CAN](https://github.com/StKooofw/RM-EC/issues/15) | **NOT TESTED**。两板需隔离总线、端接、真实活动对端和抓帧设备。锁定下文登记的 CAN 实例候选。 | 对端核验帧和 ACK。分别记录发送终态、定序接收、接受和拒绝的过滤帧、FIFO 溢出以及硬件报告的 Bus-Off。恢复后重新验证新帧和 ACK。 |
| [#16 RS485](https://github.com/StKooofw/RM-EC/issues/16) | **NOT TESTED**。MC02 P4 新候选受 #18 约束。确认真实对端、终端、差分采样和 P4 模式。使用下文登记的异步 P4 候选，基线已含 #35 的 V1/异步所有权收敛。 | 先同步采集 DE/RE 与 A/B，测外部末位、线路释放和半双工周转。精确 USART2 内部 TC 到 A/B 释放的延迟需经同步校验的观测链路，保持待验，见 [RS485 工装判据](rs485-p4-bench-validation.md)。用真实对端验证应答、部分发送、中止和超时，恢复后对账一条独立的新应答。 |
| [#18 MC02 Flash 安全准入](https://github.com/StKooofw/RM-EC/issues/18) | 独立路径 **NOT TESTED / BLOCKED**，写入 **BLOCKED**。独立有线探针、实际线束和供电待确认。 | 按双板验收流程核对 MCU 身份、两次完整只读备份、哈希及恢复载荷。RA-02 取证附录由专项负责人受控提供。现场准入与写入门禁分别记录。 [双板验收流程](dual-board-validation.md#身份备份下载与恢复) |
| MC02 SPI2 DMA / BMI088 | **NOT TESTED**，当前新镜像受 #18 约束。锁定 DMA 候选、缓存配置及轮询对照。 | 对比同一传感器轮询与 DMA 的有效样本、超时、缓冲区内容和恢复后样本。负载窗口应记录缓存配置、可复现数据来源及错误计数。 |

双板 Topic 工装见 [PR #21](https://github.com/StKooofw/RM-EC/pull/21)。独立 RTOS 镜像中核对双订阅者的合并通知、过期和新消息恢复，保存两路调试结果和导出的 timeout、recover 日志。双板 **NOT TESTED**，MC02 受 #18 门禁。

## 轮式 Robot 与 BMI088 组合观测

两板 **HARDWARE VERIFICATION PENDING**。使用同一组合版本的 ELF、HEX 和哈希清单。启用 `RMEC_BMI088_EXAMPLE=ON` 的 Release 现场候选编译时保留优化和 NDEBUG，另加 `-g` 供 GDB 读取成员类型。若从既有 Release 补建带类型的 ELF，必须逐字节比对 HEX，再将新的 ELF 哈希与原装载载荷登记为同一候选。GDB 使用该 ELF 加载符号。Board C 继续保全 Sector 1，MC02 Flash 写入按 Issue #18 保持 **BLOCKED**。

在确认板卡、供电、探针、接线、执行器隔离、当前镜像和写前恢复预期后，按双板规程准备。用 GDB 连接获准的现场候选。在任务完成至少一次周期后暂停目标，把以下命令输出保存在同一 UTF-8 原始日志。启用 GDB 输出日志时保留完整内容。

使用支持 Python 的 `arm-none-eabi-gdb-py3.exe` 并保持 all-stop 模式。保留本次会话开始和结束的完整日志。示例为 Board C，DM-MC02 只有在 #18 准入后才使用 `dmmc02` 和对应 HEX。

```gdb
set trust-readonly-sections off
source tools/debug/robot-diagnostics.gdb
source tools/debug/robot-imu-capture.py
rmec-imu-snapshot 1 board_c "path/to/candidate.hex"
```

恢复运行至少 10 s。再次暂停，在同一日志执行 `rmec-imu-snapshot 2 board_c "path/to/candidate.hex"`。如果提示 `RMEC_IMU_SKIP`，恢复目标并重新暂停，直到取得所需编号的一行。每个编号只保留一次成功采集。两次记录使用同一连接和 GDB inferior。其间不复位、不重连、不切换目标。保存 `rmec_wheeled_tilt` 的轴向夹具位置、板卡朝向和独立线侧原始数据。

```powershell
python tools/team/imu_field_audit.py board-c-gdb.log --manifest candidate-sha256.csv `
    --board board_c --elf path/to/candidate.elf --hex path/to/candidate.hex
```

退出 0 表示快照检查通过，退出 1 表示已读出有效记录但有判据失败，退出 2 表示证据不完整。每条记录包含 GDB 所加载 ELF 的 SHA-256、两次暂停时目标 HEX 地址范围内实际读回的 SHA-256、MCU 身份及同一会话标记。只接受 V3 日志，旧版 V1 无镜像身份，V2 可能仅绑定 GDB 进程，均须重新采集。报告校验这些字段及目标计时运行窗、累计超预算次数增量、累计最大周期执行时间、任务栈记录余量和最新单位向上向量。最大执行时间自启动累计，两个端点的暂停不能替代板端连续时序和独立线侧证据。夹具精度、写后读回和主动执行器验收继续使用专用证据。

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

### Robot CAN 运行期恢复

双板为 **HARDWARE VERIFICATION PENDING**。选用与候选完整 SHA 和产物哈希匹配的轮式 Robot 静默镜像及双组主动台架镜像。主动台架断开实际电机和其他执行器，由隔离的 1 Mbit/s 总线对端回放反馈并独立抓取总线和错误事件。供电、端接、探针、备份及恢复按双板验收流程与 [CAN 工装判据](../architecture/ra04-can-bench-validation.md)执行。MC02 候选写入受 Issue #18 门禁约束。

1. 静默镜像回放有效反馈，记录任务计数和 CAN 代次。通过判据为监督更新且 Robot 发送帧为零条。
2. 主动台架提供有效 DBUS、裁判及四路具名反馈。显式使能，记录两组命令和 ACK，再按 CAN 工装判据由隔离台架复现控制器 Bus-Off。保全原始总线及错误帧记录，同时采集 `rmec_robot_can_last_fault`、`rmec_robot_can_generation`、`rmec_robot_can_status`、`rmec_robot_arm` 和故障槽。
3. 恢复正常线路后观测新代次。保持旧使能无效，分别保全 `0x200` 和 `0x1FF` 的零帧及 ACK。恢复后先发送有效反馈和 UART 输入，再发出新使能请求。通过判据为故障窗口与恢复条件满足前无新的非零命令，新使能后允许产生新命令。
4. 分别核对 FIFO 溢出与实际 Bus-Off。FIFO 溢出应重新建立空 FIFO 边界，新反馈进入监督时控制器代次保持原值。记录每次恢复时长、未确认结果及后续稳定窗口。取证结束后恢复原设备接线和已核对的镜像。
