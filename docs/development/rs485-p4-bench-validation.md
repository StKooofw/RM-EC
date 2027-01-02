# DM-MC02 P4 RS485 台架验收

Issue #16 由本台架验收承接。PR #11 以 PR #6 的实现 `d9f7efca5ff9bb2de4647fc0c7c03d08602dc6b8` 为审阅基线。PR #7 的组合已包含该祖先，接口实现随 #7 集成。早期 SHA 和写入状态是历史快照。Issue #18 已于 2026-12-10 关闭，MC02 RS485 候选可按正常 Horco 流程部署；台架对端、近端收发、DE/RE、A/B 释放及周转仍为 **NOT TESTED**。现场排期需与 UART 工作流协调。 [P4 实现](../architecture/ra04-rs485-implementation.md) · [Issue #16](https://github.com/StKooofw/RM-EC/issues/16) · [Issue #18 关闭记录](https://github.com/StKooofw/RM-EC/issues/18) · [PR #6](https://github.com/StKooofw/RM-EC/pull/6) · [PR #7](https://github.com/StKooofw/RM-EC/pull/7)

## 设备与接线清单

| 设备或依据 | 状态与现场记录 |
| --- | --- |
| DM-MC02，P4，STM32H723VGT6 | 参考快照 `0ad8a919495c6da38f36b9352ca1118e490ef4c2` 的 V1.0 原理图第 1、5 页标出 P4、U5、PD4 `485_DIR2`、PD5 TX、PD6 RX。PD4 同接高有效 DE 和低有效 `/RE`。目标板序号、PCB 版本、U5 实装料号及 PD4/PD5/PD6 可接测点待现场确认。 |
| 独立 115200 8N1 半双工工装对端 | 型号、USB/串口路径、隔离、自动方向、字节与时间记录能力未确认。需能发送指定十六进制字节并捕获原始响应。 |
| 差分示波器链路 | 仪器、探头、量程、共模范围、带宽、采样率以及 GPIO 与 A/B 的通道间延迟未确认。需要同一时基采 PD4、PD5、PD6 与差分 A/B，并保留原始数据。测点不可达时单独标明缺失通道。 |
| P4 线缆、端接和偏置 | 实际极性、参考地、端接、偏置、负载和布线待确认。固定原理图画有跨 A/B 的 120 Ω，按实装及对端核对总线。要判断驱动释放，使用经台架确认且能区分驱动态和被动偏置态的阻抗或偏置条件。 |
| 调试通道 | 与 UART 台架错开调试会话。按双板验收流程核验 Horco、目标身份、实际写入范围及恢复镜像。命令与快照通道需验证可在 CPU 运行时访问 RAM，并计入对轮询的扰动。 |
| 业务设备 | 实际设备型号、固件、协议、拓扑和接收窗口为 **UNKNOWN**。工装只使用下表固定字节。 |

