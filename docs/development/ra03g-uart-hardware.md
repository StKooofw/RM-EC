# RA-03g 双板 UART 台架记录

Issue #18 已于 2026-12-10 关闭。本文中早期 MC02 新镜像写入 **BLOCKED** 记录是当时现场状态；MC02 候选现可按项目 Horco 流程部署。UART 对端、数据计数与故障恢复仍须按现场条件验收。

2027-01-02 · [MC02 高速接收与溢出恢复](HARDWARE_ACCEPTANCE.md#a10bbbe-高速接收与溢出恢复) 已用 Board C 定序回放实测。[受控溢出与单次 BREAK](HARDWARE_ACCEPTANCE.md#a10bbbe-真实帧错误与新流恢复) 已有接收端实测。原始设备、独立波形及生产提交的验收分别记录。下文保留首次准备时的历史条件。

## 历史准备记录

2026-11-29（北京时间） · 基线 `a0fee6d2b65613a1043d4ea4face1986827d6dde` · 分支 `codex/ra-03g-uart-hardware`

**软件与只读核对完成，UART 实板验收 BLOCKED。** 现场答复只有板卡，缺少已确认接线的 UART 对端和采样仪器。两板均保持原有 Flash 内容。本轮未启动候选，因此无板端 UART 接收数据、丢失数据或恢复时间可登记。

## 现场与只读结果

| 检查 | 观测及边界 |
|---|---|
| 主机枚举 | ST-LINK `0483:3748`，Horco `EF1A:74E5` 含 CMSIS-DAP HID 和 `COM5`。当前只枚举到 `COM5` 一个串口。COM5 到任一板的 UART 信号线、转接器和仪器均未确认。 |
| Board C SWD | 归档路径 ST-LINK/V2 `V2J29S7`、240 kHz，本轮经 AP0 MEM-AP 确认目标电压读数 `3.268938 V`、DPIDR `0x2ba01477`、AP IDR `0x24770011`、DBGMCU `0x100f6413`、Flash 1024 KiB、`OPTCR=0x0fffaaed`。四次转储读前后 CFSR/HFSR 均为零。归档普通固件心跳 `0x11869 → 0x11871`。 |
| DM-MC02 SWD | 沿用 Horco CMSIS-DAP 2.1.0、250 kHz，AP0 MEM-AP 确认 DPIDR `0x6ba02477`、AP IDR `0x84770001`、DBGMCU `0x10016483`、Flash 1024 KiB。保护读值匹配归档，转储读前后 CFSR/HFSR 为零。Sector 0 完整 131072 B 与 RA-00 归档逐字节一致，SHA-256 `5e141bdeb51c463b441a63bec420aef7aa444d4b4328ea4498e1ef57d166f0ec`。本轮同一 Horco 路径复读一次，独立探针、当前目标 UID 和目标供电实测仍待确认。 |
| 物理前置 | 接口朝向、共地、收发逻辑电平、两板实际电源入口与隔离状态没有现场照片或仪表记录。受控台架接入前逐项确认，保持执行器断开。两只探针分别维持原路径。 |

采集使用 xPack OpenOCD `0.12.0+dev-02228-ge5888bda3-dirty`，`read-sector.cfg` 只读入口未发出 CPU reset、halt、Flash 擦写或保护修改。MC02 新镜像写入继续由 RA-02 专项门禁阻止，见 `origin/codex/ra-02-flash-offline:docs/development/ra02-independent-probe-readiness.md`。

## Board C 候选与恢复准备

候选 HEX `70e83e9a0d8a0487a6f0579816c1275114b60ac12f444c7682d4c38de9460353` 包含 `0x08000000–0x0800639f` 连续 25504 B。Sector 0 和 1 各采集两次本地独立 OpenOCD 进程，四次均退出 0 并记录 `READ_COMPLETE`，两扇区分别与 `sensors-restored-{0,1}.bin` 比较，差异均为 0。采集共用探针和接线。Sector 0 的前 9928 B 还匹配归档 `restore-payload.bin`，余下为 `0xff`。Sector 1 保留完整原始字节，历史构建来源见双板记录。 [双板备份与恢复流程](dual-board-validation.md)

| 扇区与地址 | 原始字节及恢复 SHA-256 | 擦除后写入候选的整扇区预期 SHA-256 |
|---|---|---|
| 0 · `0x08000000–0x08003fff` · 16384 B | `6eae15c4efe125a9a66688a4a49176dab7a84e9d49b3dc18cd65b39348576433` | `e0da905b7b392a25897a801f74f05a851a73b52daa0893032523203e2dd0d532` |
| 1 · `0x08004000–0x08007fff` · 16384 B | `c86a6a1d38da70337570bfa23fa1f47049487aab30e1092d94122f949f91d651` | `fdca94ce7719469d32d4fb0cd91d98743a3b2d1b2b4e36b735df79dddc519baa` |

`board_c_images.py` 可复核上述 HEX、两套现场备份和可信归档，并输出候选及恢复的完整扇区和哈希。台架条件到位后使用新会话确认当前 Flash 仍匹配恢复基线，按仓库流程限定擦除 Sector 0 和 1，写入候选并 Verify，再独立逐字节核对两个完整扇区后运行。试验结束后按同一流程恢复归档普通镜像的 9928 B 载荷和 Sector 1 全量原始字节，重新对照两个完整扇区，并确认普通固件心跳。候选写入、启动和实际恢复均为 **NOT TESTED**。 [Flash 读回技能](../../.agents/skills/rmec-flash-readback/SKILL.md)

## 构建与读数

在仓库根运行 `./tests/diagnostics/ra03g/build.ps1 -OutputName ra03g-artifacts`。构建脚本使用当前工具链和固定参考依赖，在独立输出目录通过 CMake overlay 将生产装配的控制任务入口链接到 RX 诊断任务。诊断沿用同一 BSP、向量、UART profile、IRQ、接收与解析入口，当前按 [RMEC_ROBOT_PERIOD_MS](../../application/chassis/robot_ports.h) 的 3 ms 周期调度，生产任务的 2 ms 是执行预算。诊断不调用 CAN、控制任务或执行器输出。统计增加了任务内的执行成本，`max_poll_interval_ms` 用于记录实际间隔。测得的持续吞吐只适用于这份 RX 诊断及其条件，完整 Robot 应用时序仍需额外实测。

| 镜像 | ELF、MAP、HEX 复核 | HEX 载荷地址 |
|---|---|---|
| Board C RX Debug | PASS，HEX SHA-256 见上文 | `0x08000000–0x0800639f`，Sector 0/1 |
| DM-MC02 RX Debug 115200 | PASS，HEX `5f726363e2642f36baf4539a4c09dbb292e58b40af38a9aefdcfe782b1d82473` | `0x08000000–0x0800548f`，Sector 0 |
| DM-MC02 RX Debug 921600 | PASS，HEX `c94828d897410cacfab670a7e32694765e906a802491d34fa4846cc72b91502b` | `0x08000000–0x0800548f`，Sector 0 |

在对应 ELF 中查 `ra03g_capture_sequence`、`ra03g_capture` 和 `ra03g_hold_request_ms`。整段读数要求两次 sequence 相等且为偶数。连续负载期间保持核心运行，可在发送停止且队列排空后取稳定快照。保存对端抓包及设备计时、板端采样时刻和此次读取是否暂停目标。

- `data_bytes`、`byte_hash` 是从驱动取出的 DATA 计数和连续 FNV-1a 32。相同启动窗口内用前后计数计算差值。完整哈希对照要求此前没有其他输入。线端抓包和文件 SHA-256 仍需归档。
- `idle_events`、`gap_events`、`last_gap_generation` 及 `status` 提供活动水位、已知丢弃、未知损失事件和按原因计数。记录输入前、故障期、恢复后各快照。未知损失保留未知标记。`last_data_ms` 与 parser 的时间戳使用板端毫秒时基。
- `dbus_frames` 是通过当轮对齐、解码及 generation 检查的候选数。采集停顿时生产输入一次可只留下最后一帧候选。`referee_state_frames` 和 `referee_power_frames` 计解析器接受事件，解析结果在诊断中不发布给控制。对于回放的单一合法 `0x0201` 帧流，`referee_state_frames` 可与发送帧数对照。
- 受控溢出时用 `ra03g_hold_request_ms` 单次暂停消费任务，最高 100 ms，IRQ 继续运行。将 `hold_start_ms`、`hold_end_ms` 与对端负载时间对齐，同时观察 `status.gap_counts.overflow` 与各项物理线错误计数。真实线路错误注入使用已核实电平且可记录波形的工装。

## 实板待验矩阵

Board C 的 MCU 端为 USART3/PC11 `100000 8E1` 和 USART6/PG9 `115200 8N1`。DM-MC02 为 UART5/PD2 `100000 8E2` 和 USART1/PA10 `115200` 或 `921600 8N1`。DBUS 使用 IDLE 边界，接线按实际 PCB、反相路径和连接器电平确认。测量窗口以对端采样为准。 [Board C 参考](../hardware/board_c_reference_analysis.md) · [DM-MC02 参考](../hardware/dmmc02_reference_analysis.md)

| 验收项 | 输入及采样方案 | 当前实板结果 |
|---|---|---|
| 双板真实 DBUS | 实际接收机连续至少 30 s，依次观察有效输入、断流、重连。记录型号、输入变化、线端完整帧/字节、板端对齐帧/字节、断流及首次恢复时间。可另用 300 帧定节拍回放，逐帧之间留出可测 IDLE。 | BLOCKED，缺接收机及已核实回放和采样链路 |
| 双板真实裁判 | 实际裁判设备，分别记录连接、稳定运行至少 30 s、断流和重连。注明协议与实测速率，统计线端 `0x0201` / `0x0202`、板端接受帧、退回和恢复时间。 | BLOCKED，缺裁判设备及采样链路 |
| 双板 115200 持续 RX | `8N1` 线速回放至少 60 s，确认实际帧间隙、时长和字节总数。比较输入与 DATA 计数/FNV、合法帧数、高水位、丢失和 GAP。 | MC02 已有 [115200 板间回放](HARDWARE_ACCEPTANCE.md#a10bbbe-115200-接收与溢出恢复)，独立线速与间隙待测 |
| 双板受控溢出 | 晚于第一个有效帧发起消费暂停。`115200 8N1` 使用 60 ms 请求，线上持续输入覆盖暂停区间。对照 511 槽容量，观察溢出原因、已知丢弃、恢复后新帧和间隔。DBUS 需另按 63 槽和 IDLE 占用核对。 | MC02 已在 115200 和 921600 受控溢出后重获有效帧，DBUS 待测 |
| 双板错误及恢复 | 回放良帧后分别注入线错和 CRC 坏帧，随后恢复同一合法字节流。保存第一笔错误和恢复波形、GAP 原因、代次变化、解析拒绝、首次恢复帧和毫秒差。 | MC02 已有 BREAK 与 CRC 分项结果，首帧时延及独立波形待测 |
| DM-MC02 921600 持续 RX | `8N1` 无间隙回放 251345 个 22 B 帧，共 5529590 B，理论线时约 60 s。记录实际速率及负载时长，比较原始 DATA 和帧数、FNV、GAP／丢失，再测受控溢出与重获有效帧。 | PARTIAL。已完成板间回放，高速诊断新增触限，独立波形待测 |

回放在忽略目录生成，例如 `python tests/diagnostics/ra03g/replay.py referee 251345 out/ra03g/referee.bin`。所生成的是离线合成字节序列。实际回放需产生日志和线上帧/字节证据。用生产解析器在 Host 复核的样本为 DBUS 300/300 帧、5400 B，裁判 251345/251345 帧、5529590 B、解析拒绝 0。FNV 分别为 `0x939657b5`、`0x4966f00f`。

## 留存证据索引

| 本工作树忽略目录内的文件 | 内容 |
|---|---|
| `out/ra03g/board-c-s{0,1}-{a,b}.{bin,log,exit}`、`board-c-s{0,1}-compare.json` | 本轮 Board C 完整备份、日志、进程状态和逐字节比对 |
| `out/ra03g/board-c-runtime.{cfg,log,exit}`、`board-c-images/` | 普通镜像心跳与离线生成的候选、恢复扇区及校验清单 |
| `out/ra03g/mc02-horco-s0.{bin,log,exit}`、`mc02-horco-s0-compare.json` | MC02 当前 Horco 同路径只读结果 |
| `out/ra03g/{host-ctest,team-python,team-llvm,replay-host-check}.log`、`out/ra03g/{dbus-300,referee-251345}.json` | Host CTest 100/100、工程测试 5/5、LLVM 增量检查、回放解析和数据期望 |
| `out/ra03g/standard/`、`out/ra03g/*-build.log` | 两板生产 Robot Debug/Release 和 MC02 921600 Debug，5/5 构建通过 |
| `out/ra03g-artifacts/` | 三份诊断候选的 ELF/MAP/HEX、导出校验、地址、SHA-256、符号及构建日志 |

历史可信源位于 `H:/rm27/RM-EC/out/dual-board-live-20261128-232222/{sensors-restored-0.bin,sensors-restored-1.bin}`、`H:/rm27/RM-EC/out/phase113/restore-payload.bin` 和 `H:/rm27/RM-EC/out/takeover-20261129/mc02-s0-a.bin`。固件、Flash 备份和设备原始日志保存在忽略目录。
