# 验收结论与工作区证据索引

源码包内可查阅模块用法和验证结论。下列 `out/` 路径相对于维护者的 RM-EC 工作区，原始日志与产物由项目归档保存。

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
