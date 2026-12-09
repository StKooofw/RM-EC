# 双板正式固件与台架验收

## 准备正式镜像

| 板卡 | Debug / Release preset | 相对其构建目录的产物 |
|---|---|---|
| Board C | `f407-robot-debug` / `f407-robot-release` | `platform/stm32f407/firmware/rmec_board_c_rtos_robot.{elf,map,hex}` |
| DM-MC02 | `dmmc02-robot-debug` / `dmmc02-robot-release` | `rmec_dmmc02_rtos_robot.{elf,map,hex}` |

运行 `cmake --preset <preset>` 和 `cmake --build --preset <preset>`。记录 Git HEAD、工作树差异、工具链、preset、ELF/MAP/HEX SHA-256 和台架装配。通过以下命令核对本次 HEX 的校验和、装载范围与涉及扇区。

```powershell
python tools/debug/firmware_evidence.py inspect board_c <candidate.hex>
python tools/debug/firmware_evidence.py inspect dmmc02 <candidate.hex>
```

2026-11-28 的 Board C Robot 两种构建均涉及 Sector 0 和 1，MC02 两种构建均在 Sector 0 内。该批次的写前读回和恢复预期覆盖 Sector 0 和 1。后续 Board C 镜像须以当前 HEX 确定覆盖范围，在两个独立会话中完整读取每个涉写扇区，分别核对写后预期与恢复预期。本轮在 C 板实际验证了 Debug／Release 下载、整扇区读回、静默运行和普通固件恢复。Sector 1 含大量既有数据，恢复使用交叉复核的完整快照。 [板端验收记录](../architecture/execution-log.md#c-板链路恢复与当前固件验收--2026-11-28)

Board C 候选覆盖 S0–S2 时，可用仓库的 `board_c_images.py` 生成三个完整写后预期与恢复件。S0/S1 的归档和两轮读回按原分组传入，S2 通过 `--sector2` 传入同批可信归档及两份当次完整读回。输出的 `images.json` 记录地址、长度和摘要。

```powershell
python tests/diagnostics/ra03g/board_c_images.py candidate.hex `
    archive-s0.bin archive-s1.bin read-a-s0.bin read-a-s1.bin read-b-s0.bin read-b-s1.bin `
    --sector2 archive-s2.bin read-a-s2.bin read-b-s2.bin --output out/board-c-preflight
```

Board C 和 DM-MC02 的独立候选都可用 `firmware_images.py` 生成完整写后 Sector 预期及逐扇区恢复件。每个参数列表按 Sector 0 起的顺序提供可信归档、第一次完整读回和第二次完整读回。两次读取必须来自不同只读会话并保存为不同文件。工具检查三份扇区逐字节一致、目标型号扇区长度、HEX 地址范围及候选空洞擦除值，然后输出 `candidate-sN.bin`、`restore-sN.bin` 和 SHA-256 清单。它只准备离线文件，不连接探针或操作 Flash。任何差异、长度错误或未覆盖的 HEX 扇区都会拒绝生成输出。

```powershell
python tests/diagnostics/ra03g/firmware_images.py dmmc02 candidate.hex `
    --trusted out/preflight/archive-s0.bin `
    --read-a out/preflight/read-a-s0.bin `
    --read-b out/preflight/read-b-s0.bin `
    --output out/preflight/dmmc02-candidate
```

Board C 使用相同格式并将首个参数替换为 `board_c`。需要多个涉写扇区时，为三个参数分别按 S0、S1 等顺序添加完整扇区文件。Issue #18 已关闭，取消了额外独立有线探针的强制要求。MC02 每次写入继续按本流程核对目标身份、供电、保护状态、执行器隔离、实际涉写扇区、可信完整备份及可执行恢复载荷。

## 身份、备份、下载与恢复

两板默认使用 Horco 和支持 CMSIS-DAP 的 xPack OpenOCD。对同一目标仅接一只探针。用 ST-LINK 作备用时，记录原因和实际接线。只读前先核实目标板、实物线束、目标供电和执行器隔离，并将对应的 USB 探针序列号显式传给 OpenOCD。擦除、写入或恢复 Board C Sector 1 前，须确认完整原始扇区归档和已核对的恢复预期，保全扇区内的既有数据。

DM-MC02 默认使用 Horco 单工具路径。写前用同一 Horco 分别启动两次只读进程，完整采集每个涉写扇区，核对可信现有镜像及扇区尾部，保存原始数据、日志和 SHA-256。两次采集共用物理链路，证据覆盖读回复现性。锁定设备外的恢复载荷、范围和整扇区预期。出现身份、保护状态、链路或内容差异时停止该次操作并保存证据。Issue #18 的关闭记录保留为门禁决策历史，后续写入不再依赖该 Issue 的开放状态或额外独立探针。 [Issue #18 关闭记录](https://github.com/StKooofw/RM-EC/issues/18)

以下命令适用于已核实目标和接线的只读会话。从仓库根执行，将两只探针的 USB 序列号和输出路径替换为本次核实值。

```powershell
New-Item -ItemType Directory -Force -Path out/board-run | Out-Null
& $env:RMEC_OPENOCD -s . -l out/board-run/c-1.log -c 'set BOARD board_c' `
    -c 'set PROBE_SERIAL {confirmed-board-c-usb-serial}' -c 'set OUTPUT out/board-run/c-1.bin' -f tools/debug/read-sector.cfg
& $env:RMEC_OPENOCD -s . -l out/board-run/h-1.log -c 'set BOARD dmmc02' `
    -c 'set PROBE_SERIAL {confirmed-mc02-usb-serial}' -c 'set OUTPUT out/board-run/h-1.bin' -f tools/debug/read-sector.cfg
```

每次使用新的日志和输出文件。脚本只建立 MEM-AP 目标并读取 DAP、MCU、容量、保护与核心状态，检查成功后转储完整扇区。默认读取 Sector 0，采集 Sector 1 时在 `-f` 前加 `-c 'set SECTOR 1'`。用 `python tools/debug/firmware_evidence.py compare-sector <board> <trusted.bin> <capture1.bin> <capture2.bin> --sector <n>` 记录每份 SHA-256 和逐字节差异。保存退出码和 `READ_COMPLETE`。

以下写入及恢复流程仅适用于已获准的目标。确认恢复载荷和每个涉写扇区的原始内容后，在已确认的 Cortex 目标配置下暂停，显式擦除这些扇区，执行 `flash write_image <HEX> 0 ihex` 和 `verify_image <HEX> 0 ihex`。在另一次会话读取完整扇区，与由候选及已核定擦除尾部得到的预期逐字节比对，匹配后复位并核实运行。传输、Verify 或读回异常时停止操作。经只读对账后，按当次准入使用已核定的恢复载荷。Flash 全片擦除、Option Bytes 和计划外扇区均不属于该流程。 [Flash 读回流程](../../.agents/skills/rmec-flash-readback/SKILL.md) · [历史验收结论](../architecture/execution-log.md)

## 正常启动与外设证据

使用与当前 Flash 内容匹配的 ELF 调试。采集 Core 状态、Bootstrap／Idle、HAL／RTOS 时基、Fault，以及 `rmec_robot_tasks` 中任务运行次数和栈余量。静默 Robot 检查 `rmec_robot_can_status`、输入统计与 `rmec_robot_arm`，记录 CAN 和 UART 的实际输入条件。BMI088 使用两板独立示例，记录连续实际样本、时间与至少一次受控姿态变化。GPIO、PWM、ADC 和 I2C 按[能力矩阵](../architecture/capability-matrix.md)选择对应已有候选与实物，并按子项记录。

## Classic CAN

先在断开电机的隔离 1 Mbit/s 总线上连接已确认的活动对端及终端。从独立 CAN 台架开始。记录帧 ID、完整数据、板端与对端两侧的时间和计数。静默模式由对端发定序反馈，观察接收、时标、超时和恢复。主动模式保持未使能，仅在隔离台架采集零命令帧和 ACK。受控撤去对端再恢复，观测错误寄存器、接收新时标、队列行为和恢复。单节点缺 ACK 与实际 bus-off 分别取证，bus-off 只在硬件确实报告标志时登记。最后将通过的输入条件移入正式静默 Robot。

## MC02 RS485 与真实输入

`dmmc02-debug`／`dmmc02-release` 在独立构建目录启用 `RMEC_RS485_BENCH=ON`。接收工装验证之后，可以另建 `RMEC_RS485_ECHO_BENCH=ON` 版做定序请求应答及 DE 波形采集，详见[RS485 工装](../modules/adc_rs485.md)。真实设备接入时按具体设备资料确认线序、偏置、物理终端、串口参数、帧时序与协议判据。遥控和裁判分别回放合法帧、错帧、断流及恢复，再用真实对端复测，确保状态回到有效之前没有旧数据恢复在线。
