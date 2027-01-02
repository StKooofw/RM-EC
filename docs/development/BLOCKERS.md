# 阻塞记录

软件待复审与集成依赖见[PR 依赖表](pr-dependencies.md)。现场采证步骤及通过判据集中在[硬件验收](HARDWARE_ACCEPTANCE.md)。本表按具体工作包登记限制，不代表 RM-EC 长期目标或整个项目停止。Issue #18 已于 2026-12-10 关闭，不再构成 DM-MC02 开发、烧录、集成或实板验收的长期阻塞。后续每次 Flash 操作仍按[双板验收流程](dual-board-validation.md)核对目标、实际写入扇区、完整备份、恢复载荷、Verify 和运行结果。

| 受影响工作 | 当前证据与解除条件 | 可继续工作 |
| --- | --- | --- |
| #14 UART | [双板 Flash 诊断收发](HARDWARE_ACCEPTANCE.md#2027-01-01-双板-uart-诊断收发)已覆盖两个方向和两种配置。[MC02 原程序](HARDWARE_ACCEPTANCE.md#2027-01-01-mc02-原程序补写)已恢复。[#391 两档实测](HARDWARE_ACCEPTANCE.md#正式-robot-高速输入)各出现一次触限。[a10bbbe 两档复测](HARDWARE_ACCEPTANCE.md#a10bbbe-正式-robot-高速输入)四个窗口未触限，状态与功率 CRC 隔离均通过。[正式 Robot 115200](HARDWARE_ACCEPTANCE.md#a10bbbe-正式-robot-115200-输入)另四窗完成断流与重获，两板计时差 112–126 ms 超过 30 ms。[单次 BREAK 后的恢复](HARDWARE_ACCEPTANCE.md#a10bbbe-真实帧错误与新流恢复)在 MC02 已收齐定序数据。高速 Release 溢出恢复窗和高速 Debug 帧错误恢复窗各触限一次，未证明生产提交时有无留尾。真实 DBUS、裁判设备与独立波形仍缺。 | 分开判定板间传输、真实设备协议及线侧速率 |
| #15 CAN | [双板互联](HARDWARE_ACCEPTANCE.md#2026-12-27-双板-can-互联)、过滤及 FIFO 有记录。[静默前晚到故障与恢复重试](../architecture/ra04-can-bench-validation.md)已做 Host 回归。仍需总线断开、Bus-Off、重连首帧和独立抓取。 | 沿用已有物理总线证据，单列故障试次 |
| #16 P4 RS485 | [V1 回显](../modules/adc_rs485.md)已覆盖软件观察间隔达到 10 ms 的旧前缀失效。尚缺可控真实对端、方向切换波形、最短周转和失联恢复。 | 保留已有板内隔离证据 |
| RA-03f、RA-04a、RA-04b 历史忽略目录不可核验 | 未在既有备份和卷影中恢复三组原始目录。对应提交与 Actions 保留，外置已保全证据另有 SHA-256 清单。只能用原始的可追溯副本关闭缺失项。 | 基于已审提交可重跑回归，记录为新日期、新候选的新证据。 |

Issue #18 的 Horco 单工具决定、关闭说明和 MC02 Debug/Release Topic/Daemon 实板结果见[当前验收记录](HARDWARE_ACCEPTANCE.md#2026-12-10-mc02-topicdaemon-debugrelease-实板试次)。现场通信对端和外设验收缺口仍按 UART、CAN、RS485 各自记录。

更早的执行日志或能力条目中仍可见日期化 `BLOCKED` 记录。它们保留对应历史状态，不代表当前项目阻塞。#14–#16 的线侧测试因对端或采样设备缺失而保持各自的 **HARDWARE VERIFICATION PENDING**。
