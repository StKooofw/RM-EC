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

## 身份、备份、下载与恢复

用支持相应 ST-LINK 或 CMSIS-DAP 驱动的 xPack OpenOCD。对同一目标仅接一只探针。Board C 当前使用 Horco，ST-LINK 属于历史链路。Board C 只读前先核实实物线束、目标供电和执行器隔离，并将对应的 USB 探针序列号显式传给 OpenOCD。擦除、写入或恢复 Board C Sector 1 前，须确认完整原始扇区归档和已核对的恢复预期，保全扇区内的既有数据。

**DM-MC02 的 [Issue #18](https://github.com/StKooofw/RM-EC/issues/18) 约束新镜像写入、Flash 擦除和其他破坏性 Flash 操作。** 当前运行的历史固件可通过日常 Horco 链路执行非破坏性运行、通信、外设测试及状态采集。核对目标身份、接线与供电后，可只读检查保护状态和整扇区内容。根据现有镜像与匹配 ELF 选择可观测的用例。Board C 按自身备份、写入范围和恢复流程验证。

#18 的独立路径复核等待可用的独立有线探针、实物 SWD 线束和供电实测。条件齐备后，通过两次独立会话采集完整受涉扇区，核对可信基线、实际尾部和恢复载荷。Horco 同路径复读归入重复性证据。身份、保护、链路或内容出现异常时，保留原件并进入专项诊断。总控逐项审查现场证据后另行评估写入准入。受控历史附录由专项负责人保管。

以下命令示例用于已满足只读前置条件且已获现场准入的目标。DM-MC02 的 ST-LINK 示例仅适用于已核实的独立有线探针。从仓库根执行，路径和 Board C 探针序列号换成实际环境。

```powershell
New-Item -ItemType Directory -Force -Path out/board-run | Out-Null
& $env:RMEC_OPENOCD -l out/board-run/c-1.log -c 'set BOARD board_c' -c 'set PROBE horco' `
    -c 'set PROBE_SERIAL {confirmed-board-c-usb-serial}' -c 'set OUTPUT out/board-run/c-1.bin' -f tools/debug/read-sector.cfg
& $env:RMEC_OPENOCD -l out/board-run/h-1.log -c 'set BOARD dmmc02' -c 'set PROBE stlink' `
    -c 'set OUTPUT out/board-run/h-1.bin' -f tools/debug/read-sector.cfg
```

MC02 日常只读使用 `PROBE=horco` 并显式指定 `PROBE_SERIAL`，证据归入既有调试路径。每次使用新的日志和输出文件。脚本只建立 MEM-AP 目标并读取 DAP、MCU、容量、保护与核心状态，检查成功后转储完整扇区。默认读取 Sector 0，采集 Sector 1 时在 `-f` 前加 `-c 'set SECTOR 1'`。用 `python tools/debug/firmware_evidence.py compare-sector <board> <trusted.bin> <capture1.bin> <capture2.bin> --sector <n>` 记录每份 SHA-256 和逐字节差异。保存退出码和 `READ_COMPLETE`。文件匹配用于核对内容，物理独立性由探针、接线和会话记录确认。

以下写入及恢复流程仅适用于已获明确放行的目标。DM-MC02 新镜像写入仍为 **BLOCKED**。只有确认恢复载荷和每个扇区的原始内容后，才执行对应写入。在已确认的 Cortex 目标配置下，暂停并显式擦除已备份的扇区，执行 `flash write_image <HEX> 0 ihex` 和 `verify_image <HEX> 0 ihex`。在另一次会话读取完整扇区并与由候选及已核定擦除尾部得到的预期逐字节比对，随后复位运行。恢复归档普通镜像时按同样步骤执行。 [Flash 读回流程](../../.agents/skills/rmec-flash-readback/SKILL.md) · [历史验收结论](../architecture/execution-log.md)

## 正常启动与外设证据

使用与当前 Flash 内容匹配的 ELF 调试。采集 Core 状态、Bootstrap／Idle、HAL／RTOS 时基、Fault，以及 `rmec_robot_tasks` 中任务运行次数和栈余量。静默 Robot 检查 `rmec_robot_can_status`、输入统计与 `rmec_robot_arm`，记录 CAN 和 UART 的实际输入条件。BMI088 使用两板独立示例，记录连续实际样本、时间与至少一次受控姿态变化。GPIO、PWM、ADC 和 I2C 按[能力矩阵](../architecture/capability-matrix.md)选择对应已有候选与实物，并按子项记录。

## Classic CAN

先在断开电机的隔离 1 Mbit/s 总线上连接已确认的活动对端及终端。从独立 CAN 台架开始。记录帧 ID、完整数据、板端与对端两侧的时间和计数。静默模式由对端发定序反馈，观察接收、时标、超时和恢复。主动模式保持未使能，仅在隔离台架采集零命令帧和 ACK。受控撤去对端再恢复，观测错误寄存器、接收新时标、队列行为和恢复。单节点缺 ACK 与实际 bus-off 分别取证，bus-off 只在硬件确实报告标志时登记。最后将通过的输入条件移入正式静默 Robot。

## MC02 RS485 与真实输入

`dmmc02-debug`／`dmmc02-release` 在独立构建目录启用 `RMEC_RS485_BENCH=ON`。接收工装验证之后，可以另建 `RMEC_RS485_ECHO_BENCH=ON` 版做定序请求应答及 DE 波形采集，详见[RS485 工装](../modules/adc_rs485.md)。真实设备接入时按具体设备资料确认线序、偏置、物理终端、串口参数、帧时序与协议判据。遥控和裁判分别回放合法帧、错帧、断流及恢复，再用真实对端复测，确保状态回到有效之前没有旧数据恢复在线。
