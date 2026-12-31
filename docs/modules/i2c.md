# I2C V1

Phase 11.3 冻结三个 I2C V1 公共入口。V1 使用静态 BSP 单总线、7-bit 地址和同步轮询。公共头 `components/i2c/rmec_i2c.h` 依赖 System Core 状态码和 C11 标准类型。

| API | 合同 |
|---|---|
| `rmec_i2c_init` | 接收 BSP 实例和 `scl_hz`。零值或空参数返回 `RMEC_ERROR_INVALID_PARAM`，不支持的正速率返回 `RMEC_ERROR_NOT_SUPPORTED`。已初始化或正在使用的实例返回 `RMEC_ERROR_BUSY`，配置失败释放本次资源。 |
| `rmec_i2c_deinit` | 释放外设，SCL/SDA 回到无内部上下拉的 GPIO 输入。未初始化或重复释放返回 `RMEC_ERROR_NOT_INITIALIZED`，操作中返回 `RMEC_ERROR_BUSY`。失效实例可释放后再初始化。 |
| `rmec_i2c_transfer` | 原始地址 `0x08–0x77`，每段 0–255 B，非零长度要求有效缓冲，至少一段非空。TX、RX、可选诊断存储由调用者保证互不重叠，并保持有效到返回。 |

写和读各自生成 START、方向地址和 STOP。组合事务先写、再发 repeated START 并读，最后产生一次 STOP。最后一个接收字节由主机 NACK。传输失败时丢弃 RX，已发送的写字节可能已被设备接受。

超时参数为 1–1000 ms，从等待初始 BUSY 到确认最终 STOP 共用一笔预算，回绕由 `rmec_time_elapsed_ms` 处理。时基冻结时，连续 100,000 次未推进的检查触发有界退出。调用者须使用可推进的 System Core 时基并独占实例。ISR 禁止调用，原子状态负责拒绝重入，应用负责跨任务交接和序列化。

两板在开始和结束事务时都等待挂起的 START 或 STOP 清除。Board C 释放时直接复位本实例，避免在命令挂起时写 CR1。初始 BUSY 超时返回 `RMEC_ERROR_TIMEOUT` 和 `BUS_BUSY`，本次没有发 START。地址或数据 NACK、ARLO、BERR 和 OVR 通过可选 `rmec_i2c_result_t` 报告。F407 对 NACK 在仍持有总线时请求 STOP，ARLO 不请求 STOP。活动事务失败后，清理最多额外使用 2 ms 时基预算。NACK 或 ARLO 清理后确认空闲、线路释放且无残留接收或错误，即可重试。其他活动异常或收尾无法确认时禁用外设，并以 `needs_reinit` 要求显式 `deinit` 和 `init`。驱动不会重放事务。Board C 诊断中，控制器重新初始化后仍遇到 `BUS_BUSY` 时，通过 PG6 复位传感器、重新配置并读取 ID。

## Board C 集成

