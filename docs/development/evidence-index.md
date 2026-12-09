# 验收结论与工作区证据索引

源码包内可查阅模块用法和验证结论。下列 `out/` 路径相对于维护者的 RM-EC 工作区，原始日志与产物由项目归档保存。

状态更新 · 2026-12-10。Issue #18 已关闭。此索引中较早的“MC02 写入 BLOCKED”仅表示当时的候选和现场状态。后续写入按正常 Horco 流程逐次核对目标、范围、备份与恢复。

| 场景 | 结论 |
|---|---|
| BMI088 | Phase 14 两板均取得真实加速度和角速度数据 |
| IST8310 | Board C I2C3 裸机和 RTOS 均取得测量，RTOS 候选验证 NACK 后恢复 |
| VL53L0X | DM-MC02 I2C2 外接模块，Phase 14 十轮启停及近远组通过，绝对精度与波形待验 |
| DM-MC02 I2C1 | 离线移植，实板待验 |
| Board C 双订阅者 | 独立非执行器候选，两路通知、超时和恢复均有 GDB 记录 |

<a id="evidence-1"></a>
- Phase 14 BSP 资源与验收 · `out/phase14/board-c-bsp-report.md`
<a id="evidence-2"></a>
- 资源矩阵 · `out/phase123/i2c-multi-controller-matrix.md`
<a id="evidence-3"></a>
- Phase 11.3 报告 · `out/phase113/phase113-report.md`
<a id="evidence-4"></a>
- 门禁 · `out/phase112/board-c-i2c-readiness.json`
<a id="evidence-5"></a>
- Phase 12.1 电气记录 · `out/phase121/electrical-validation.json`
<a id="evidence-6"></a>
- DM-MC02 资源审计 · `out/phase120/dm-mc02-i2c-resource-audit.md`
<a id="evidence-7"></a>
- 获取日志 · `out/phase111/official-download.log`
<a id="evidence-8"></a>
- 官方参考审计 · `out/phase110/official-reference-audit.json`
<a id="evidence-9"></a>
- 资源矩阵 · `out/phase110/i2c-resource-matrix.json`
<a id="evidence-10"></a>
- 冻结记录 · `out/phase113/i2c-v1-api-freeze.json`
<a id="evidence-11"></a>
- H723 后端复核 · `out/phase120/h723-i2c-backend-review.md`
<a id="evidence-12"></a>
- Phase 11.1 报告 · `out/phase111/phase111-report.md`
<a id="evidence-13"></a>
- Phase 11.2 报告 · `out/phase112/phase112-report.md`
<a id="evidence-14"></a>
- 板端结果 · `out/phase113/hardware-validation.json`
<a id="evidence-15"></a>
- 验收记录 · `out/phase121/phase121-report.md`
<a id="evidence-16"></a>
- 双板能力矩阵 · `out/components-review/dual-board-matrix.md`
<a id="evidence-17"></a>
- 板端记录 · `out/phase14/phase14-report.md`
<a id="evidence-18"></a>
- 实板报告 · `out/phase113/phase113-report.md`
<a id="evidence-19"></a>
- Phase 12.1 记录 · `out/phase121/phase121-report.md`
<a id="evidence-20"></a>
- 验收报告 · `out/phase14/bmi088-component-report.md`
<a id="evidence-21"></a>
- Phase 12.0 报告 · `out/phase120/phase120-report.md`
<a id="evidence-22"></a>
- Phase 12.1 报告 · `out/phase121/phase121-report.md`
<a id="evidence-23"></a>
- Phase 12.2 报告 · `out/phase122/phase122-report.md`
<a id="evidence-24"></a>
- Board C 裸机通信 · `out/phase113/phase113-report.md`
<a id="evidence-25"></a>
- Phase 14 RTOS 与故障恢复 · `out/phase14/ist8310-component-report.md`
<a id="evidence-26"></a>
- 实板记录 · `out/phase122/phase122-report.md`
<a id="evidence-27"></a>
- 组件验收 · `out/phase123/vl53l0x-component-review.md`
<a id="evidence-28"></a>
- Phase 14 原始数据与结论 · `out/phase14/vl53l0x-component-report.md`
<a id="evidence-29"></a>
- 后端审查 · `out/phase120/h723-i2c-backend-review.md`

Board C 本轮原始记录位于 `out/topic-board/profile-observe.log`，复位后整扇区对照见 `out/topic-board/board.log`。

## 双板 Topic 诊断

Board C 和 DM-MC02 共用 [Topic 工装](../../tests/hardware/board_c_topic_validation.c)。使用 `f407-rtos-debug`、`f407-rtos-release`、`dmmc02-rtos-debug` 或 `dmmc02-rtos-release`，配置时传入 `-DRMEC_TOPIC_BOARD_BENCH=ON`。例如在仓库根运行：

```powershell
cmake --preset dmmc02-rtos-debug -B out/build/dmmc02-topic-debug -DRMEC_TOPIC_BOARD_BENCH=ON
cmake --build out/build/dmmc02-topic-debug
```

MC02 产物名为 `rmec_dmmc02_rtos_topic`，Board C 沿用 `rmec_board_c_rtos`。分别使用独立构建目录，且调试符号须对应正在运行的镜像。

启动前登记一个静态 Topic，并创建两个订阅任务和一个发布任务。两个订阅任务各有自己的游标。发布任务连续写入 `10` 和 `11`，两名订阅者第一次读取都应取得 `11`、序号 `2`。无新消息时，80 ms 等待结束后应得到 `RMEC_TOPIC_STALE` 并保留 `11`。下一条 `29` 唤醒两者，均应取得序号 `3`。现场验收读取 `rmec_topic_board_results[0..1]`，每项应满足 `first=11`、`timeout_status=RMEC_TOPIC_STALE`、`recovered=29`、`errors=0` 和 `done=1`，并核对 `rmec_robot_diag` 中两个订阅者各有一条 timeout 和 recover。Board C 现场试次和 MC02 `979a11d` Debug/Release 试次均已完成，具体结果见[集中硬件验收](HARDWARE_ACCEPTANCE.md)。其他通信与设备组合仍需独立验收。
