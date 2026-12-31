# VL53L0X 测距组件

DM-MC02 的测距记录使用临时外接于 I2C2 的 VL53L0X，普通固件可脱离该模块运行。

`rmec_vl53l0x` 使用 RM-EC I2C V1 和 System Core 时基。组件按 7-bit 地址 `0x29` 访问已经供电并解除复位的设备，复用 Phase 12.2 的 SPAD、默认调谐和参考校准流程。初始化首先读取型号 `0xEE`，随后回读验证测量序列与中断配置。 [组件源文件](../../components/vl53l0x/rmec_vl53l0x.c)

调用方先初始化 BSP 总线，用零初始化的 `rmec_vl53l0x_t` 绑定 `.bus` 和 `.time`。时基需要提供递增的 `now_ms` 和有界的 `delay_ms`。设备和总线都由同一前台或任务所有者访问，多个使用者需串行交接。

| API | 行为 |
|---|---|
| `rmec_vl53l0x_read_id` | 在默认寄存器页读取型号，由调用者与 `RMEC_VL53L0X_MODEL_ID` 比较，不启动测距。 |
| `rmec_vl53l0x_init` | 初始化设备。`io_2v8` 按模块 I/O 接法选择，DM-MC02 Phase 12.2 采用 `true`。 |
| `rmec_vl53l0x_read_single` | 在空闲状态发起单次测距，等待启动位清除和结果就绪。 |
| `rmec_vl53l0x_start_continuous` | 启用背靠背连续测距。 |
| `rmec_vl53l0x_read_continuous` | 从连续模式读取一帧并清除本次中断。 |
| `rmec_vl53l0x_stop` | 等待器件报告停止完成，再回到空闲。空闲时返回成功。 |

`RMEC_OK` 表示成功取得一帧。仅在 `sample.valid` 为真时使用 `distance_mm`，`raw_status` 保留设备原始状态。组件使用原始状态 11 作为有效规则。发生读写错误或等待超时时，原输出保持不变，`last_io` 保留本次底层故障原因与 `needs_reinit`。每笔 I2C 事务预算为 10 ms，设备就绪等待按 300 ms 和 300 次轮询限界。就绪寄存器读取完成时若已达到时限，本轮超时，不消费该帧。单次测距包含串行的两个就绪等待。

连续读失败后，调用方可检查 `last_io` 并按总线契约恢复后重试。启动、单次测距或停止中途失败后，先恢复底层总线，再调用 `stop` 清理设备状态。若清理仍失败，由板级复位或重新上电后重建实例。初始化中途失败后同样由调用方复位设备再重试。设备重置和总线生命周期归调用者管理。

Phase 12.2 实板证据来自 DM-MC02 的 FreeRTOS Debug 诊断镜像。Phase 12.3 的组件化镜像通过 Host 和 ARM 验证，实板状态为 NOT TESTED。距离是未经本项目标定的模块输出。 [实板记录（归档索引）](../development/evidence-index.md#evidence-26) · [组件验收（归档索引）](../development/evidence-index.md#evidence-27)

Phase 14 在 DM-MC02 I2C2 RTOS 候选中用正式组件完成十轮有效停止/重启、有效故障恢复、近远目标组验证。近组 116–123 mm，复测远组 223–237 mm，均 20/20 有效。首次远组仍有 20 帧 raw status 4。绝对精度、远距离上限、实际 I2C 波形与上拉参数待测。 [Phase 14 原始数据与结论（归档索引）](../development/evidence-index.md#evidence-28)
