# 双板 Classic CAN 实例台架验收

本候选使用 [PR #5](https://github.com/StKooofw/RM-EC/pull/5) 的 `7d91ef9732587508ca9e7bb75fc29082472fab1c` 和[冻结合同](ra04-shared-contract.md)。应用层单个静态任务独占板级 CAN1 binding。验收镜像从两板现有 FreeRTOS CAN bench 入口启动，以静默模式上电。候选只使用 `0x6a0` 和 `0x6a1` 标准测试帧。源文件为 [`can_instance_validation.c`](../../application/can_bench/can_instance_validation.c)。

Board C 使用 `59d12b1adcd321dbf1f9e9166aef5eb95ab657bf` 的 `14.CAN/Src/can.c:31–49,75–136` 和该例程固定 HAL。DM-MC02 使用 `0ad8a919495c6da38f36b9352ca1118e490ef4c2` 的 `例程/CtrBoard-H7_CAN/Core/Src/fdcan.c:41–68,191–221`、`CtrBoard-H7_V1.0-240124.pdf` 和 RM-EC 锁定 H7 HAL `b716379524ba3549e4db11804889776ffeb239d1`。两板采用既有 PD0/PD1 AF9、1 Mbit/s Classic 和 FIFO0。bxCAN FIFO 深度 3，MC02 FDCAN 为 8。终端、硬件修订、探针及外部对端在实际台架记录中核实。

## 构建与观测

```powershell
cmake --preset f407-can-bench-debug -B out/build/f407-can-validation-debug -DRMEC_CAN_INSTANCE_VALIDATION=ON
cmake --build out/build/f407-can-validation-debug
cmake --preset dmmc02-can-bench-debug -B out/build/dmmc02-can-validation-debug -DRMEC_CAN_INSTANCE_VALIDATION=ON
cmake --build out/build/dmmc02-can-validation-debug
```

Release 候选使用独立 `-B` 路径和 `-DCMAKE_BUILD_TYPE=Release`。在调试会话中加载本次 ELF 的符号，镜像名称沿用 CAN bench。以 `rmec_can_validation_command` 和 `rmec_can_validation_report` 确认验收入口。记录完整 SHA、构建参数、ELF/HEX 哈希和目标运行状态。调试器只通过 `rmec_can_validation_command` 写入一个对齐的 32 位 RAM 字。等待 `running == false` 且命令字为 0，再写下一命令。每次接收命令都会清零该命令的报告计数并递增 `command_number`，切换前保存当前结果。

```gdb
p rmec_can_validation_report
set variable rmec_can_validation_command = 2
```

实时读取时确认报告读取前后的 `snapshot` 值相等且为偶数，或在采样窗口结束后停止目标再读取偶数快照。时序窗口内保持目标运行。`start_generation` 与 `start_rx_epoch` 表示命令观察的起点。`can` 保存当前实例诊断，完成 TX 场景后可能已处于下一代静默。`tx_last_ticket` 和 `last_tx` 保留发送代次。`tx_enqueued`、`tx_controller_terminal` 和 `tx_ack` 从已取到的终态分别累计。`command_status` 反映执行状态，经表中判据评定 PASS。RX 统计采用 RTOS 毫秒轮询时间，线速和 ACK 槽以独立采集的轨迹认定。

测试数据使用 DLC 8，格式为 `52 4d ec 04` 后接小端 32 位序号。对端用 `0x6a1` 发送带序号帧。混合 `0x6a0` 和 `0x6a1` 的过滤样本时，用这两类预期接受帧共用连续序号。保存对端原始记录、ACK 槽及板端报告。用于闭合软件 ACK 证据的对端应独立供电和采时，线路上只保留被测机、指定 ACK 对端与高阻监听器。测量前核实总线终端与共地。主动场景使用无电机或执行器的隔离总线。

| 场景与命令 | 操作与判据 |
| --- | --- |
| 静默与过滤，`1`，开机默认 | 先用单发对端和监听器确认匹配帧的 ACK 槽保持隐性。再增加独立 ACK 节点，混发 `0x6a0/0x6a1` 合法标准数据帧、`0x6a2` 标准数据帧、同基 ID 扩展帧及远程帧。以对端实际发出的帧数对照 `rx_probe`/`rx_peer` 精确计数。预期 `rx_unexpected`、`rx_bad_payload`、`rx_out_of_order` 和板端 `tx_accepted` 均为 0。 |
| 静默内部环回，`2` | 独立监听器观察板端无外发信号。`tx_accepted`、`tx_enqueued`、`tx_terminal`、`tx_controller_terminal`、`tx_sent` 和 `rx_probe` 各为 16，`tx_ack` 为 0。最后 RX 序号为 15，`rx_peer`、`rx_unexpected`、`rx_bad_payload`、`rx_out_of_order` 和 `tx_errors` 为 0，`restore_status` 为 `RMEC_OK`。窗口上限 100 ms。 |
| 物理 ACK，`3` | 启用唯一 ACK 对端后发一帧。对端确认 `0x6a0`、DLC 8、序号 0，监听器捕获显性 ACK 槽。板端受理、入队、控制器终态、`tx_sent`、`tx_ack` 各为 1。以 listen-only 对端另跑一次单发，保留错误或未确认终态和无显性 ACK 的对照；用分析仪核对每个被受理请求的线路尝试。一次缺 ACK 无法满足下述 bus-off 判据。 |
| RX 负载与过载，`1` / `4` | 用递增序号的匹配帧逐级提高实际输入帧率，保存持续时间、线速利用率、帧数、序号和 `rx_budget_hits`。指定负载点只有在观察到零溢出、零序号错位及收发计数一致时记录通过。`4` 暂停读取 250 ms，板保持静默。在暂停期间输入明显超过目标 FIFO 深度的一批连续帧。核对 `rx_read_paused_ms` 至 `rx_read_resumed_ms`、`can.rx_overrun_events` 增加、RX epoch 改变和 `rx_resync_steps` 非零。先停止注入并等待读空，再发送一批新序号，确认恢复接收。溢出计数记录锁存事件次数。精确丢帧数须根据完整线侧序号独立核算。 |
| 实际 bus-off 与显式恢复，`5` → `6` → `3` | `5` 在隔离故障台架最多提交 256 个独立请求，发送窗最多 1000 ms，每个请求的等待窗 20 ms。验证用独立故障夹具具备可重复使被测控制器进入 bus-off 的能力。保存总线轨迹、控制器 `ESR.BOFF` 或 `PSR.BO`/`IR.BO` 证据及板端 `RMEC_CAN_BUS_OFF`、`FAULTED`、受理数与终态数。移除故障后先保持空闲，确认代次不自行推进、无重发。保存故障报告后使用 `6`，确认 stop、deinit、init、start 成功且新代次静默。恢复独立 ACK 对端，显式使用 `3` 验证新代次单帧 ACK。故障夹具缺失或未观察到实际 bus-off 时，该项保持待验。 |

## 本轮证据和台架状态

| 验证 | 结果 |
| --- | --- |
| 根 Host `ctest --preset host-debug` | 104/104，含 4 项 CAN。新增 `rmec_ra04_can_validation_task` 从实际静态任务入口运行，使用真实实例状态机、可控 RTOS tick 和 CAN 模拟后端。验证静默启动、内部完成、ACK 与未确认、过载后读空恢复、bus-off 保持 claim、显式重启和下一代单发。两板寄存器用例另覆盖实际 BSP 配置及映射。 |
| ARM GCC 13.3.1 | 8/8。两板验收 Debug/Release、原 CAN bench Debug 和 Robot Debug。对 4 个验收 ELF 核查可执行入口、公开实例函数调用和板级 binding，默认镜像无验收命令符号。 |
| Board C 台架 | **NOT TESTED**。UART 当前占用台架，等待交接后依项目流程安排目标和镜像验证。 |
| DM-MC02 台架 | **BLOCKED**。RA-02 新镜像写入门禁有效。冻结阶段只构建候选。 |
| 独立对端与故障夹具 | 本轮没有已确认可用的对端、显性 ACK 轨迹或 bus-off 注入证据。双板物理行为待验。 |

每次实物验收分别保存目标型号及修订、镜像 SHA、接线及终端测量、探针/对端身份、命令号、时间、原始轨迹、计数与复验结论。设备不足时保留 **NOT TESTED**，门禁阻止时保留 **BLOCKED**。

## 台架预检和配对条件

2026-11-29 从 [PR #10 初始提交](https://github.com/StKooofw/RM-EC/commit/2f29a3189ec993971b0801ef2d9c411755e32e8e) 的镜像复核四个 ELF。板端启动调用现有 `rmec_can_bench_create_task` 并落到本候选的 `validation_task`。候选链接 Board C `rmec_board_c_can1_binding` 或 MC02 `rmec_dmmc02_can1_binding`，在任务内调用实际实例生命周期、发送和接收入口。双板默认静默又经诊断任务 Host 回放验证。构建后的离线检查可复用下列命令，`<elf>` 和 `<hex>` 指向同一次构建。

```text
arm-none-eabi-nm --defined-only <elf>
arm-none-eabi-objdump -d <elf>
python tools/debug/firmware_evidence.py inspect board_c <hex>
python tools/debug/firmware_evidence.py inspect dmmc02 <hex>
ctest --preset host-debug -R ^rmec_ra04_can_ --output-on-failure
```

四份 HEX 校验和、构建 SHA-256 与既有记录相符。Board C 的 Debug 与 Release 分别止于 `0x080051cf` 和 `0x080044bf`，均涉及 Sector 0 和 Sector 1。两份 MC02 候选均位于 Sector 0。Windows 主机仅做 PnP 和串口枚举，发现 STM32 ST-LINK 和 COM5 USB 串口。目标身份、对端适配器及 ACK 与故障注入能力待现场确认。原始枚举、HEX 报告和日志保存在本机忽略目录。

| 台架职责 | 接入时核验与所需记录 |
| --- | --- |
| 被测目标与占用 | Board C 由 UART 持有，待主控确认隔离时段和交接，再核对目标身份、现有镜像与两个扇区的可恢复备份。DM-MC02 新镜像写入继续 **BLOCKED**，按 RA-02 核验探针独立性与放行。 |
| 发送与独立监听 | 配对可切换 normal/listen-only 的 1 Mbit/s Classic 对端与可判 ACK 槽的采集设备。核实测试总线边界、无执行器、接线、终端和共同时间参照。记录控制器终态、线侧显性 ACK 和对端实际接收序号。若需证明对端业务处理，另保存与同一序号关联的对端应用日志或有定义的应用应答，本候选验收以链路为止。 |
| 过滤与过载 | 低速过滤基准逐项记录标准匹配、标准非匹配、扩展和远程帧。提高帧率时固定并记录每档实际速率与样本数。暂停读取窗的旧帧与读空后的恢复帧使用可区分的序号段。 |
| 受控错误 | 首先采集单发无 ACK 对照。另安排能在隔离条件下重复产生实际 bus-off 的故障夹具。故障窗口内记录线侧错误、控制器状态、实例代次及唯一终态。停注入后获取静默等待阶段、显式恢复和恢复后单发的独立证据。 |

[PR #7](https://github.com/StKooofw/RM-EC/pull/7) 当前头 `286bf6b3642c964c2aedc3d9d42a4df305d95515` 已包含 PR #5 的 `7d91ef9732587508ca9e7bb75fc29082472fab1c`。PR #10 的诊断提交位于独立分支，两个 PR 从该 CAN 实现基线起的 CAN 路径增量无重叠。主控组合时使用 PR #10 的诊断增量，CAN 实现由 #7 的祖先提供。
