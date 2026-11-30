# 集中硬件验收

此处登记当前候选的现场队列。候选以[项目台账](project-status.md)和[PR 依赖表](pr-dependencies.md)的准确 SHA 为准。镜像构建、目标身份、备份和恢复使用[双板验收流程](dual-board-validation.md)。历史板端结果保留在[执行日志](../architecture/execution-log.md)。

| Issue / 工作流 | 当前状态与前置条件 | 执行步骤与判定 |
| --- | --- | --- |
| [#14 UART](https://github.com/StKooofw/RM-EC/issues/14) | 2026-11-30 **NOT TESTED**。主机枚举仍见 ST-LINK 和 Horco COM5。现场待核实 Board C ST-LINK 到目标的线束及供电、执行器隔离，以及两板的真实 DBUS、裁判对端与采样链路。MC02 新镜像写入受 #18 门禁约束，保持 **BLOCKED**。 | 锁定通过独立复审的 #4/#9 组合候选。Board C Sector 0/1 各两份历史全量读回和恢复文件已离线逐字节复核，组合候选覆盖两个扇区且整扇区预期已生成。现场核实身份和隔离后，按双板流程新采两份写前读回，覆盖两个扇区。真实输入验收记录发送与接收、持续 RX、溢出、错误及恢复，另按工装判据核对 V1 与 MC02 921600。 |
| [#15 CAN](https://github.com/StKooofw/RM-EC/issues/15) | **NOT TESTED**。两板需隔离总线、端接、真实活动对端和抓帧设备。锁定包含 #5 已审修复的集成候选及 #10 工装。 | 对端核验帧和 ACK。分别记录发送终态、定序接收、接受和拒绝的过滤帧、FIFO 溢出以及硬件报告的 Bus-Off。恢复后重新验证新帧和 ACK。 |
| [#16 RS485](https://github.com/StKooofw/RM-EC/issues/16) | **NOT TESTED**。MC02 P4 新候选受 #18 约束。确认真实对端、终端、差分采样和 P4 模式。使用包含 #6 实现的集成候选及 #11 工装。 | 先同步采集 DE/RE 与 A/B，测外部末位、线路释放和半双工周转。精确 USART2 内部 TC 到 A/B 释放的延迟需经同步校验的观测链路，保持待验，见 [RS485 工装判据](https://github.com/StKooofw/RM-EC/blob/004925a4b1bd24b05ae6bc5658e94319c49691ad/docs/development/rs485-p4-bench-validation.md)。用真实对端验证应答、部分发送、中止和超时，恢复后对账一条独立的新应答。 |
| [#18 MC02 Flash 安全准入](https://github.com/StKooofw/RM-EC/issues/18) | 独立路径 **NOT TESTED / BLOCKED**，写入 **BLOCKED**。独立有线探针、实际线束和供电待确认。 | 按 [PR #3 安全附录](https://github.com/StKooofw/RM-EC/blob/f900229b65a995851b1d40431f4eac456299187c/docs/development/ra02-independent-probe-readiness.md)核对 MCU 身份、两次完整只读备份、哈希及恢复载荷。现场准入与写入门禁分别记录。 |
| MC02 SPI2 DMA / BMI088 | **NOT TESTED**，当前新镜像受 #18 约束。锁定 DMA 候选、缓存配置及轮询对照。 | 对比同一传感器轮询与 DMA 的有效样本、超时、缓冲区内容和恢复后样本。负载窗口应记录缓存配置、可复现数据来源及错误计数。 |

双板 Topic 工装见 [PR #21](https://github.com/StKooofw/RM-EC/pull/21)。独立 RTOS 镜像中核对双订阅者的合并通知、过期和新消息恢复，保存两路调试结果和导出的 timeout、recover 日志。双板 **NOT TESTED**，MC02 受 #18 门禁。

组合树 `64700005ced110951940f0c8290bc1964a66336d` 已在仓库外生成七个带哈希的 Debug 候选。对应 #14 三个 RX 诊断、#15 两板实例台架、#16 MC02 异步 RX-only 与 Echo。索引 `wire-acceptance-64700005/candidates.csv` 记录构建参数和 ELF/MAP/HEX。Board C 两个候选覆盖 Sector 0 和 1，MC02 五个候选覆盖 Sector 0。所有候选 **NOT TESTED**，MC02 写入 **BLOCKED**。

每次运行记录板卡版本、固件完整 SHA、构建参数、探针、接线、对端或仪器、输入参数、通过判据和原始日志或波形。Board C 共用窗口先 UART 后 CAN，切换前核对安全状态和备份。保持 Board C Sector 1 原始全量备份。软件结果按 PR 单独追踪。