`bsp/board_c/board_c_i2c.h` 提供 `board_c_i2c3`。Platform 使用 F407 CMSIS、I2C3、PA8/PC9 AF4 开漏，依官方例程以 PCLK1 42 MHz、400 kHz Fast-mode duty 2 推导配置。普通镜像 `rmec_board_c_readiness` 启动时保持 I2C3 关闭。配置 `-DRMEC_BOARD_C_IST8310_DIAGNOSTIC=ON` 生成独立诊断镜像 `rmec_board_c_ist8310`，使用 USART6 TX（PG14 AF8）。Board C 裸机通信、UART 和 HAL Tick 共存已实测，RTOS 路径待验。 [资源审计](../architecture/i2c-resource-audit.md) · [Phase 11.3 报告（归档索引）](../development/evidence-index.md#evidence-3)

2026-12-04（UTC+08:00），Board C RTOS 传感器 Debug 的基线镜像在地址 NACK 后未恢复 IST8310 通信。首次地址错误按预期识别，随后的 ID 检查和 24 次采样均失败。F407 后端现在等待硬件清除待处理的 START 或 STOP，符合 RM0090 §27.6.1 的 CR1 访问约束。清理预算耗尽时通过该实例的 RCC 复位进入需显式重建的状态。Host 回归覆盖等待阶段保留 CR1 和 SR1，以及超时期间保留其他 RCC 复位位。修订后的 Debug 和 Release 在同一块 Board C 实测地址 NACK、再次读取正确 ID、持续采样和 I2C 释放均通过。两次测试也验证了 BMI088 持续采样和 SPI 释放，结束后均恢复原 CAN bench 固件并逐扇区核对。实际 I2C 和 UART 线侧波形仍待采集。

## DM-MC02 集成

配置 `-DRMEC_DMMC02_I2C_V1=ON` 生成裸机或 FreeRTOS `_i2c` 镜像。应用显式使用 `bsp/dmmc02/dmmc02_i2c.h` 的 `dmmc02_i2c1`，配置 `.scl_hz = 100000U`。后端要求 64 MHz D2PCLK1，使用 PB8/PB9 AF4 开漏，P16 针 22/24 与摄像头 SCCB 共线。实板通信和实际线速待验证。G431 后端留待后续移植。 [Phase 12.0 报告（归档索引）](../development/evidence-index.md#evidence-21)

Phase 12.1 复跑了 Host 与 ARM 回归。现场缺少可用 I2C 对端，DM-MC02 实板 I2C 验收为 **NOT TESTED**。 [Phase 12.1 报告（归档索引）](../development/evidence-index.md#evidence-22)

Phase 12.2 在 DM-MC02 的 I2C2（PB10/PB11 AF4）验证了外接的 VL53L0X 模块。BSP 实例为 `dmmc02_i2c2`，首测采用 100 kHz 配置。PB10/PB11 与外接 LCD 控制脚互斥。诊断选项 `RMEC_DMMC02_VL53L0X_DIAGNOSTIC=ON` 只用于候选镜像，普通固件默认关闭两路 I2C。 [Phase 12.2 报告（归档索引）](../development/evidence-index.md#evidence-23)

Phase 12.3 的 `_i2c` 候选同时保留两个静态总线实例。每条总线独立管理事务与故障状态，应用为每条总线指定单一所有者，并保持共享 I2C 内核时钟与当前 64 MHz 绑定一致。 [资源矩阵（归档索引）](../development/evidence-index.md#evidence-2) · [VL53L0X 组件](vl53l0x.md)

Host 的裸机和 RTOS `combined_recovery` 用例通过正式 `rmec_i2c_transfer` 发起 I2C1 组合读。寄存器替身在首字节后保持 SCL 低，触发接收超时并阻止 STOP 完成。检查有效前缀、未读尾部、`needs_reinit` 与 I2C2 的寄存器和 GPIOB、RCC 状态。模拟对端释放 SCL 后，显式重建 I2C1，再验证写地址阶段、重复起始、完整 RX 和 AUTOEND/STOPF 收尾。线侧故障恢复、P16 SCCB 兼容和实际波形仍为 **NOT TESTED**。 [Host 用例](../../tests/unit/stm32h7_i2c_test.c)

## IST8310 只读示例

调用前由所有者完成实例初始化，并在未来实板阶段核实器件供电、复位和总线条件。

```c
const uint8_t reg = 0x00U;
uint8_t id = 0U;
rmec_i2c_result_t result;
const rmec_status_t status =
    rmec_i2c_transfer(bus, 0x0EU, &reg, 1U, &id, 1U, 10U, &result);
const bool identified = status == RMEC_OK && id == 0x10U;
```

`rmec_i2c_transaction` 在 Host 检查事务合同。`rmec_ist8310_init` 检查 ID 后写入并回读四项官方配置，`rmec_ist8310_read` 检查 DRDY 后返回三轴原始计数。Phase 11.3 实板获得 1,000/1,000 次正确 ID 和 16 个有效样本。实际阻值、电压与波形未单独测量。
