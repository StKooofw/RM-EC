# 双组 Robot CAN 恢复对账

使用[现场验收索引](HARDWARE_ACCEPTANCE.md#现场包补充件)中的隔离运行时现场包。工具读取该包的 `manifest.json` 和一份主动双组候选 HEX。现场保持执行器物理断开。MC02 写入按[双板验收流程](dual-board-validation.md)使用 Horco，逐次确认目标、写入扇区、完整备份及恢复件。

1. 在同一时基记录持续 CAN 采集与板端撤权、显式使能证据。保留完整未剪辑原件，记录同步方法和最大时差。两种事件分别给出覆盖实际事件的最早及最晚时间，单位为分析仪捕获开始后的微秒。重新使能标记对应新的显式请求。
2. 导出分析仪能辨认的全部 `0x200`、`0x1ff` 命令尝试，包括无 ACK 的尝试。不要按负载或 ACK 过滤。时间取帧起点，保留原始时间基准，开放捕获窗口内按时间排序。确认被测板是两个 ID 的唯一生产者，传感器回放和其他节点使用各自 ID。
3. 保留分析仪原件和独立时序记录。若时钟无法对齐、命令来源有歧义、捕获有缺段或损坏帧无法归属，将整个线侧结论登记为 `UNKNOWN`。

CSV 列为 `attempt,elapsed_us,can_id,id_format,frame_type,dlc,data_hex,ack_slot,ack_us`。`attempt` 从 1 连续编号。命令使用 `standard,data`、DLC 8 及 16 位十六进制数字表示 8 字节负载。`ack_us` 是分析仪实际观测到的 ACK 槽采样时刻，使用与帧起点相同的微秒时基，即使槽为 `recessive` 也应记录。不得从接收端是否上报倒推 ACK。缺少 ACK 槽时标的试次按 `UNKNOWN` 处理。

标记 JSON 示例的时间和摘要为占位。替换为同一试次的数据。

```json
{
  "schema": "rmec-robot-can-recovery-markers/v1",
  "trial": "board-c-release-trial-01",
  "hex_sha256": "<现场 HEX 的 SHA-256>",
  "capture_start_us": 0,
  "withdrawal_earliest_us": 200000,
  "withdrawal_latest_us": 200010,
  "rearm_earliest_us": 400000,
  "rearm_latest_us": 400010,
  "capture_end_us": 500000
}
```

使用提取包里的配置键，例如 `f407-robot-release-active-fixture`。

```powershell
python tools/team/robot_can_recovery_audit.py `
  --manifest <manifest.json> --profile f407-robot-release-active-fixture `
  --image <candidate.hex> --analyzer <decoded.csv> --raw-analyzer <original-capture> `
  --markers <markers.json> --raw-markers <original-timing-record> > audit.json
```

每组在撤权最早时刻前须有已获显性 ACK 的非零命令，重使能最晚时刻后须有新起始且获显性 ACK 的非零命令。每组的全零命令须在撤权最晚时刻后起始，且显性 ACK 槽须早于重使能最早时刻。任何起点落在撤权最早至重使能最晚闭区间的非零尝试都会使本次对账未通过。如果起点落在含同步误差的边界内，则需复核原件以区分时间歧义和实际异常。撤权前已开始的命令保留在线侧记录中。

工具的通过结论覆盖所提供的解码行和标记。原始记录到解码行的完整性、跨设备时间对齐、固件实际写入身份、控制器终态和对端身份由独立审查核实。单笔在途取消登记 `UNKNOWN`，直到取得控制器终态。实物停止和原因归属按现场试次单独验收。
