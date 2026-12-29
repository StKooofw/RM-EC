# RA-03g UART 离线对账

## 构建采证固件

在仓库根目录运行以下命令生成 Board C、DM-MC02 默认速率和 DM-MC02 921600 的 Release 采证固件。脚本也支持默认的 Debug 配置。

```powershell
pwsh -File tests/diagnostics/ra03g/build.ps1 -Configuration Release -OutputName ra03g-release
```

Release 采证 ELF 在 UART 探针源文件中保留 `ra03g_capture` 调试类型。选择同一构建目录的 ELF、MAP、HEX，并记录脚本输出的 SHA-256、Flash 地址范围、向量和缓冲区核对结果。现场按对应的 [UART 验收矩阵](../../../docs/development/uart-bench-validation.md#issue-14-验收矩阵)执行。MC02 使用 Horco，按[双板验收流程](../../../docs/development/dual-board-validation.md)核对身份、供电、隔离、涉写扇区双读、恢复件和写后独立读回。

## 离线对账

`replay.py` 生成合成回放字节。`reconcile.py` 对账一次稳定接收窗口，读取线端解码出的原始字节和窗口前后两份 `ra03g_capture` JSON 摘录，输出输入路径及 SHA-256、期望值、实测差值和差异字段。

开始前先排空旧数据。裁判窗口应从完整帧边界开始和结束，并保证解析器起始对齐。结束发送并排空后再取结束快照。同一窗口的两份快照使用唯一且相同的 `window` 标识，并保留原始调试器读数。手工采证时，按顺序读取 `ra03g_capture_sequence`、`ra03g_capture`、`ra03g_capture_sequence`，逐值抄录。如两次序号不同或为奇数，重取该快照。确保两份快照来自同一板卡、同次启动和同一 UART 运行代次。

建议用支持 Python 的 GDB 导出同一格式。用与板上固件匹配的 RX 采证 ELF 连入调试器，保持 all-stop 模式和 `trust-readonly-sections off`。在每个窗口边界暂停后执行命令，记录 GDB 原始会话，随后恢复运行。吞吐窗口内保持目标连续运行。起始、结束及故障快照使用同一试次和窗口标识，每次写入新的文件。发布序号为奇数或变动时恢复运行后再采。

```gdb
set trust-readonly-sections off
source tests/diagnostics/ra03g/capture_snapshot.py
rmec-uart-snapshot referee mc02-trial-01 window-01 out/start.json
```

导出的 JSON 同时保留单帧计数、轮询最大间隔、消费暂停起止、队列峰值、分原因错误计数和所选端口的重启统计。`reconcile.py` 沿用原有对账字段。执行双路峰值试验时分别导出 `dbus` 和 `referee`，并记录同次暂停。命令只读取采证变量并导出到本机。仍需独立锁定目标、固件、接线、时基和原始波形，确认快照与线路采集属于同一次试验。

下面是 DBUS 起始快照的格式示例。字段值均为 JSON 十进制整数。裁判将 `capture.dbus` 换为 `capture.referee`，并在 `capture` 下填写 `referee_state_frames`、`referee_power_frames` 和 `referee_parser_rejected`。两个裁判快照都需要这三个字段。

```json
{
  "window": "board-c-run-01-window-01",
  "sequence_before": 20,
  "sequence_after": 20,
  "capture": {
    "polls": 10,
    "sampled_ms": 30,
    "dbus": {
      "data_bytes": 0,
      "byte_hash": 2166136261,
      "gap_events": 0,
      "status": {
        "state": 2,
        "run_generation": 1,
        "rx_generation": 1,
        "rx_gaps": 0,
        "rx_known_dropped": 0,
        "rx_unknown_loss_events": 0
      }
    }
  }
}
```

```powershell
python tests/diagnostics/ra03g/reconcile.py dbus out/wire.bin out/start.json out/end.json --source line-capture > out/result.json
python tests/diagnostics/ra03g/replay.py referee 100 out/referee.bin
python tests/diagnostics/ra03g/reconcile.py referee out/referee.bin out/start.json out/end.json --source synthetic-replay > out/replay-result.json
```

`line-capture` 用于从真实 UART 采样导出的字节，原始采样、导出范围、板卡与镜像身份仍随试验归档。生成器输出用 `synthetic-replay`。如果把合成数据实际送上线，分别保留生成文件和线端采样，用线端导出的字节做 `line-capture` 对账。`--source` 由操作员声明。

- `0`（`PASS`）表示两个快照均为 `RUNNING`，序号与轮次一致且有新轮次，DATA 字节数和从起始哈希续算的 FNV-1a 32 一致，GAP、已知丢弃字节和未知损失事件增量均为零。未知损失事件数按事件报告，其字节数未知。计数按 32 位回绕计算，窗口轮次差需小于 `2^31`。
- 裁判严格检查完整帧与 CRC，分别核对固件接受的 `0x0201` 状态帧和 `0x0202` 功率帧计数。稳定窗口内 `referee_parser_rejected` 的 32 位增量必须为零，可检出帧内超时等板端拒绝。其他合法完整帧计入字节和哈希。DBUS 对账覆盖字节流，逐帧验收仍采用单帧发出后等待一致快照的工装判据。
- `1`（`FAIL`）表示有效输入间存在差异。`2`（`INVALID`）表示输入格式错误、裁判帧截断／CRC 无效、快照不稳定或未推进，或窗口跨 UART 重启导致丢弃计数不可比。`sampled_ms` 随报告保留，快照推进由发布序号和轮次判定。

稳定窗口对账只覆盖导出的字节和对应快照。线速、持续时长、物理线误差、恢复过程及实板验收仍按 [Issue #14 验收矩阵](../../../docs/development/uart-bench-validation.md#issue-14-验收矩阵) 记录。离线回归入口为 `python -m unittest discover -s tests/diagnostics/ra03g -v`。

## 裁判持续吞吐对账

现场保存从发送前到最后一个停止位之后的原始采样文件、同一通道的 UART 解码和前后两份板端快照。使用 `8N1`。115200 用合法回放覆盖至少 60 秒和 691200 字节。MC02 921600 用 `replay.py referee 251345 out/referee-921600.bin` 生成回放，保留首帧序号 0，并发送完整文件。传给对账器的 `wire.bin` 来自采集解码。回放文件另行保留。MC02 采用常规受控写入流程，历史问题已关闭，见 [Issue #18](https://github.com/StKooofw/RM-EC/issues/18)。

由离线分析人员从同一仪器采样建立 `timing.json`。`board` 为 `board_c` 或 `dmmc02`，`trial_id` 和 `window` 必须与两份快照一致。普通字节对账沿用原快照格式，无需 `trial_id`。`capture_sha256` 为原始采样文件摘要，`decoded_sha256` 为同窗解码摘要。`start_snapshot_sha256` 与 `end_snapshot_sha256` 绑定所用快照 JSON 原件。`first_start_sample` 为首字节起始位边界，`last_stop_end_sample` 为最后一个停止位的结束边界（不含边界后的采样）。`baud_start_sample` 与 `baud_end_sample` 为同一窗口中两个可辨识的位边界，`baud_bits` 为其间完整的位数。使用整数样本索引和仪器 `sample_rate_hz`。归档仪器原始文件、解码文件、两份快照原件、通道、解码范围、时基精度、设置及量测依据。

采集前分配一次性 `trial_id`，现场记录板卡和镜像、仪器通道、采集触发、快照读取时间及顺序。保持采集运行，在发送前取起始快照，停止发送并排空后取结束快照。保留两次原始快照读取记录与 JSON 原件。记录同一次采集可定位的起止事件及其与两次快照的对应关系，例如同步事件或带同一时标的操作记录。记录仪器解码设置和导出选区，供复核者从原始波形重导并核对 `wire.bin`。

对账器核对 timing 记录声明的 trial/window 和四份输入文件的 SHA-256。 吞吐与恢复模式均要求仪器原始采样独立存档。发现其 SHA-256 与解码、快照或计时文件相同时，返回 `INVALID`。独立复核者从采集记录确认两份快照包住该次线路活动，并从原始波形检查通道、起止位、量测和解码导出。可重复回放产生相同字节，人工填写的标识及文件摘要无法单独证明实物同次采集。无法复核关联时，保留硬件验证待定。

定量结果写入 `throughput.calculation_result`。定量通过返回 `HARDWARE_VERIFICATION_PENDING` 和退出码 `3`，`evidence_binding.status` 为 `PENDING_INDEPENDENT_REVIEW`。定量判据失败返回 `FAIL` 和退出码 `1`，证据缺失或声明不匹配返回 `INVALID` 和退出码 `2`。实板验收以独立复核记录为准。

```powershell
python tests/diagnostics/ra03g/reconcile.py referee out/wire.bin out/start.json out/end.json --source line-capture --throughput mc02-referee-921600 --line-timing out/timing.json --line-samples out/original.capture > out/throughput.json
```

115200 改用 `--throughput referee-115200`。输出分别报告字节对账结果、实测波特率、线路首尾时长、有效 B/s、满线 B/s 和偏差。两个速率分别按标称值 ±2% 判定，时长和工作量也必须满足选定档位。两份快照的板端 `sampled_ms` 按 32 位回绕求差，差值必须大于 0 且小于 `2^31` 毫秒，并覆盖线路活动时长（留 2% 相对时基差和 2 ms 端点容差）。921600 还验证全部 251345 个合法状态帧、总计 5529590 字节及 8 位回放序号（从 0 开始循环）。该结果仅覆盖该次诊断接收窗口。真实裁判设备、溢出、故障恢复和正式 Robot 链路继续分项验收。

总控的 `release-a83c338` 外置证据中，`ra03g-delivery-20261201/sha256.json` 绑定源码提交 `a83c3386989d243076fc24eea2e52023edaf335d` 及三份候选镜像，`board-c-uart-offline/images.json` 记录 Board C Sector 0／1 的离线写后和恢复预期。双板实测为 **NOT TESTED**，该次记录早于 [Issue #18 关闭](https://github.com/StKooofw/RM-EC/issues/18)，旧限制不再适用。

## 接收故障与恢复对账

在同一次线端采集和同一次板卡启动中，为三份快照填写相同的 `trial_id` 和 `window`。同运行代次的线路 GAP 或缓冲溢出使用注入前已排空的稳定 `RUNNING` 快照作为 `interruption.json`。端口重启使用诊断快照中实际观测到的 `FAULTED` 状态。长时间断流、协议 CRC 拒绝和 Robot 业务重新有效按现场矩阵分别记录。

恢复并排空后，获取 `start.json`。接收新的测试数据并排空后，获取 `end.json`。`wire-after.bin` 只包含这两个快照之间从仪器解码得到的新字节。保留覆盖故障和恢复的完整原始波形及三份快照的原件。

```powershell
python tests/diagnostics/ra03g/reconcile.py referee out/wire-after.bin out/start.json out/end.json --source line-capture --recovery-from out/interruption.json --line-samples out/original.capture > out/recovery.json
```

三份快照的发布轮次与板端毫秒时钟必须正向推进。`same-run-gap` 要求驱动 GAP 数和 RX 代次同步推进，至少一个 GAP 已交给消费者。驱动多次 GAP 可以合并成一个消费事件。每个驱动 GAP 至多对应一次未知损失事件，已知丢弃字节的模 32 位增量须小于 `2^31`。`fault-restart` 要求 `FAULTED` 快照及运行代次推进，每次成功重启至少推进一次 RX 代次。驱动损失计数可在释放时清零，跨运行代次的 `loss_deltas` 为 `null`。两个模式都要求恢复后的稳定窗口处于 `RUNNING`，新字节及适用的解析计数通过已有对账。

定量通过返回退出码 `3` 和 `HARDWARE_VERIFICATION_PENDING`。复核者仍须核对波形、试验注入及快照确属同次采集，并分别登记故障原因、恢复耗时及业务输入有效性。