参考快照的 `例程/CtrBoard-H7_RS485/Core/Src/usart.c` 第 87–112、206–239 行给出 USART2 高有效 DE、零插入位时与 AF7。共享 `USART234578SEL` 即 H723 CMSIS 的 `USART28SEL`。现有 P4 后端只读取该字段，诊断记录启动前、命令前后和发送终态的快照。Host 以 UART5 和 PD2 已配置的寄存器模型核对共享 mux、时钟门控、复位及 UART5 控制状态。P4 与 UART5 已通过[板上双接收口共存检查](HARDWARE_ACCEPTANCE.md#2026-12-24-mc02-uart5-与-p4-接收共存)，外部数据流和线侧周转仍待验。 [参考索引](../../reference/README.md) · [H7 寄存器测试](../../tests/unit/ra04_rs485/h7_test.c)

2026-11-30 被动复核了 Windows 在场设备。`COM5` 仍为 Horco CMSIS-DAP 的 `VID_EF1A&PID_74E5` 复合设备 `MI_01` 接口，同时枚举到 `STM32 STLink`（`0483:3748`）。历史接管记录将该 ST-LINK 路径用于 Board C。该历史记录只确认 USB 枚举，当时尚未确认 MC02 实物身份、供电及目标侧线束。筛选未识别独立 RS485 对端、USB 示波器、USBTMC 或逻辑分析仪。独立或网络接入的仪器仍为 **UNKNOWN**。 [Issue #18 关闭记录](https://github.com/StKooofw/RM-EC/issues/18)

### P4 接线与采样准备

固定快照的 `CtrBoard-H7_V1.0-管脚标注图240127.pdf` 标出 `USART2-485`，相邻接口为 `USART3-485`。按 V1.0 原理图第 5 页右侧 P4 以及 JST GH 侧插 `SM02B-GHS-TB` 的两回路图纸核线。P4 插合位为 1 → `485_A2`、2 → `485_B2`，符号中的 3、4 是接地的安装焊片。现场按实际 PCB 丝印、针 1 和线束导通确认方向。对端极性按其资料与已知字节波形确认，参考地按实际隔离和共模条件从已核验的接地点布置。U5 型号与 R15 端接实装仍待检查。 [JST GH 图纸](https://www.jst-mfg.com/product/pdf/eng/eGH.pdf)

| 采样通道 | 参考接点与用途 |
| --- | --- |
| 方向 | `485_DIR2`，PD4 至 U5 的 DE、`/RE` 公共网。该网低时是接收使能命令。 |
| MCU TX | PD5 至 U5 DI。用于定位末字节停止位的结束时间。 |
| MCU RX | PD6 至 U5 RO。用于观察对端首字节是否进到 MCU 引脚。 |
| 差分 | 在 P4 的 `485_A2` 与 `485_B2` 采集差分波形。记录极性、量程、带宽、共模范围和通道间偏差。 |

先在独立工装侧核对对端的一发一收、原始字节导出、收发方向和可控回送延迟。按相同接线保存驱动态与被动偏置态波形，再确定差分释放的判据。若没有能区分两态的负载、偏置或采样条件，将该试次的实际释放保留为 **UNKNOWN**。现场仍缺独立对端型号、线束核线、差分探头和示波器型号，以及可达测点。

## 候选入口

在 Visual Studio 开发者 PowerShell 中，从仓库根目录运行 Host 检查。需要核对待测镜像符号时，从下方构建产物执行 `arm-none-eabi-nm --defined-only out/build/rs485-validation-async-tx-debug/rmec_dmmc02_minimal.elf`，查找 `dmmc02_rs485_p4_init`、`rmec_rs485_bench_command` 和 `rmec_rs485_bench_observation`。这些步骤可在目标断开时执行。

```powershell
cmake --preset host-debug
cmake --build --preset host-debug
ctest --preset host-debug -R rs485
```

```powershell
cmake --preset dmmc02-debug -B out/build/rs485-validation-async-rx-debug -DRMEC_RS485_BENCH=ON -DRMEC_RS485_ASYNC_BENCH=ON -DRMEC_RS485_ECHO_BENCH=OFF
cmake --build out/build/rs485-validation-async-rx-debug
cmake --preset dmmc02-debug -B out/build/rs485-validation-async-tx-debug -DRMEC_RS485_BENCH=ON -DRMEC_RS485_ASYNC_BENCH=ON -DRMEC_RS485_ECHO_BENCH=ON
cmake --build out/build/rs485-validation-async-tx-debug
```

把 preset 和输出目录后缀换为 `release` 可构建 Release。`RMEC_RS485_ASYNC_BENCH` 默认关闭，选用已有的 V1 工装。异步 RX 候选只支持接收与显式重启。异步 TX 候选也从 RX-only 启动，命令 `2` 才允许发送。两个异步版本都由现有裸机 RS485 入口调用真实 P4 BSP。

从本轮 ELF 确认 `rmec_rs485_bench_command` 与 `rmec_rs485_bench_observation` 的地址和结构。调试器向命令变量写一个对齐的 32 位值，等待命令清零且 `commands` 加一，再读取 `command_status`。`run_status` 记录当前端口结果。每次发送独立保存 `tx_accepted`、`terminals` 的增量及 `terminal` 结构。允许周转的终态随后记录同代首个交付 RX 字节 `first_rx`、软件读取时标，以及首字节前在本等待期内收到的 GAP。下一次提交或重启结束本次首字节等待，下一终态替换配对记录。稳定后读取两次，确认计数及内容一致，再发下一组刺激。传输期间以示波器和对端采集为主，调试器访问安排在发出命令或事务间。

| 值 | 行为 |
| --- | --- |
| `1` | 停止并释放端口，重新领取并启动 RX-only。故障情况下先显式确认隔离。恢复后再次执行 `2` 才可发送。 |
| `2` | 仅异步 TX 候选接受。显式启用自动 DE 和 TX。启用后对 `A5 5A 52 <seq>` 返回 `A5 5A 72 <seq>`。 |
| `3` | 仅已武装的 TX 候选接受。尝试装载 `C3` 并立即提交取消，撤销剩余 `69 96`。 |
| `4` | 仅已武装的 TX 候选接受。尝试装载 `3C`，暂停供数直至 2 ms 请求期限，撤销剩余 `69 96`。 |
| `5` | 仅已武装的 TX 候选接受。单次提交 `00 55 A5 FF`，沿用正常发送的 30 ms 期限。在途时拒绝新命令，不自动重发。 |

两个异步候选均有独立的 32 位观测量 `rmec_rs485_bench_rx_tail`，保留最近四个已交付字节，最早字节在最高八位。消费 GAP 时清零。取值时须同时核对同代字节和 GAP 增量，防止把前导零或旧数据误作完整输入。原有 108 字节快照布局不变。固定序列单独保存原始记录，不计入下文回显和中止事务。

命令 `3` 和 `4` 的有效台架样本要求 `terminal.loaded == 1`。若首轮 TDR 不可写，保留零字节结果并复查条件。每次 `terminals` 增加，按 `terminal.ticket` 保存该请求的 `tx_started_ms` 与 `tx_terminal_ms`，分别为提交和取走终态的毫秒时标。下一请求在途时，这两个字段仍对应已发布的终态。微秒级方向时序用探头采集。 [工装源码](../../tests/hardware/dmmc02_rs485_validation.c) · [观测字段与指令](../../tests/hardware/dmmc02_rs485_validation.h)

工装回显解析器用 `HAL_GetTick()` 的 1 ms 轮询时基记录最近一个已匹配字节。计数差达到 10 ms 时，在处理新字节前丢弃未完成帧。`uint32_t` 无符号差覆盖计数回绕。静默过期只清工装的解析状态。完整请求结束即复位解析状态，下一请求可在回显周转后开始。10 ms 是工装的字节间超时，依据软件取字节时标。连续帧的线侧周转仍按实测矩阵验收。

## 实板放行后的验收矩阵

线侧前置与首轮执行顺序如下。独立工装预检不依赖 MC02，其余步骤以本轮台架接线及双板验收流程的逐次写前核对为前提。

1. 确认板修订、P4 针号和线束导通，记录板端实测电压与探针型号、固件、目标侧接线。确认独立 RS485 对端、端接与偏置，保存可达测点和仪器通道表。
2. 在独立测试总线上使用 115200 8N1。先在 RX-only 消费启动 GAP，记下基线。对端只发 `00 55 A5 FF`，保持静默后读取两次。要求代次不变、`rx_bytes` 增加 4、无新增 GAP、`rmec_rs485_bench_rx_tail == 0x0055A5FF`，板端无发送。反向使用异步 TX 候选，命令 `2` 成功且已消费启动 GAP 后发一次 `5`。要求受理和终态各增加 1，`COMPLETE`、`loaded == tc_prefix == 4`、DE 低、RX 恢复，对端原始记录恰为这四个字节。保存双方记录、差分波形与驱动释放标定。用命令 `1` 恢复 RX-only。
3. 从 RX-only 启动，在对端发送 `A5 5A 52 71` 前后读取计数。期望 `rx_bytes` 增加 4、末字节为 `71`、PD4 持低，线侧无应答。切到可武装候选后先重复静默检查，再发命令 `2`。同一请求应回 `A5 5A 72 71`，并保存终态与同步波形。
4. 按矩阵分别执行单字节取消、部分超时、静默或断开和最短周转。每次刺激后先保存 `terminal.ticket` 和 `first_rx`，再开始下一试次。最后用命令 `1` 恢复 RX-only，确认静默后重新武装，以新序号验收。强制隔离的线侧试次等候可控故障注入条件。

| 场景 | 刺激与记录 | 判据 |
| --- | --- | --- |
| RX-only 和 TX opt-in | 两版本分别从上电或复位开始采集。对端发送已知字节与工装帧。异步 TX 候选武装前后各做一次。 | RX-only 时 PD4 持低，观察到匹配的接收字节，工装没有回复。武装后每个请求最多返回一次同序号回复。用 `terminals`、序号和原始波形配对。 |
| DE/RE、TC 与 A/B 释放 | 正常回显及两个部分发送用例同时采 PD4、PD5、PD6 和差分 A/B。记录首个 TX 起始位、尾部停止位、PD4 撤销、A/B 转为经标定的被动状态，以及对端首个回送字节。 | 正常回显 `loaded=4`、`tc_prefix=4`、`DE_LOW` 且 MCU RX 周转已观察。保留停止位到 PD4 下降、PD4 下降到 A/B 释放的时间及测量不确定度。精确的内部 TC 到 A/B 时间需要经同步校验的 TC 观测链路，当前链路未选定。无可辨识的被动电气状态时，A/B 释放保持 **UNKNOWN**。 |
| 部分取消和部分超时 | 命令 `3` 和 `4` 各自采集。保存 `loaded`、`tc_prefix`、`end_requested`、终态、PD4 和线侧字节。 | 已排空的情况为 `INTERRUPTED`、装载及确认前缀各 1 字节，原因分别为 `CANCEL` 和 `TIMEOUT`。线侧逐一核对 `C3` 或 `3C`，随后保持静默直至新刺激。 |
| TC 缺失与强制隔离 | Host 寄存器模型故意保持 TC 清零，检查强制退出。实板缺少已确认的故障注入方法。 | Host 预期 `FAULT`，分开记录已确认前缀、未知尾部、DE 与隔离确认。实板结果保持 **NOT TESTED**，正常部分超时单独登记。 |
| 连续帧与最短周转 | 对端按递增序号发起连续请求。每档从前一应答的最后停止位结束到下一请求起始位实测间隔。由长到短扫描，记录全部试次、实际最小间隔和首个失败档。 | 每条完整请求有且只有一条相同序号的应答，顺序一致。核对计数增量、帧内间隙和 GAP。最短通过间隔按实际接线、试次数和调度条件报告。 |
| 对端静默、无应答与断开 | 已武装时先以连接且静默的对端作对照，再在预定空闲窗口断开对端。断开后由命令 `3` 或 `4` 发出可识别前缀。用近端波形记录 TX，并在预先登记的等待窗内观察 RX。最后重接，用新序号重复回显。 | 连接但静默与断开各有记录。近端 TC、PD4 及前缀是本地发送证据。窗口内无应答由工装记录，`first_rx.seen` 按实际样本登记。上层事务保持未获应答，重接后等待显式新请求，原前缀无重发。 |
| 首字节周转与显式恢复 | 对端在可控制的延迟下送已知字节，保留原始过渡时间与首字节。执行命令 `1` 后重复接收，再主动执行 `2` 并用新序号回显。 | 记录恢复前后的代次、GAP、收发字节和终态计数。新请求前无重复发送。最小接收窗口按实测逐档记录，设备协议窗口待真实对端。 |
| 共享时钟选择 | 记录启动、武装、回显、两类中止及恢复的 `rcc_mux_initial`、`rcc_mux_last` 与 `rcc_mux_changed`。 | 候选期望两快照为 `0` 且变化标记为假。源代码和 Host 证明诊断仅采读且不会改变已建模的 UART5 状态，现场快照提供所采时点的值。 |

现场证据按候选 SHA、HEX SHA-256、板卡、对端、接线和仪器归档。每行记录试次、波形文件、捕获参数、字节序列、计数增量、时间差和错误。先采独立工装证据，再按实际设备协议验收。

对端侧响应超时按外部记录的等待窗判定，命令 `4` 验证的是 USART 发送请求期限。部分发送试次另记对端实际收到的完整字节、损坏或不可判定的尾部、对端有无业务确认以及恢复后新序号的结果。业务协议及设备未确认时，设备事务状态保留 **UNKNOWN**。

### 离线事务核对

`tools/team/rs485_p4_audit.py` 接收板端快照窗和对端日志窗。每个会话使用同一次 MCU 启动和预先编号的 `1..expected_trials` 试次。两个 JSON 文件都包含 `session`、`expected_trials` 和 `windows`。每个窗只对应一个提交和终态，回显序号在会话内唯一。缺失试次保留原编号。记录文件可乱序，工具按试次号核对。另存原始调试器读数和对端采集，再将所需字段整理为两个 JSON。

| 文件 | `windows` 每项字段 |
| --- | --- |
| 板端 | `trial`、`kind`（`echo`、`cancel`、`timeout` 或 `recovery_echo`）、`before`、`after` 和 `snapshot_reads`。恢复回显还需 `after_restart`，它是命令 `1` 成功且新代 START GAP 已消费的 RX-only 快照。`before` 是接着执行命令 `2` 并消费下一代 START GAP 后的快照。恢复检查点之间保持总线静默。 |
| 对端 | `trial`、`begin_record`、`end_record`、`tx_hex`（触发回显的请求）、`rx_hex`（对端收到的全部字节）和 `probe_tx_hex`（可选的单字节回送刺激）。边界使用同一原始记录中的编号，包含开始项、排除结束项。用采集开始和结束标记记录零字节窗。试次窗须按记录顺序排列且互不重叠。用连续十六进制表示字节，`""` 表示观察窗完整且零字节，`null` 表示该方向未采到。命令 `3`、`4` 的 `tx_hex` 在完整的对端窗中为 `""`。 |

快照保留观测结构中的字段名和整数值，布尔字段用 JSON `true` 或 `false`。每个检查点保留 `commands`、`tx_accepted`、`terminals`、`rx_bytes`、`rx_gaps`、`rx_generation`、`gap_flags`、`tx_armed`、`run_status` 和 `command_status`。`after` 还需完整的 `terminal`、`tx_started_ms`、`tx_terminal_ms` 和 `first_rx`。`terminal.outcome` 和 `terminal.end_requested` 用去掉 C 枚举前缀的名称，例如 `COMPLETE`、`INTERRUPTED`、`FAULT`、`NONE`、`CANCEL`、`TIMEOUT`。`terminal.link.de` 用枚举整数 `0`（未知）、`1`（低）、`2`（高）。起始无终态用 `null`，其余 `before.terminal` 保留上一次票据。`after.first_rx.seen` 为假时，工具输出空的字节、代次和时标。为真的记录需要同一窗的对端回送字节。对端先观察本次板端发送结束，送单字节刺激并抓取 `first_rx` 后再开始下一笔。

观测结构由前台逐字段更新，没有 seqlock。在已批准的调试会话中，于刺激之间留出静默区间，为每个检查点分别执行两次完整的 GDB 内存转储，并保留原始命令和各自的文件。当前 MC02 ARM GCC 镜像使用 108 字节的小端布局。用同一镜像的 ELF 检查 `ptype /o rmec_rs485_bench_observation_t` 与 `p sizeof(rmec_rs485_bench_observation_t)` 后再采集。

```gdb
dump binary memory trial1-before-a.bin (char *)&rmec_rs485_bench_observation (char *)(&rmec_rs485_bench_observation + 1)
dump binary memory trial1-before-b.bin (char *)&rmec_rs485_bench_observation (char *)(&rmec_rs485_bench_observation + 1)
```

按试次编号和实际采集顺序拼接各个原始二进制转储。普通试次依次为 `before`、`after`，恢复试次依次为 `after_restart`、`before`、`after`。每个检查点的两份转储均须早于下一检查点的第一份转储。板端 JSON 顶层填写 `"snapshot_size": 108`。每项 `snapshot_reads` 以检查点名为键，值为两份转储在拼接文件中的字节起点，例如 `"before": [0, 108]`。工具检查窗内和跨窗顺序、复读字节一致性，以及解析字段与 JSON 的一致性。拼接文件只包含本轮索引的检查点转储。未索引的字节区间会在 `unassigned_board_byte_ranges` 中按零基起点及不含终点的形式报告，会话判为 `MISMATCH`。原始转储和会话日志提供独立采集的出处。两份相同字节只能证明观察到一致读数，无法建立原子快照。

```powershell
python tools/team/rs485_p4_audit.py board-windows.json peer-windows.json --board-raw gdb-observation-reads.bin --peer-raw peer-capture.log > audit.json
```

输出记录两个输入窗和原始输入的 SHA-256。省略 `--board-raw` 时，缺少复读的试次保留为 `UNKNOWN`。当对端采集器直接生成 JSON 窗时可省略 `--peer-raw`。整理时标注的窗边界和对端字节由现场记录者对照原件核实。退出码 `0` 表示全部记录一致，`1` 表示 `MISMATCH` 或 `UNKNOWN`，`2` 表示输入错误。

对端有原始采集和独立解码导出时，可追加 `--peer-records peer-records.json`。此模式要求 `--peer-raw` 指向单独保存的非空原始采集文件，并按下列结构核对试次边界、字节及事务顺序。`original_sha256` 填写原始采集文件的 64 位小写摘要。`begin_record` 是 `begin` 标记在 `records` 中的零基下标。`end_record` 是 `end` 标记的下标加一。例如下方试次的 `begin_record=0`、`end_record=5`。

```json
{
  "session": "example-p4-boot",
  "original_sha256": "<原始采集 SHA-256>",
  "records": [
    {"kind": "begin", "trial": 1},
    {"kind": "request", "hex": "a55a5271"},
    {"kind": "received", "hex": "a55a7271"},
    {"kind": "probe", "hex": "81"},
    {"kind": "end", "trial": 1}
  ]
}
```

`request` 对应对端发起的回显请求，`received` 对应对端收到的板端字节，`probe` 对应板端发送结束后的单字节回送。同类记录可按采集顺序分段，工具按顺序拼接。完整的零字节窗使用相邻的 `begin`、`end` 标记。未采到的方向继续在窗口 JSON 里填 `null`。报告在 `peer_records` 标明是否执行此项核对，并记录导出文件摘要。启用此模式时，每条解码记录都须归入试次窗口。窗口外的记录范围在 `unassigned_peer_record_ranges` 中给出，会话判为 `MISMATCH`，各试次保留其核对结果。在此模式下，`MATCH` 表示导出字节、窗口及板端事务记录相符。复核者仍需从原始采集核对导出过程和同次试验的关联，物理时序保持 `NOT_ASSESSED`。

`isolation_confirmed` 只可由强制隔离的 `FAULT` 终态置位。未获 TC 确认的装载尾部、缺窗和无法关联的首字节保留为未知。如果前一笔尚未确认的内容只涉及旧尾部和对端接收，且有完整的板端票据、已确认的强制隔离、TX/FAULT GAP 和连续的恢复检查点，可以单独得到新回显的 `MATCH`。旧试次和会话汇总仍为 `UNKNOWN`。缺少复读、票据或恢复记录时，恢复试次也保留为未知。工具只比较 MCU 的同域毫秒时序，DE、TC 和 A/B 释放的物理时序在报告中标为 `NOT_ASSESSED`。

### 归档字段

普通试次的起始 `tx_armed` 和 `run_status` 须延续上一试次的结束值。故障后恢复通信时，使用 `recovery_echo` 记录 RX-only 重启及重新武装两个检查点。若相邻普通试次之间出现未记录的武装或运行状态变化，核对工具输出 `MISMATCH`。

原始采样、接线照片、串口日志、ELF/MAP/HEX 和 RAM 快照放在仓库外的同一试次目录。将下列字段填入记录，两个时钟域分别保存原始时间。

| 记录项 | 应保存的字段 |
| --- | --- |
| 试次与接线 | 候选 SHA、HEX SHA-256、镜像模式、PCB 修订与 U5 实装、对端型号、P4 极性、实际端接与偏置、参考地、PD4/PD5/PD6 测点 |
| 同基准波形 | 通道、探头、采样率、带宽、量程、触发、通道间偏差。正常或部分发送以 PD4 上升触发并保留发送前段，RX-only 用对端接收刺激触发。保留原始波形及解码，标记尾部停止位结束、PD4 下降、A/B 被动状态和对端响应起始的相对时间。 |
| A/B 释放标定 | 先保存同接线下空闲被动偏置和发送驱动两种基线，记录区分驱动/被动态的判据、误差和试次结果。若两种状态不可辨识，记录 **UNKNOWN**。 |
| 软件与对端 | 刺激序号或命令编号，`commands`、`tx_accepted`、`terminals` 增量，完整 `terminal` 和 `first_rx`，原始收发字节与 GAP。以终态票据和已知字节配对，若首字节前有硬件错误 GAP，则记录为有错误的试次。 |
| 周转结果 | 记录对端最短可控制回送延迟及实际波形延迟，逐次核对第一个预期字节与 `first_rx`。只有同一时间基准上的事件才计算微秒差。内部 TC 的同步观察未建立时，保留 TC 确认前缀和外部停止位到 A/B 被动态的实测值。 |

## 离线结果

- Host RS485 7/7，根 Host Debug 105/105。台架回归逐票据核对正常回显、单字节取消、有 TC 的单字节发送超时、无 TC 的强制隔离、RX-only 恢复及重新武装后的新序号回显。测试覆盖在途提交保留上一终态时标、首字节证据、半帧静默清除及连续请求。真实对端的应答与接收字节、最后停止位到 DE/RE 和差分释放的时间仍需同步采样。
- ARM GCC 13.3.1 构建异步 RX、可武装 TX、V1 RX-only、V1 Echo 四种配置的 Debug 和 Release。反汇编核对 `main` 对台架启动、轮询的实际调用，以及异步候选到 `dmmc02_rs485_p4_init` 的实际调用。镜像范围和哈希见本机离线证据目录。
- RA-02 写入 **BLOCKED**。已确认的对端、可预约的探针和测量链路是现场验收缺口。P5、DMA、Robot 组合和业务协议有各自的验收范围。
