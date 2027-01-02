# 双板 Classic CAN 实例台架验收

本候选使用 [PR #5](https://github.com/StKooofw/RM-EC/pull/5) 的 `7d91ef9732587508ca9e7bb75fc29082472fab1c` 和[冻结合同](ra04-shared-contract.md)。应用层单个静态任务独占板级 CAN1 binding。验收镜像从两板现有 FreeRTOS CAN bench 入口启动，以静默模式上电。接收过滤匹配 `0x6a0` 和 `0x6a1`，命令 11 另发 `0x6a2` 标准测试帧。源文件为 [`can_instance_validation.c`](../../application/can_bench/can_instance_validation.c)。

Board C 使用 `59d12b1adcd321dbf1f9e9166aef5eb95ab657bf` 的 `14.CAN/Src/can.c:31–49,75–136` 和该例程固定 HAL。DM-MC02 使用 `0ad8a919495c6da38f36b9352ca1118e490ef4c2` 的 `例程/CtrBoard-H7_CAN/Core/Src/fdcan.c:41–68,191–221`、`CtrBoard-H7_V1.0-240124.pdf` 和 RM-EC 锁定 H7 HAL `b716379524ba3549e4db11804889776ffeb239d1`。两板采用既有 PD0/PD1 AF9、1 Mbit/s Classic 和 FIFO0。bxCAN FIFO 深度 3，MC02 FDCAN 为 8。终端、硬件修订、探针及外部对端在实际台架记录中核实。

## MC02 Classic CAN 接收边界

FIFO0 使用阻塞模式，每个元素为两个头字和 8 字节载荷。固定 HAL 的 `HAL_FDCAN_GetRxMessage` 会将 DLC 9–15 映射为 12–64 字节。旧端口和实例端口现在都在调用 HAL 前检查队首 DLC。超长时仅确认当前索引并返回 `RMEC_ERROR_HARDWARE`，不交付载荷。实例端口还须经过原有读空重同步。

实板负例需能保留原始 DLC 的 Classic CAN 对端和独立监听记录。用匹配 ID 发 DLC 9、15 的经典数据帧（线上最多 8 字节），每次等接收端报告错误、读空后再发带新序号的合法 DLC 8 帧。核对坏帧未被交付、后续帧正常、无溢出，分别记录旧端口和实例端口。若对端把 DLC 改为 8 或无法确认线侧 DLC，记录 NOT TESTED。普通标准 ID 掩码试次不覆盖该项。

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

实时读取时确认报告读取前后的 `snapshot` 值相等且为偶数，或在采样窗口结束后停止目标再读取偶数快照。时序窗口内保持目标运行。`start_generation` 与 `start_rx_epoch` 表示命令观察的起点。`can` 保存当前实例诊断，完成 TX 场景后可能已处于下一代静默。`tx_last_ticket` 和 `last_tx` 保留发送代次。`tx_enqueued`、`tx_controller_terminal` 和 `tx_ack` 从已取到的终态分别累计。`command_status` 反映工装操作结果，经表中判据评定 PASS。RX 统计采用 RTOS 毫秒轮询时间，线速和 ACK 槽以独立采集的轨迹认定。故障窗口还单独保留 `bus_off_detected_ms` 与 `bus_off_generation`。恢复字段只有成功执行 stop/deinit/init/start 并打开新代次统计后才有效，接收帧还需有相同的 `rx.generation` 且通过 ID 与 payload 检查，之后计入 `recovery_rx_frames` 和 `recovery_rx_first_ms`。命令 6 返回 BUSY 时不会创建恢复代次，也不会归属其后的普通 RX。

接收、静默轮询和切回静默前的最后一次停机检查都可能首次观察到 Bus-Off。即使停机已成功静默控制器，仍保留该代次和首次观察时间，未完成的发送终态归原命令。故障后只接受命令 6 恢复。若恢复启动失败并回滚到 STOPPED，排除故障后仍需再次执行 6，不能用主动发送命令重新启动。静默恢复后再次故障会停止本次恢复接收统计，并记录新故障代次。

测试数据使用 DLC 8，格式为 `52 4d ec 04` 后接小端 32 位序号。对端用 `0x6a1` 发送带序号帧。混合 `0x6a0` 和 `0x6a1` 的过滤样本时，用这两类预期接受帧共用连续序号。保存对端原始记录、ACK 槽及板端报告。用于闭合软件 ACK 证据的对端应独立供电和采时，线路上只保留被测机、指定 ACK 对端与高阻监听器。测量前核实总线终端与共地。主动场景使用无电机或执行器的隔离总线。

### 命令 7 双板互作 ACK 对端

只在两板专用、执行器断开的 Classic CAN 1 Mbit/s 总线上使用。断电核对两端终端及接口标识，Board C CAN1 与 MC02 P2 CAN1 的 H、L、信号地分别对应，电源脚不互接。两板分别供电，使用各自 Horco 和匹配的 ELF。先确认两个控制器均静默、无待发请求。普通模式可能应答过滤范围之外的有效帧，禁止接入在役网络。

1. 接收板写命令 7，确认新报告 `running=true`、`mode=RMEC_CAN_ACTIVE`、启动成功且时基推进。在接下来的 15 秒任务时间内保持运行，不暂停 CPU。此模式不提交数据帧。两板均用命令 3 时没有稳定的接收窗口。
2. 发送板在窗口内按下节写唯一序号和命令 3。只发一次，保存双方报告原件。等待接收板自行返回静默，再交换角色并使用新序号。错过窗口时该试次作废，保留日志。
3. 每个方向须核对发送板单次控制器发送成功与 `tx_ack=1`，接收板 `rx_probe=1`、首末序号均匹配、`rx_peer=rx_bad_payload=rx_out_of_order=tx_accepted=0`。双方无硬件错误或丢帧，命令与恢复成功并回到静默。无帧即使命令成功也未通过。出现 Bus-Off 时保留故障现场，按命令 6 恢复。

双板报告仅证明控制器与对端应用观察结果。独立 ACK 槽、重发、过滤负例、过载和 Bus-Off 仍按各自场景采证。

### 命令 8 和 9 双板 FIFO 溢出与恢复

沿用命令 7 的隔离总线条件。命令 8 在普通模式中应答，不提交数据帧。15 秒窗口内首次读到有效序号且剩余时间超过 250 ms 时暂停取 FIFO 一次，任务延时 250 tick 后继续读取。命令 9 在 100 ms 窗口内按命令 3 的格式最多提交 16 个连续序号，每笔终态后才提交下一笔。均按原规则返回静默或保留故障。

1. 接收板先用命令 7 配合发送板命令 9，核对 16 次成功、16 个连续接收序号、无溢出。保存两侧报告。
2. 接收板改用命令 8，确认已进入普通模式，记录同一代次的 RX epoch、溢出计数。发送板用新序号执行命令 9。核对 16 次 ACK、暂停及恢复时标、溢出计数增加、原代次内 epoch 变化、重同步和读空。先保存活动窗口的数据，返回静默本身也会改变 epoch。
3. 在读空后且仍在原窗口时，用命令 9 发另一段序号，确认新段完整接收，旧积压未被当作新帧。两端交换角色。独立速率、精确丢帧数和静默命令 4 的第三方 ACK 场景另验。

### 双板标准 ID 过滤

在命令 7 的隔离条件下，接收板开启命令 7。发送板依次执行单发命令 3、11、10，每笔完成并保存报告后才发下一笔。三帧均为标准数据帧，使用不同的序号，命令 3 与 10 的序号连续，命令 11 另用不重叠序号。命令 11 只用于隔离总线上的拒收测试。

| 命令 | ID | 预期累计 rx_probe / rx_peer |
|---|---|---|
| 3 | 0x6a0 | 1 / 0 |
| 11 | 0x6a2 | 1 / 0 |
| 10 | 0x6a1 | 1 / 1 |

三笔均须确认控制器 ACK。每笔后在发送间隙读取接收端一致快照，确认仍处于同一活动代次，RX epoch 不变，读空时标推进，无错误、重同步、溢出、意外帧或乱序。交换角色复测。只覆盖普通模式标准 ID 掩码，静默、扩展和远程帧及独立 ACK 采集另验。

### 命令 3 单帧发送、ACK 槽和对端接收对账

Board C 与 MC02 的命令 3 固件候选编入一次性试次序号。调试器在 command 3 启动前向 `rmec_can_validation_sequence` 写入一个未使用过的 32 位值。报告记录稳定的 `tx_sequence_base` 和 `tx_last_sequence`，同一值编码到 `0x6a0` 帧数据末四字节。每个 ACK 或 listen-only 试次使用不同值，避免上一轮线侧波形被重用或混淆。

单次试验分别保存板端报告、分析仪原始数据和解码尝试轨迹、指定对端原始接收记录及解码文件。保证隔离总线中只有被测板、一个指定 ACK 对端和高阻分析仪。分析仪应能逐次解码重试帧，并观测对应 ACK 槽显隐。若仪器无法可靠给出 ACK 槽，保留原始波形，`ack_slot` 只能由可复核的解码步骤填写。对端日志须通过设备接口确认总线接收了该唯一序号，并保留对端型号、接口固件和原始记录。所有原始数据先保存，再生成规范 CSV，不删行、不改序、不拼接不同窗口。

命令前将上次报告存档，清除上一报告后进入 CAN bench，确认当前无待发请求。记录分析仪与对端开始/结束时间以及当前 CAN generation。生成一次性序号并用调试器写入 `rmec_can_validation_sequence`，随后写 `rmec_can_validation_command = 3`。例如使用 `set variable rmec_can_validation_sequence = 0xC0FFEE01` 和 `set variable rmec_can_validation_command = 3`。等待该命令完成且 `running == false`。取得同一命令号的两个稳定偶数报告快照，确认其间 snapshot 推进。只在新 `command_number`、一个受理请求及一个完整控制器终态均核实时判定。命令 3 完成后 CAN 恢复为静默模式。

规范输入由 `tools/team/can_active_tx_audit.py` 对账。分析仪 CSV 固定列为 `attempt,elapsed_us,can_id,id_format,frame_type,dlc,data_hex,ack_slot`，每行一笔线侧 TX 尝试。attempt 连续编号，时间按分析仪微秒时钟单调递增，`ack_slot` 为 `dominant` 或 `recessive`。对端接收 CSV 固定列为 `elapsed_us,origin,can_id,id_format,frame_type,dlc,data_hex`，每行须显式标注匹配 `--peer-name` 的适配器，记录实际收到的帧。对端时钟需使用分析仪共同基准，或按已验证的时钟偏差换算，同时保留原始时间戳与换算说明。板端 JSON 使用 `rmec-can-active-tx-report/v1`，含同一完整 command 3 的两个 stable snapshots、与 CSV 共用的 `window`、试次序号、tx ticket 和终态。运行方式如下。

```powershell
python tools/team/can_active_tx_audit.py --mode ack `
  --analyzer out/can/attempts.csv --peer out/can/peer-rx.csv `
  --board out/can/board-report.json `
  --analyzer-original out/can/analyzer-original.bin `
  --peer-original out/can/peer-original.log `
  --analyzer-source "analyzer 型号/固件/通道/解码依据" `
  --peer-name "唯一 ACK 对端与接收接口"
```

`--mode ack` 通过必须同时满足板端受理和控制器成功终态对应同一 ticket/试次序号，板端 `link_ack` 与 `tx_ack` 为 1，唯一 ACK 对端收到恰好一帧同 ID、DLC 和数据，分析仪观察到恰好一次显性 ACK。若期间有重试，各次尝试必须承载相同的序号和数据，唯一显性 ACK 必须对应最后一次尝试。`--mode listen-only` 是配套负对照。板端须记录一次超时后的 FAILED、UNCONFIRMED 或 CANCELLED 终态，停止原因是等待超时，所有 ACK 槽均为隐性，对端接收数为 0，CAN 实例无 fault。负对照与 ACK 正试次分别保存。

将两份原始采集、两份解码 CSV 和板端报告分别保存为独立文件。报告输出使用单独路径，避免覆盖任何输入。两份 CSV 使用共同时间基准，分析仪 `elapsed_us` 记录各次尝试的起点，对端收帧时间须达到获得显性 ACK 的那次尝试的起点。微秒记录的相同时间戳可通过此顺序检查。

该对账器校验板端 accepted/enqueued/controller-terminal/link-ACK 计数、实际 TX ticket、分析仪每次尝试、ACK 槽和指定对端接收的同一序号，并分别为原始文件及解码文件保留 SHA-256。**它不能自动证明解码 CSV 来自所附的原始波形或 peer 日志。** 结果 JSON 的 `raw_decode_binding.status=MANUAL_REVIEW_REQUIRED` 明确此关系必须由独立审查者从原始采集人工核验。`passed` 只表示输入的解码记录及 board report 一致。它不代表电机协议应用已处理该帧，也不代替整车验收。保存代码修改前后的实际固件 SHA 和对应 ELF/HEX 摘要。

`rx_probe` 和 `rx_peer` 按匹配 ID 计数，匹配 ID 的坏载荷另计入 `rx_bad_payload`。每条命令用第一条有效载荷帧建立序号起点和 `rx_first_ms`，后续有效帧才检查序号是否连续。确认该命令已有有效帧可检查 `rx_probe + rx_peer - rx_bad_payload`，RTOS tick 回绕时 `rx_first_ms` 可以为 0。

### 命令 1 静默过滤离线对账

`tools/team/can_silent_audit.py` 将对端记录的 Classic CAN 帧与同一观察窗内命令 1 的板端报告计数对账。它只接受 UTF-8 CSV，列名及顺序固定为 `elapsed_us,origin,id_format,frame_type,can_id,dlc,data_hex`。每行代表对端实际发出的一帧，`origin` 必须与 `--peer` 相同，`id_format` 为 `standard` 或 `extended`，`frame_type` 为 `data` 或 `remote`，CAN ID 用十六进制，数据字段用连续十六进制字节。时间为单调微秒。不要删帧或重排原始文件。

在整个对账窗开始和结束各保存一份稳定板端报告，并用以下 JSON 封装两份快照。快照保留调试器导出的报告字段，至少包含示例中的键。`before` 和 `after` 必须是同一已完成的命令 1，`snapshot` 为不同的偶数值。`before` 的 `rx_probe + rx_peer - rx_bad_payload` 必须为 0，表明本命令尚无有效 RX 序号起点，窗口内首条有效帧可独立建立序号基准。命令期间不应在采集窗口外发送匹配帧。报告窗和 CSV 都使用采集设备的单调微秒时钟，且观察窗必须为正时长并包含至少一条对端帧记录。

```json
{
  "schema": "rmec-can-silent-report-window/v1",
  "window": {"start_us": 0, "end_us": 1000000},
  "before": {
    "snapshot": 2, "command_number": 1, "command": 1, "running": false,
    "command_status": 0, "mode": 0, "rx_probe": 0, "rx_peer": 0,
    "rx_unexpected": 0, "rx_bad_payload": 0, "rx_out_of_order": 0,
    "rx_hardware_errors": 0, "rx_resync_steps": 0, "rx_budget_hits": 0,
    "tx_accepted": 0, "rx_last_sequence": 0,
    "can": {"state": 2, "generation": 3, "rx_epoch": 4, "rx_overrun_events": 0}
  },
  "after": {
    "snapshot": 4, "command_number": 1, "command": 1, "running": false,
    "command_status": 0, "mode": 0, "rx_probe": 2, "rx_peer": 1,
    "rx_unexpected": 0, "rx_bad_payload": 0, "rx_out_of_order": 0,
    "rx_hardware_errors": 0, "rx_resync_steps": 0, "rx_budget_hits": 0,
    "tx_accepted": 0, "rx_last_sequence": 2,
    "can": {"state": 2, "generation": 3, "rx_epoch": 4, "rx_overrun_events": 0}
  }
}
```

运行时保留原始采集文件、规范 CSV 和报告 JSON。`--source-declaration` 描述对端设备、记录工具及导出过程。结果 JSON 记录这三份输入文件的 SHA-256、来源声明、预期计数、板端计数差值和差异。示例命令如下。

```powershell
python tools/team/can_silent_audit.py `
  --original evidence/peer-original.log `
  --capture evidence/peer.csv `
  --report evidence/command-1-window.json `
  --source-declaration "peer model/revision; capture tool/version; exported without row edits" `
  --peer peer-a `
  --output evidence/command-1-audit.json
```

判定按实际工装 `record_rx` 行为执行。标准数据帧中 ID `0x6a0` 和 `0x6a1` 分别对应 `rx_probe` 和 `rx_peer`，即使载荷无效也先计 ID；无效载荷另计 `rx_bad_payload`。有效载荷要求 DLC 8、前缀 `52 4d ec 04` 及小端序号。其他 ID、扩展帧和远程帧属于硬件过滤样本，期望不进入软件接收计数。报告分别给出 `aggregate_counters_match` 与 `complete_filter_coverage`。完整过滤覆盖要求采集到 `0x6a0/0x6a1` 标准数据接受样本、非匹配标准数据、相同 ID 扩展数据帧和相同 ID 标准远程帧。相同 ID 的扩展远程帧单独分类，不能代替扩展数据或标准远程样本。只有窗口内计数与末序号对账成功、无错误诊断，且各必要接受/拒收类别均有样本时，整体 `passed` 才为真。命令 1 的软件发送受理增量必须为 0。低速观察窗中不应有 overrun、硬件错误、读 FIFO 重同步或 RX budget hit，RX epoch 与实例代次须保持不变。工具只核对聚合软件计数和有效序号诊断，不证明逐帧控制器接收身份。

该离线结果不能证明 ACK 槽、总线错误、执行器或对端业务行为，也不能证明 Bus-Off 或其恢复。ACK 和物理状态仍需独立监听设备及控制器状态证据。工具的完整正向、过滤类别缺项、计数差异、坏载荷、窗口/来源不匹配、有效帧起点与不稳定报告样本由 `python -m unittest tools.team.test_can_silent_audit -v` 覆盖。

| 场景与命令 | 操作与判据 |
| --- | --- |
| 静默与过滤，`1`，开机默认 | 先用单发对端和监听器确认匹配帧的 ACK 槽保持隐性。再增加独立 ACK 节点，混发 `0x6a0/0x6a1` 合法标准数据帧、`0x6a2` 标准数据帧、同基 ID 扩展帧及远程帧。以对端实际发出的帧数对照 `rx_probe`/`rx_peer` 精确计数。预期 `rx_unexpected`、`rx_bad_payload`、`rx_out_of_order` 和板端 `tx_accepted` 均为 0。 |
| 静默内部环回，`2` | 独立监听器观察板端无外发信号。`tx_accepted`、`tx_enqueued`、`tx_terminal`、`tx_controller_terminal`、`tx_sent` 和 `rx_probe` 各为 16，`tx_ack` 为 0。最后 RX 序号为 15，`rx_peer`、`rx_unexpected`、`rx_bad_payload`、`rx_out_of_order` 和 `tx_errors` 为 0，`restore_status` 为 `RMEC_OK`。窗口上限 100 ms。 |
| 物理 ACK，`3` | 在命令前给一次性试次序号，再启用唯一 ACK 对端并发一帧 `0x6a0`、DLC 8。监听器捕获显性 ACK 槽，对端按同一序号确认收帧。板端受理、入队、控制器终态、`tx_sent`、`tx_ack` 各为 1。以 listen-only 对端另跑一个新的序号，保留超时失败/未确认终态和无显性 ACK 的对照；用分析仪核对每个被受理请求的线路尝试。一次缺 ACK 无法满足下述 bus-off 判据。 |
| RX 负载与过载，`1` / `4` | 用递增序号的匹配帧逐级提高实际输入帧率，保存持续时间、线速利用率、帧数、序号和 `rx_budget_hits`。指定负载点只有在观察到零溢出、零序号错位及收发计数一致时记录通过。`4` 暂停读取 250 ms，板保持静默。在暂停期间输入明显超过目标 FIFO 深度的一批连续帧。核对 `rx_read_paused_ms` 至 `rx_read_resumed_ms`、`can.rx_overrun_events` 增加、RX epoch 改变和 `rx_resync_steps` 非零。先停止注入并等待读空，再发送一批新序号，确认恢复接收。溢出计数记录锁存事件次数。精确丢帧数须根据完整线侧序号独立核算。 |
| 实际 bus-off 与显式恢复，`5` → `6` → 新 RX → 可选 `3` | `5` 在隔离故障台架最多提交 256 个独立请求，发送窗最多 1000 ms，每个请求的等待窗 20 ms。验证用独立故障夹具具备可重复使被测控制器进入 bus-off 的能力。保存总线轨迹、控制器 `ESR.BOFF` 或 `PSR.BO`/`IR.BO` 证据及板端 `bus_off_detected_ms`、`bus_off_generation`、`FAULTED`、受理数与终态数。移除故障后先保持空闲，确认代次不自行推进、无重发。保存故障报告后使用 `6`，确认 stop、deinit、init、start 成功且新代次静默，并记录恢复耗时和代次。保持命令 6 的恢复报告不变，在恢复后的静默代次输入新序号帧，确认 `recovery_generation` 未变、记录 `recovery_rx_first_ms` 后保存该报告。可选地再使用 `3` 验证后续新代次单帧 ACK。命令 3 会开启新的报告，因此必须先保存命令 6 的恢复 RX 证据。故障解除至首个有效 RX/ACK 的线侧延时仍由外部采集时钟核算。故障夹具缺失或未观察到实际 bus-off 时，该项保持待验。 |

## 本轮证据和台架状态

命令 4 读空后和命令 6 进入新代次后，分别发送一批与故障前序号不同的连续测试帧。用同一条命令的稳定报告将 `rx_first_sequence` 和 `rx_last_sequence` 与外部捕获逐项核对，同时检查有效帧数和 `rx_out_of_order`。首帧字段保存通过 ID 和载荷检查的第一帧，即使后续还有有效帧。首帧序号可以为 0，是否已收到有效帧由计数判定。命令 6 还须核对 `recovery_rx_frames`、`recovery_rx_first_ms` 以及对应代次。线侧时间以外部采集为准。

| 验证 | 结果 |
| --- | --- |
| 根 Host `ctest --preset host-debug` | 104/104，含 4 项 CAN。新增 `rmec_ra04_can_validation_task` 从实际静态任务入口运行，使用真实实例状态机、可控 RTOS tick 和 CAN 模拟后端。验证静默启动、内部完成、ACK 与未确认、过载后读空恢复、bus-off 保持 claim、显式重启和下一代单发。两板寄存器用例另覆盖实际 BSP 配置及映射。 |
| ARM GCC 13.3.1 | 8/8。两板验收 Debug/Release、原 CAN bench Debug 和 Robot Debug。对 4 个验收 ELF 核查可执行入口、公开实例函数调用和板级 binding，默认镜像无验收命令符号。 |
| Board C 台架 | **NOT TESTED**。UART 当前占用台架，等待交接后依项目流程安排目标和镜像验证。 |
| DM-MC02 台架 | 该阶段历史记录为 **BLOCKED**。Issue #18 已关闭，候选可按项目 Horco 写入流程部署。 |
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
| 被测目标与占用 | Board C 由 UART 持有，待协调隔离时段和交接，再核对目标身份、现有镜像与可恢复备份。DM-MC02 候选按 Horco 流程逐次核对目标和扇区。 |
| 发送与独立监听 | 配对可切换 normal/listen-only 的 1 Mbit/s Classic 对端与可判 ACK 槽的采集设备。核实测试总线边界、无执行器、接线、终端和共同时间参照。记录控制器终态、线侧显性 ACK 和对端实际接收序号。若需证明对端业务处理，另保存与同一序号关联的对端应用日志或有定义的应用应答，本候选验收以链路为止。 |
| 过滤与过载 | 低速过滤基准逐项记录标准匹配、标准非匹配、扩展和远程帧。提高帧率时固定并记录每档实际速率与样本数。暂停读取窗的旧帧与读空后的恢复帧使用可区分的序号段。 |
| 受控错误 | 首先采集单发无 ACK 对照。另安排能在隔离条件下重复产生实际 bus-off 的故障夹具。故障窗口内记录线侧错误、控制器状态、实例代次及唯一终态。停注入后获取静默等待阶段、显式恢复和恢复后单发的独立证据。 |

[PR #7](https://github.com/StKooofw/RM-EC/pull/7) 当前头 `286bf6b3642c964c2aedc3d9d42a4df305d95515` 已包含 PR #5 的 `7d91ef9732587508ca9e7bb75fc29082472fab1c`。PR #10 的诊断提交位于独立分支，两个 PR 从该 CAN 实现基线起的 CAN 路径增量无重叠。主控组合时使用 PR #10 的诊断增量，CAN 实现由 #7 的祖先提供。

## Issue #15 首批离线核对（2026-11-29）

两板候选各只启用一个物理控制器。Board C 的 CAN1 为 bxCAN，AF9 走 PD0/PD1，APB1 为 42 MHz，名义位时间为 `3 × (1+10+3)`，采样点约 78.6%。固定例程可确认 MCU 接线和时序，现场板卡修订、收发器供电和端接仍待核对。DM-MC02 的 FDCAN1 使用 Classic，AF9 走 PD0/PD1，内核取 HSE 24 MHz，名义位时间为 `1 × (1+17+6)`，采样点 75%。固定 V1.0 图纸的 CAN1 电路标出 U1、P2、CAN1_H/L 和 120 Ω 支路。待确认实际板卡版本、支路装配及收发器供电。来源见本页固定参考和 [CAN 板级说明](../modules/can_bench.md)。

线侧开始前记录板卡及对端型号和修订、对端收发模式、无执行器隔离、CAN_H/L 和参考地、收发器电源及测试线拓扑。断电分别测量两端端接，再测总线 CAN_H 对 CAN_L，两个 120 Ω 并联的名义结果为 60 Ω。独立监听设备需能记录 ACK 槽和错误帧，对端需能产生所需帧格式、序号和速率。保留原始轨迹、对端日志、板端报告、测试时长和共同时间参照。端接依据见 [TI SLLA270 §4.5](https://www.ti.com/lit/an/slla270/slla270.pdf)。

| Issue #15 场景 | 可用证据与缺口 |
| --- | --- |
| ACK、发送完成与失败 | 命令 `3` 每次只受理一个请求。保存 `tx_accepted`、`tx_enqueued`、`tx_controller_terminal`、`last_tx.outcome`、`last_tx.stop_reason` 与 `tx_ack`，用外部序号和 ACK 槽核对物理发送及指定对端接收。以 ACK 对端的 normal 与 listen-only 分别运行。对端业务处理需对应应用记录。`command_status` 反映工装操作状态。超时统计按单发记录中的 `RMEC_CAN_TX_TIMEOUT` 计数。命令 `5` 只保存最后一笔终态及按结果汇总的计数，整窗逐请求的停止原因与时间需补采。 |
| 静默 RX 与过滤 | 命令 `1`。逐类发匹配标准数据帧、非匹配 ID、同基 ID 扩展帧和远程帧，保存实际上线路的帧类和序号。按对端日志核对 `rx_probe`、`rx_peer`、`rx_unexpected` 与 `rx_bad_payload`。静默 ACK 结论来自线侧采集。 |
| 过载及错误计数 | 命令 `1` 测各负载档并记录线速或帧率、样本长度和时长，命令 `4` 复现暂停取 FIFO。保留过载锁存事件、RX epoch、消费恢复计数和读空时标。精确丢帧数按线侧发出的序号与板端接收结果核算，若现有累计及末帧字段无法重建中间序号，则分段取样或将精确值标记未知。错误分类和 TEC/REC 趋势需额外硬件证据。 |
| 对端停止、断开与重连 | 先静默收一批定序帧，记录快照。控制对端停止或断开后，用同一诊断命令观察无新 RX、记录断开事件和端接状态，另用单发留取 TX 结果。恢复对端后再次验证静默 RX 及主动单发 ACK。工装没有物理断线探针或上层 freshness watchdog，记录观察区间和外部事件来源。 |
| bus-off 与恢复时延 | 使用 `5`，保存板端 `FAULTED` 与 `RMEC_CAN_BUS_OFF`、硬件 `ESR.BOFF` 或 `PSR.BO`/`IR.BO`，并保存故障注入和停止注入时刻。报告中的 `bus_off_detected_ms` 和 `bus_off_generation` 标出工装首次观察到的故障。先等待一段可观测的静默期，确认代次保持且无旧帧重发。`6` 的 `recovery_duration_ms`（毫秒回绕差）表示显式恢复命令耗时，`recovery_generation` 只在成功恢复后有效。保持恢复报告并在同一新代次输入定序 RX 帧，等待 `recovery_rx_frames` 增加且取得稳定快照。重复 `6` 若返回 BUSY，不会重新打开恢复统计，期间收到的正常帧不算恢复帧。记录 `recovery_rx_first_ms` 后才可选运行 `3` 验证后续 TX 与显性 ACK。`3` 会重置单命令报告并创建下一个 CAN 代次，不能先运行它再读取命令 6 的恢复证据。故障解除至首次有效 RX 和首次显性 ACK 分别用关联的外部时间基准计算。硬件 bus-off 到软件发现的精确延迟需要同基准的两端事件采样，目前板端时间为有界轮询观测值。 |
| 多实例资源 | 两板本镜像分别只绑定 CAN1/FDCAN1。物理 claim 冲突已有 Host 和寄存器替身证据。当前配置没有第二实体控制器，因此本轮双实体并发判据不适用。 |

当前 Board C 等主控完成 UART 窗口交接。历史 Sector 0/1 双读与归档一致，历史静默内环回 128/128，适用于原镜像。PR #10 候选的内环回和线侧验收均待执行。现场未确认独立 CAN 对端、端接实测、执行器隔离、ACK 采集和 bus-off 夹具。Issue #18 已关闭，MC02 CAN 候选按正常 Horco 流程部署，物理总线验收仍为 **HARDWARE VERIFICATION PENDING**。原始物证保存在仓库外的台架记录，Host 诊断回放保留软件证据属性。参考 [Issue #15](https://github.com/StKooofw/RM-EC/issues/15) 和 [Issue #18 关闭记录](https://github.com/StKooofw/RM-EC/issues/18)。

核对时 `main` 与 `develop` 均为 `93ec76f6d7b449d34475d98623d6636725d0ed80`。#4 目标为 `develop`，其头 `d8f7280660deb25b2c680451983eaef3fb3779d8` 是 #7 的直接审查基线。#5 的 CAN 实现头 `7d91ef9732587508ca9e7bb75fc29082472fab1c` 已是 #7 的祖先，同时是 #10 当前基线。#10 的增量尚未进入 #7。合并前由总控复核，并完成 ChatGPT 独立审查、反馈修复和复审。[PR #4](https://github.com/StKooofw/RM-EC/pull/4) · [PR #5](https://github.com/StKooofw/RM-EC/pull/5) · [PR #7](https://github.com/StKooofw/RM-EC/pull/7) · [PR #10](https://github.com/StKooofw/RM-EC/pull/10)
