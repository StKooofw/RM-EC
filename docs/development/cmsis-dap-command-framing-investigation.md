# DM-MC02 Horco CMSIS-DAP 命令错帧调查

调查日期：2026-12-10

调查基线：`develop` `d3247c5b8d3628e93592ad660337ae139936704c`

实测 Robot Release 源码：`979a11dbfd4776182532ef697893c1106048e01f`

目标：DM-MC02 / STM32H723VGT6

探针：Horco `0340448332`，CMSIS-DAP FW `2.1.0`。本轮 PnP 父节点核对映射为 COM5。SWD 连接按 USB 序列号绑定

已验证 Release HEX SHA-256：`2db8d269755e011d4abcaaaaa80ed239cb6a184b86406c1041b336c46b4208ee`
候选完整 S0 SHA-256：`4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`

## 结论状态

旧采样器在目标自由运行时调用 `verify_image`，引发 `target not halted` 和 CRC 算法失败。改成先停核虽能完成 Verify，却仍在目标 RAM 装载 CRC 程序。此次继续取证确认该程序覆盖了 Release 的 UART 实例，恢复执行后 UART 访问触发了非对齐 HardFault。修正流程将 Flash 比对移到主机，禁止运行态采样使用工作区算法。

换 USB 端口后，Horco 直接 HID 和 OpenOCD 各完成重复采样。后续在已正常启动的 Release 上复现 `expected 2, got 54`，默认模式与 `quirk` 单包模式均触发；xPack 2025 与固定 OpenOCD 0.12.0 均复现。直接 HID 同步 `DAP_Transfer` 读取能稳定返回正确 DPIDR，但它与 OpenOCD 的 AP/DP 目标寄存器序列不同。后续同请求重放确认计数异常可脱离 OpenOCD 复现。Windows USB/HID 输入在新响应前交付上一条响应的副本。Horco 与 Windows USB 输入链内的具体来源，以及历史 `0x05`/`0xff` 的来源仍 **UNKNOWN**。

## 历史日志与复现上下文

现场归档 `mc02-robot-field-979a11db-r2.zip` SHA-256 为 `109dcf030b1da4e608b1528ca5366f6b98b8b720eb8073b53527cf2def6857f5`。ZIP 内 55 项文件的 SHA-256 与长度重新核验均通过。原始日志目录为：

`H:\rm27\worktrees\RM-EC\dmmc02-robot-runtime-field\out\team\mc02-robot-runtime-979a11db-20261210\`

旧 Debug 与 Release 最终运行配置都采用以下顺序：

1. `init` 后读 DPIDR、AP IDR 和 MCU ID。
2. 目标仍在运行时调用 `verify_image`。
3. `reset run`，等待约 1 秒，再 `halt` 并读取运行数据。

Debug 日志 `mc02-robot-debug-final-verify-run.log` 先后记录两次 `target not halted`、`error executing cortex_m crc algorithm`，随后报 `CMSIS-DAP transfer count mismatch: expected 41, got 47`。Release 日志 `mc02-robot-release-final-run.log` 先记录相同的目标未暂停和 CRC 算法错误，随后报 `CMSIS-DAP command mismatch. Expected 0x5 received 0xff`，再有命令 `0x3`、`0x2`、`0x1` 未实现和 `cannot read IDR`。因此错帧表现并非 Release 独有。该时序相关性支持修复采样器，但不足以证明 CRC 错误必然造成后续 CMSIS-DAP 响应错帧。

错误中的 `0x5` 是 OpenOCD 报告的预期命令 ID，`0xff` 是收到响应首字节的报告值。日志没有 CMSIS-DAP 原始 USB 包。Debug 的 transfer count 错误只记录期望 `41` 与实际 `47`，没有记录原始响应字节或对应请求列表。

运行配置为 `adapter driver cmsis-dap`，序列号 `0340448332`，SWD 250 kHz，OpenOCD 未显式锁定 `backend`。历史日志报告 Horco FW 2.1.0 和 SWD DPIDR `0x6ba02477`。历史运行态采样日志不是 USB 协议追踪，未提供发送命令 ID 流、原始响应、HID/Bulk 端到端选择证据，也没有足够日志提取错误前最后 20 条 DAP 命令。Release 写入期间另一条错误 `Error connecting DP: cannot read IDR` 出现在 Flash algorithm 阶段，发生上下文不同，不与运行态错帧合并为同一根因。

历史 Release/Debug 错帧日志没有 OpenOCD 命令级 trace，无法复原其错误前最后 20 条 DAP 命令。本轮 `xpack-default-250k-03.log` 是另一次调查只读会话，记录了 `error reading adapter response`，其前最后 20 条 OpenOCD 命令级记录另存于 `xpack-default-250k-03-last20.txt`。这份上下文不能替代历史错帧会话的请求/响应序列。

## 只读复测

OpenOCD 进程由调查脚本逐次启动，测试期间同一时刻只运行一个进程。所有新日志、配置和脚本保存在：

`H:\rm27\worktrees\RM-EC\dmmc02-robot-runtime-field\out\cmsis-dap-investigation-20261210\`

首轮 120 项证据的清单为 `SHA256SUMS.json`，SHA-256 `d6357284ad01564755215369ca487d66cf5130c501bd18399973d68d16b4c1d0`，该哈希保留为首轮快照。当前 `SHA256SUMS-r2.json` 覆盖 173 项，SHA-256 `9cb43ed8bb1ac80358f2ce3692a90ebbbf22ac88bf203b412e10167ea65b6eef`，逐项核验长度和摘要。包含最终线缆和复位试次的 `SHA256SUMS-r3.json` 共 179 项，SHA-256 `bbc4c7fbd754161d4587f6610fe95b8412098c84c92df390c2e55ea544d2872c`。

| 测试 | 配置和次数 | 结果 |
|---|---|---|
| DAP Info、身份和基础核心寄存器 | OpenOCD `0.12.0`，250 kHz，1 会话 | DAP Info、DPIDR、AP IDR、MCU ID 均成功。 |
| 先暂停再读取故障现场 | OpenOCD `0.12.0`，250 kHz，1 会话 | 成功停核并读取寄存器。目标处于 Handler HardFault。 |
| 默认 xPack 连续采样 | xPack `0.12.0+dev-02228-ge5888bda3-dirty`，自动 CMSIS-DAP backend，250 kHz，1 会话 10 轮 | 10/10 快照，无命令错帧、无 transfer count mismatch。 |
| `cmsis-dap quirk enable` | 同一 xPack、250 kHz，1 会话 10 轮 | 10/10 快照，无命令错帧。此配置仅被测试，未证明其解决根因。 |
| 显式 HID backend | 同一 xPack，`cmsis-dap backend hid`，VID/PID `0xef1a:0x74e5`，250 kHz，1 会话 10 轮 | 10/10 快照，无命令错帧。和自动配置相比只切换 backend，支持当前 Horco HID 路径可稳定完成该只读采样。 |
| 同会话 SWD 速率切换 | xPack 自动 backend，单次会话依次 250→100→250 kHz，每档 10 轮 | 三档均 10/10，无错帧，退出码 0。该次单变量速率对照未复现历史错帧。 |
| 物理切换到另一 USB 端口 | 同线缆、同 Horco、同板卡与接线，xPack 自动 backend，250 kHz | 目标序列号仍为 `0340448332`，但初始化在 `CMD_INFO` 失败，0 个状态样本。 |
| 新端口显式 HID | 保持新 USB 端口，切换为 `cmsis-dap backend hid`，250 kHz | HID 写入阶段报 `hid_write/WaitForSingleObject: (0x000003E5)`，随后 `CMD_INFO` 失败，0 个状态样本。OpenOCD 使用的 HIDAPI 0.15.0 Windows 代码在该分支调用 `GetLastError` 格式化错误，却没有记录 `WaitForSingleObject` 的返回值。其 `WriteFile` overlapped 路径会先观察到 `ERROR_IO_PENDING`，该值可能残留在 `GetLastError`，因此日志中的 `0x3E5` 不能证明 wait 的返回码，也不能单独证明超时。该错误没有 DAP 请求/响应负载。 |
| 错误的快速新进程循环 | 初始五个独立会话，随后继续切换配置 | 前两次会话成功，第三次在 Halt 阶段出现 `error reading adapter response`，后续会话在 `CMD_INFO` 失败。此试法使探针进入不可用状态，不能用其后续连接失败判断各单变量配置。拔插 Horco USB 后恢复。 |
| 100 kHz 单独新会话 | 固定 OpenOCD `0.12.0` 单次会话 | 目标识别成功，但运行采样出现 `Expected 0x5 received 0xff`。该尝试改变了 OpenOCD 二进制，不能用于判断速率影响；同会话 xPack 250→100→250 kHz 对照均成功。 |
| 显式 HID backend 早期尝试 | xPack 进程尝试和固定 OpenOCD 尝试 | 探针经过连续新进程测试后在 `CMD_INFO` 阶段报无效命令，未开始有效 HID 对照。这些会话标记为无效，后续新 USB 会话完成了有效 HID 对照。 |
| USB 线缆 A/B | 端口 B，原线和替换数据线，使用同一仓库快照配置 | 各 10/10，均无 CMSIS-DAP 错帧或工作区分配。原始 `CMD_INFO` 失败未复现。 |
| 替换线后的停核采样复测 | 保持更换后的数据线和 USB 端口、Horco `0340448332`、xPack HID、250 kHz、工作区为零，单会话执行 10 轮停核读取 | 第 1、2 轮读取成功，第 3 轮在 `stm32h7x.cpu0 curstate` 轮询时重现 `CMSIS-DAP transfer count mismatch: expected 2, got 54`。本轮未复位、Verify、擦除或编程。 |

### 2026-12-10 替换线复测

用户更换了 Horco USB 数据线，端口、探针、目标供电和 SWD 接线保持不变。xPack OpenOCD `0.12.0+dev-02228-ge5888bda3-dirty` 使用项目 HID 配置、250 kHz 和零大小工作区，单一进程执行停核、只读采样、恢复运行的 10 轮流程。STM32H723 身份、DPIDR `0x6ba02477`、AP IDR `0x84770001` 和 MCU ID `0x10016483` 确认一致。

前两轮均读到 `DHCSR=0x00030003`、`CFSR=0`、`HFSR=0`、`arm=0`、`CAN_MODE=0`、`ENABLED=0`、`INHIBIT=1`。第 3 轮在读取 OpenOCD 核心状态时发生 `expected 2, got 54`，并伴随 OpenOCD 轮询失败及重新检查目标。新建只读会话重新确认目标后发现 CPU 处于暂停状态，`CFSR/HFSR` 仍为零。会话恢复 CPU 后，RTOS tick 从 `5881028` 前进到 `5882033`。Release 目标因此恢复运行，Flash 未被修改。

替换 USB 数据线后仍复现相同计数错帧，线缆本身不足以消除故障。OpenOCD 日志只解码出 `expected 2, got 54`，没有记录本次响应原始 HID 报告。物理发送端仍待区分 Horco 和 Windows USB/HID 栈。原始配置、完整会话日志、恢复日志及结构化回执在 `H:\rm27\worktrees\RM-EC\dmmc02-robot-runtime-field\out\cmsis-dap-investigation-20261210\`。错误前 20 条 OpenOCD 脚本命令的摘录另存为 `cable-replacement-last20.txt`。本批 `SHA256SUMS-r13.json` 已逐项复核 1492 项，清单自身 SHA-256 为 `2fe14554b17136918110e567aaca6c088d827ec6517ba930c31d972ac2ed4702`。

## 换端口复测

- 在端口 B 保持线缆、接线和供电不变，重跑同一 xPack 250 kHz 配置。进程退出 0，HEX Verify 成功，取得 10 份唯一状态样本，零命令错帧或 transfer count mismatch。原始初次失败与后续成功均保留，因此无法判定为端口固定故障。该试次使用 CRC 工作区，只用于回溯传输结果。
- 使用 HIDAPI 0.15.0（`d6b2a974608dec3b76fb1e36c189f22b9cf3650c`）直接访问端口 B。1 秒和 5 秒写超时构建各有 1/1 `DAP_Info` 成功，FW `2.1.0`。以 250 kHz 发送 `DAP_Connect`、SWJ 切换序列后，连续 10/10 `DAP_Transfer` 读取 `DPIDR=0x6ba02477`，再确认 `DAP_Disconnect`。响应原始字节保存在 `direct-hidapi-readonly-port-b-final.log`。该试验绕过 OpenOCD，只验证逐笔同步读取。早期自制探针的错误 HID 响应索引及缺 SWJ 初始化的试次不计入结果。
- 同一端口 B 用仓库 MEM-AP 入口完整读取 S0，前后核心状态相同，131,072 字节与 Release 候选逐字节一致，SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。见 `xpack-port-b-memap-s0.log`。

## Release HardFault 归因

读取得到 `CFSR=0x01000000`（UNALIGNED）、`HFSR=0x40000000`（FORCED），活动异常号 3。`EXC_RETURN=0xffffffed` 指明异常来自使用 PSP 的线程且为扩展帧，`PSP=0x20002918`。实际 stacked PC `0x080070f6` 是 `components/uart/rmec_uart_async.c` 的 `check_context` 中 `ldr r3,[r3,#0]`，异常帧 `r3=0x40480609`，访问地址不按 4 字节对齐。此前 MSP 中 `0x08006d54` 是 FreeRTOS 启动时保留的 SVC 帧。当前 `pxCurrentTCB=0x20002b88` 指向 Robot task，栈顶 `0x200029c4` 按字对齐。见 `xpack-hardfault-psp-frame.log` 和 `release-psp-disassembly.txt`。

OpenOCD 跟踪记录 `verify_image` 在 `0x20000000` 分配 52 字节，H7 默认工作区关闭备份。现场 DTCM 前 52 字节与 OpenOCD Cortex-M CRC loader 为 52/52 逐字节一致，并在实际 xPack 可执行文件中唯一命中（文件偏移 `0x3d3780`）。该范围覆盖 Release MAP 的 `.data.referee`，首字段 `0x20000010` 的初始化映像值为 `0x0800a5d0`，现场实值为 `0x40480609`，与异常帧 r3 一致。Release ELF SHA-256 `09688045c2ff02b95a734992b3905bab8688ade04e35d29e494d39f987644d89`。见 `xpack-hardfault-ram-provenance.log` 和 `compare-release-crc-provenance.log`。证据定位到调试器 CRC 工作区覆盖活跃数据后触发的本次 HardFault。历史 DAP 错帧的来源仍独立待定。

## 修正流程与验收边界

1. 用 [`read-sector.cfg`](../../tools/debug/read-sector.cfg) 通过 MEM-AP 读取 Flash，在主机端比较完整扇区。
2. 用 [`dmmc02-runtime-snapshot.cfg`](../../tools/debug/dmmc02-runtime-snapshot.cfg) 采样。配置关闭 CPU 工作区，使用独立单一会话，确认暂停后读取寄存器并恢复会话入口的运行状态。采样阶段不调用 `verify_image`，不复位，也不写 Flash。
3. 端口 B 上带 RAM 对照的采样 10/10，首尾 DTCM 64 字节相同。仓库入口另起一次会话 10/10，均没有错帧、传输计数错误或工作区分配。原始日志为 `xpack-port-b-sample-no-work-area.log` 和 `xpack-port-b-project-snapshot.log`。

保留 HardFault 现场后，对已逐字节确认的 Release 执行一次 `reset run`。工作区全程为零，从第一次取样到第十次，RTOS tick 从 1136 增至 2073，Robot 已执行周期从 379 增至 691。十次 `CFSR/HFSR` 均为零，CAN 保持 RUNNING/SILENT，输入等待、`arm=0`、`inhibit=1`、控制输出禁用，`referee.binding` 持续为正确的 `0x0800a5d0`。Release 静默启动和任务推进 **PASS**，真实对端及完整应用验收待测。原始日志为 `clean-release-boot/release-boot-no-work-area.log`。现场仍为已验证的 Release 镜像，Debug 同流程对照 **NOT TESTED**。

## 运行中传输计数异常复现

端口 B、替换线、Horco FW 2.1.0、显式 HID、250 kHz、xPack `-d4`，关闭 CRC 工作区。默认配置两次长循环分别完成 13/40 和 27/40 后报 `CMSIS-DAP transfer count mismatch: expected 2, got 54`。第二次在同一 Release 系统复位后启动。相同复位和采样顺序下，`cmsis-dap quirk enable` 只使用 FIFO 索引 0，第 4 轮仍报同样的计数异常。另一次 `quirk` 运行 17/40 后遇到 `error reading adapter response`，之后两个会话在 `CMD_INFO` 失败。USB 重连后识别到 CPU 仍暂停，显式恢复后 10/10 快照无核心故障，随后 MEM-AP 连读证明系统仍在推进。已有 40/40 的 `quirk` 对照以停核状态入场，采样期间没有执行 halt/resume。

详细日志中，正确完成的 54 笔核心寄存器批紧邻下一次仅含 AP 读和 DP 读的两笔事务。OpenOCD 为后者记录计数 54，并排空 1 个残留包。重复计数支持响应陈旧或请求与响应关联失步的假设。故障出现时 `CFSR/HFSR` 为零，也没有 CRC loader 或 Flash 流程。单包模式仍复现，因此 OpenOCD 多包流水线并非必要条件。这一阶段的 OpenOCD 日志仅有解码计数。同步原始 HID 报告和 UCX 证据见下文。历史 `0x05`/`0xff` 与本次计数异常的关系仍待查。

快照入口在停核或读取失败后，若 OpenOCD 仍确认 CPU 已暂停且入场时为运行，会尝试恢复并保留首个错误。链路已丢失或状态未知时，重新识别目标并以实际任务计数确认恢复。一次用 MEM-AP 三次非停机读取，RTOS tick 18791→19323，Robot 周期 6260→6437，核心故障寄存器为零。Board C 独立用同配置体系的 MEM-AP 入口读取 S0，16,384 B 与原归档逐字节一致，首尾核心故障寄存器均为零。

H 盘 `clean-release-boot/queue-ab/` 保存配置、完整日志及关键错误前 20 行。`SHA256SUMS-r6.json` 是 236 项基线快照。阶段 `SHA256SUMS-r7.json` 覆盖 1,411 项，SHA-256 `dd1f973a3343290e0f6b254566e6fa039bfaaca8ac0fbb4ae631019f5af81409`。

## 对直接 HID 与 OpenOCD 的交叉测试

审阅的 OpenOCD CMSIS-DAP 源码提交为 `e5888bda38f4952e2ae92f7dc5b25fc9a2d1c2b3`，对应 xPack `ge5888bda3`。HID backend 将完整报告读入共享 packet buffer，命令核心按响应命令 ID、传输数量及 ACK 校验。最初的 OpenOCD 软件日志只呈现解码后的数量字段，后续同步采集见下文。

直接 HIDAPI 0.15.0 程序在同一台主机、同一 Horco 序列号、替换线及端口上先执行 `DAP_Info`、`DAP_Connect(SWD)`、250 kHz `DAP_SWJ_Clock` 及标准 136-bit SWJ 序列。随后在一个连续 USB HID handle 上交替发 54 笔和 2 笔 `DAP_Transfer`，每笔读 DP DPIDR。原始 80 批次及之后三次独立重开 HID handle 的 80 批次均全部正确，四次均确认 `DAP_Disconnect`，总计 320 个批次、8,960 次 DPIDR 读取无误。该探针只读 DP DPIDR，不覆盖 OpenOCD 出错的 AP/DP 寄存器地址组合或应用内存读取序列。完整输出位于 `clean-release-boot/queue-ab/direct-batch-run.log` 和 `direct-batch-repeat-{1,2,3}.log`。该试验不经过 OpenOCD。

同一 Release、同一物理路径由 xPack OpenOCD HID backend 读取时，在先前成功处理的 54 笔寄存器批之后，下一个 2 笔 DP/AP 读取收到 count 54。相同重启后的运行态试验在默认和 `cmsis-dap quirk enable` 单包 FIFO 下都能重现。单包模式消除了非零 FIFO index，但没有消除运行中的 count 错误。错误后工具重枚举为 `CMD_INFO` 无响应，需 USB 重新插拔后才能继续。同一只读配置的短试次和不暂停核心的 MEM-AP 计数会话均通过。细节和错误前 20 行在 `clean-release-boot/queue-ab/`。

## Windows HID 原始报告与 USB 控制器同步取证

用进程内观测记录 `WriteFile` 提交、`ReadFile` 即时返回和 `GetOverlappedResult` 完成的原始 HID 报告。固定 Horco、端口 B、替换线、250 kHz、关闭工作区。在默认模式成功 6/40、17/40、35/40 和单包模式成功 1/40 的会话中，都先完成 54 笔 `DAP_Transfer`，随后的 2 笔请求收到上一条 54 笔报告的完整副本，正确的 2 笔报告随后才被读到。匹配报告均为 241 字节，包含 Windows 前置的 `00` report ID。见 `hid-boundary-capture/` 中的 `io.ndjson`、`openocd-last20.txt` 和 `duplicate-verification.log`。

| 顺序 | 主机进程边界 | 报告前缀 |
|---|---|---|
| 1 | 前一批读取成功 | `00 05 36 01` |
| 2 | 新请求提交，2 笔 AP/DP 读取 | `00 05 00 02 03 0e` |
| 3 | 新 `ReadFile` 同步完成，交付与第 1 条逐字节相同的报告 | `00 05 36 01` |
| 4 | 下一次读取交付正确响应 | `00 05 02 01` |

两次失败的同步 UCX 取证分别得到 OUT/IN 702/703 和 1295/1296。按同一设备输入输出管道的完成顺序对齐，额外的 240 字节 IN 传输来自不同 URB，并已在新 OUT 完成前成功。成功对照为 1383/1383，完成 40/40 快照。UCX 仅提供 URB 完成、方向和长度，无法读取物理 USB 总线负载。进程端的重复负载与 UCX 的额外输入共同将故障收窄到 Horco 或主机 USB/HID 输入路径。见 `correlate-ucx.py` 与 `ucx-correlation.log`。

直接 HIDAPI 重放由出错的单包会话提取的 119 条请求，逐条等待响应并严格检查命令、数量和 ACK。本组 4 个会话中，前三次通过，第 4 次在第 119 条请求复现 `expected=2 received=54 status=1`。其 240 字节报告与第 118 条的报告完全一致，SHA-256 `ce8ffe7164cb2b09699507acfd3bfc2fb09f2b0bad9e3e65c9f9db4819788045`。重放只使用采样与调试控制事务；失败后重新识别并恢复 CPU。该会话没有运行 OpenOCD，证实 OpenOCD 解析器不是复现所必需。重放配置、源码及逐次原始日志见 `sequential-replay.*` 和 `sequential-replay-repeat-4.log`。另一组对直接重放加强进程与 ETW 联合采集的试次达到 30 秒采集上限，原始文件保留，未用其得出归因结论。

固定 OpenOCD 0.12.0 以 2/40 次读请求复现同一 54 笔旧报告，排除 xPack 专属构建为必要条件。非停机 MEM-AP 运行计数在多个独立会话完成 40/40 轮，RTOS tick 和 Robot 周期逐次推进，核心故障寄存器为零。重复报告出现时保留首错并终止该次停核采样。未丢弃该响应继续事务。USB 同步捕获确认多了一个成功 IN 完成，但 UCX 事件只保留 URB 元数据，不含总线 payload。因此已确认重复发生在 Windows 主机接收路径的 `ReadFile/GetOverlappedResult` 返回边界，且对应额外 UCX IN URB。UCX 只记录 URB 元数据，未捕获 USB payload，当前尚不能判断该重复是否出现在物理总线上。固定 OpenOCD 也复现，说明 OpenOCD 版本差异不是必要因素。底层发送端仍可能是 Horco，也可能是 Windows USB/HID 栈。本次观测未复现历史 `0x05`/`0xff` 报告。相同流程下的 Debug 实板对照仍 **NOT TESTED**，当前 Release 继续运行。

最终重新读出 MC02 S0 的 131,072 字节，与本次初始读回和候选逐字节一致。未写入或擦除 Flash。证据 `SHA256SUMS-r12.json` 覆盖 1,485 项，SHA-256 `c0cb49308c091f2ab05b6fc04350d3bacd164690bf2b04e85ac3bd625e40eaee`。独立复核小包 `horco-host-hid-review-53cc3ca.zip` 有 35 个成员，SHA-256 `8774bafd953b6a2107c55ac118271541127080bde0ff3ea670219fbf88c2232a`。

## 2026-12-10 更换数据线后的 MC02 重复对照

用户在原 USB 端口重新插回 Horco 后更换了数据线。先运行固定序列号 `0340448332` 的只读预检，使用 xPack OpenOCD `0.12.0+dev-02228-ge5888bda3-dirty`、HID、250 kHz、零工作区。目标身份为 DPIDR `0x6ba02477`、AP IDR `0x84770001`、MCU ID `0x10016483`，入口状态 `running`，RTOS tick 从 `15773496` 增至 `15774503`，`CFSR/HFSR=0`。

同一配置执行五个独立的 halt → 只读状态采样 → resume 会话，每个会话 10/10 轮通过，合计 50/50。每轮均得到 `DHCSR=0x00030003`、`CFSR=0`、`HFSR=0`、`arm=0`、`CAN_MODE=0`、`ENABLED=0`、`INHIBIT=1`，每个会话的 RTOS tick 和 Robot 任务计数均前进，OpenOCD 退出码为 0。该批没有写入、擦除、Verify 或复位。

其中一次未显式绑定序列号的命令误选到 Board C Horco，DPIDR 为 `0x2ba01477`、Cortex-M4，随后在 H7 身份地址读取失败。该次被标为无效流程证据，促使所有 MC02 采样入口继续强制要求 `RMEC_DMMC02_PROBE_SERIAL=0340448332`。

本批不能宣称 CMSIS-DAP 根因已修复。它说明更换数据线后的当前重连组合在 50/50 次该采样流程中稳定，但此前原线与替换线均已有运行态 `expected 2, got 54` 复现。现有证据仍将故障层级收窄在 Horco 或 Windows USB/HID 接收路径，发送端尚未区分。需要保存 USB IN/OUT payload 或第二台主机的同序列对照，才能继续定位。

证据目录为 `H:\rm27\worktrees\RM-EC\dmmc02-robot-runtime-field\out\cmsis-dap-investigation-20261210\`。本批清单 `cable-replacement-2-manifest.json` 及原始日志按 SHA-256 保存。关键文件包括 `cable-replacement-2-preflight-poll.log`、`cable-replacement-2-mc02-halt-sample.log`、`cable-replacement-2-mc02-halt-sample-r2.log` 至 `r5.log` 和 `cable-replacement-2-repeat-results.json`。

### 2026-12-10 USB 重连后的运行态复测

Horco `0340448332` 重新枚举后，Windows PnP 父节点映射到 COM5，OpenOCD 进程检查为空。使用同一只 Horco 序列号绑定、250 kHz、零工作区和 xPack OpenOCD。预检通过并确认 STM32H723 的 DPIDR/AP IDR/MCU ID，入口 `running`、`CFSR/HFSR=0`、RTOS tick 推进。随后 `tools/debug/dmmc02-runtime-snapshot.cfg` 完成 10/10 个 halt、核心寄存器读取与 resume 周期，所有 `CFSR/HFSR=0`。快照后带 `poll` 的预检再次确认状态 running 且 tick 前进。

一份额外的不带 `poll` 的一次性状态查询在 OpenOCD 返回 `curstate=unknown`，该试次没有取得目标数据，也没有作 halt/resume/reset 或 Flash 操作，作为无效状态观察保留。重连后的成功轮次说明当前会话恢复，不推翻此前同一线缆/端口的错帧记录。根因仍位于 Horco 或 Windows USB/HID 输入路径范围内，物理发送端 UNKNOWN；本轮未获得新的 USB payload 或第二主机证据。原始日志及 SHA-256 记录见同目录 `post-reconnect-*` 文件。

### 2026-12-10 替换数据线后的错帧复现与运行恢复

在 Horco `0340448332` USB 重新连接后，保持同一 USB 端口、MC02 供电、SWD 接线、xPack `0.12.0+dev-02228-ge5888bda3-dirty`、显式 HID、250 kHz 和零工作区。独立预检确认 DPIDR `0x6ba02477`、AP IDR `0x84770001`、MCU ID `0x10016483`，Release 入口运行、`CFSR/HFSR=0`，RTOS tick 前进。随后运行相同 10 轮 halt → 只读采样 → resume 流程，前 9 轮成功，第 10 轮 halt 轮询报告 `CMSIS-DAP transfer count mismatch: expected 2, got 54`。没有执行复位、Verify、擦除或 Flash 写入。

故障会话结束后，恢复会话仍识别到同一 MCU，OpenOCD 报告核心 halted、PC `0x00000000`，`CFSR/HFSR=0`。执行 resume 后目标报告 running，RTOS tick 在 5 秒非停机监测中从 `28869100` 前进到 `28874118`，两个故障寄存器保持零。该状态显示可恢复运行，但 `halted at PC=0` 的单次调试器观察不作为应用异常或固件故障结论。

这次替换线条件下再次出现同样的 54 笔旧响应，说明更换 USB 数据线不能消除该错帧，线缆不是充分根因。该结果与此前原线、替换线及单包模式下的复现一致。结合进程内 HID 报告捕获和额外 UCX IN 完成，故障仍确定在 Horco 或 Windows USB/HID 接收链路范围；现有证据不能区分探针端已发送重复包与 Windows/HID 栈重复交付。Release 运行态在恢复后保持推进。Debug 同流程对照仍 **NOT TESTED**，CMSIS-DAP 根因修复仍未完成。

完整配置、OpenOCD 日志、恢复记录及机器可读结果位于 `H:\rm27\worktrees\RM-EC\dmmc02-robot-runtime-field\out\cmsis-dap-investigation-20261210\cable-replacement-3-20261210-224801\`。本组清单 `SHA256SUMS.json` 的 SHA-256 为 `f94feca9772c422f96bc833ce1902c36f48fbc2c80588acceb9aa62d177bdd8a`（清单文件的完整 SHA 以原文件为准）。MC02 Flash 内容未改变。

### 2026-12-10 核心快照中断与 CRC 修复集成

同一 Release 镜像、Horco `0340448332`、xPack HID、250 kHz 与零工作区的后续试次完成前 8 轮。第 9 轮发出停核请求后，OpenOCD 报 `Error connecting DP: cannot read IDR`，随后 `CMD_DISCONNECT` 和 `CMD_LED` 失败。两次恢复会话均在 `CMD_INFO` 失败，未读到目标身份或核心状态。该试次未见命令 ID 或传输计数错配文本，具体原因未定位。此次没有复位、Verify、擦除或写入。

[#142](https://github.com/StKooofw/RM-EC/pull/142) 的 CRC 工作区隔离与 DHCSR 恢复读回已独立审查并合入 `develop` `5b60e91458a1a5f8153419b25c6ace1184ca678a`。[合并后 Actions](https://github.com/StKooofw/RM-EC/actions/runs/48580501749) 41/41，离线测试 10/10。原始日志位于 H 盘工作目录 `out/mc02-runtime-snapshot-20261210/`。采样日志 SHA-256 `166a548459fd833c1072d722a44444aad56198828c18a691631047095d41159c`，重连前最后一次恢复失败日志 SHA-256 `929b0bc57af67643ebc1baaa569034c24a8c7d329299a138052ac39923f10337`。

### 2026-12-10 重连恢复与新版配置实测

重连后识别同一 STM32H723，核心由 `halted` 恢复 `running`，RTOS tick `30117482 → 30118489`。用已集成的快照配置复测，第 1 轮通过，第 2 轮在停核阶段再次出现 `CMSIS-DAP transfer count mismatch: expected 2, got 54`，脚本返回 1。

随后独立的非停机 MEM-AP 会话确认 `DHCSR=0x01010001`，RTOS tick `30231636 → 30232175`，Robot 周期 `10067137 → 10067316`，三次采样的 `CFSR/HFSR` 均为零。Release 运行恢复子项 **PASS**，新版快照连续 10 轮试次 **FAIL（1/10）**。Debug 同流程和真实对端仍 **NOT TESTED**。本轮保留原 Release，未复位或操作 Flash。H 盘 `out/mc02-runtime-snapshot-20261210/` 保留 `recover-core-20261210-233411.log`、`integrated-snapshot-20261210-233550.log` 和 `after-integrated-snapshot-20261210-233605.log`。

驻板 Robot Release 源码 `979a11dbfd4776182532ef697893c1106048e01f` 的非停机运行子项 **PASS（10/10）**。固定 Horco `0340448332`、xPack OpenOCD `0.12.0+dev-02228-ge5888bda3-dirty`、HID 250 kHz 和 AP0 MEM-AP，经匹配 ELF 的地址读取。十次样本内 RTOS tick `30419605 → 30424337`、Robot 周期 `10129731 → 10131306`。各轮 `S_HALT=0`、`CFSR/HFSR=0`，CAN 保持 `SILENT`、`arm=0`、命令未使能、`inhibit=true`。原始配置及日志 `release-passive-window-20261210-233913.cfg` / `.log`，SHA-256 分别为 `8a490665fe5f41e6933d335ae57a6de6a75df0c6e125cdcf64c796cc071a645d` 和 `c0e7d92e8c12f1e52257b424a78267eb808f5380784bb2ce4f51171ba25bbc91`。该结果覆盖无外部对端条件下的静默运行、任务推进和输出失能，真实通信与恢复按各专项验收。
