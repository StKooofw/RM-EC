# I2C V1 设计

**状态 FROZEN。** 首个实现采用静态单总线、7-bit controller、同步 polling 和整笔有限超时。三个公开签名沿用 Phase 11.0 草案。 [模块说明](../modules/i2c.md) · [冻结记录（归档索引）](../development/evidence-index.md#evidence-10)

## 分层和资源

| 层级 | 职责 |
|---|---|
| Components | 通用 C11 参数检查、事务模型、生命周期、时限与状态转换。复用 `components/system/rmec_status.h` 和 `rmec_time.h`。 |
| Platform | 按 MCU 实现 I2C 状态机、时钟门控、AF 开漏、滤波与时序、错误清除和实例级复位。F407 使用对应 HAL/LL 时序作为参考。选用任何阻塞 HAL 路径前须证明其 BUSY 与其他等待共享 RM-EC 时限。 |
| BSP | 定义静态总线实例、速率组合、引脚和时钟所有权。初始化失败回退本次配置，释放总线时恢复板级规定的安全高阻或开漏释放状态。GPIO 普通资源配置与 I2C AF 绑定互斥。 |
| 设备层／诊断应用 | 选择地址，按设备规定构造寄存器指针及数据，解释 ID，管理复位、供电与设备访问。首个诊断仅读 IST8310 WHO_AM_I。 |

Phase 11.1 在 `components/i2c/` 实现公开及内部接口，在 `platform/stm32f407/firmware/` 和 `bsp/board_c/` 实现 F407 后端与绑定。Phase 11.3 完成 Board C 裸机实板验证。Phase 12.0 实现 H723 独立后端和 DM-MC02 I2C1 BSP，内部事务长度对应硬件 NBYTES。H723 裸机和 RTOS 候选离线验证通过。G431 后端后续独立启用。 [H723 后端复核（归档索引）](../development/evidence-index.md#evidence-11)

## 事务与时间

单次调用使用一个 7-bit 地址。写事务发 START、地址写、数据、STOP。读事务发 START、地址读、读数据、主机在最后一字节发 NACK，随后 STOP。组合事务在写完且确认最后写字节已完成后发 repeated START，转读阶段。全程只有最终 STOP。器件地址 NACK 与主机主动结束读的 NACK 分开处理。单/多寄存器、连续读写通过设备层组装缓冲区。

从首次检查总线 BUSY 开始计时，地址、字节等待、repeated START 和 STOP 共享同一事务预算。活动事务失败后，使用额外 2 ms 的有界清理预算，必要时执行固定上界的退出动作。采用 `rmec_time_elapsed_ms` 的无符号减法处理回绕。等待循环检查总期限，即使 flag 持续就绪也会到期。任务抢占会影响实际返回时刻，调用期间时基和必要中断须能推进。

裸机由前台持有实例，FreeRTOS 由一个任务持有实例。V1 禁止 ISR 和持有会阻断时基的临界区。短状态保护仅覆盖所有权与重入检测，传输时保持中断可运行。F407 如需保护 ADDR、ACK/POS、STOP 的短寄存器序列，需以官方时序及实际抢占分析证明范围，临界区内禁止轮询和等待 tick。应用层可在外部串行访问或交给单一任务，公共 API 保持独立于 RTOS 类型。

## 错误退出和恢复

| 触发 | 状态和责任 |
|---|---|
| 本实例正在执行，或检测到重入 | `RMEC_ERROR_BUSY`，保持正在执行的事务。 |
| 初始 BUSY 持续、等待 flag/STOP 到期 | `RMEC_ERROR_TIMEOUT`，区分 `BUS_BUSY` 和 `TIMEOUT` 诊断。起始等待超时时没有本调用的 START，也不发 STOP。 |
| 地址或数据 NACK | `RMEC_ERROR_HARDWARE` 附对应原因。按芯片契约在仍有所有权时请求 STOP 或消费已产生的 STOP，清理错误。 |
| Arbitration Lost | `RMEC_ERROR_HARDWARE` 附 `ARBITRATION_LOST`。停止本次读写，清理本机标志，避免替仍持有总线的主机发 STOP。V1 的运行前提仍是单主机。 |
| BERR、OVR 等 | `RMEC_ERROR_HARDWARE` 附相应原因。按硅修订判断虚假 BERR，按具体实例规则处理标志和有限收尾。 |
| 超时、失败后的状态 | 仅在外设和总线可重新使用时回到 READY。清理未确认时标记需重新初始化，保留原始错误与 `needs_reinit`，后续传输拒绝进入硬件。deinit 后在总线释放条件下 init。不会自动重放，已送达的写数据可能已被设备消费。 |
| SDA/SCL 物理卡低 | 记录 BUSY 或线路诊断。Platform 外设复位仅恢复本控制器状态。BSP 可另行评估设备复位/供电，以及仅 SDA 卡低时的开漏脉冲方案。取得适用器件、电气、占用和其他主机状态证据后单独验证。 |

状态诊断采用调用者可选的小型结果结构，统一状态码继续兼容 UART/SPI/GPIO/PWM。RX 失败前可能已改写部分接收区，调用者应丢弃此次结果。V1 暂不报告细粒度字节计数，F4 `TXE` 与新型 `TXIS` 本身不足以证明远端已消费。

## V1 范围

保留 7-bit、静态 BSP 绑定、有限时间 polling、写、读、带 repeated START 的组合事务、基本错误分类。寄存器访问由组合事务或写缓冲实现。Standard/Fast 的具体速率由 BSP 和后端核定，公开配置写 Hz。每阶段上限 255 B，覆盖首设备和常见连续寄存器访问，可将新型控制器的每阶段事务限定为一个 NBYTES，未来增量单独验证。

延期 DMA/IRQ，因为首个 ID 事务传输量小，异步路径还需所有权、回调和内存可达性验证。延期多主、复杂调度与自动发现，因为首板总线是固定单主，扫描会触发未确认设备访问。动态注册、队列和分配没有当前调用方需求。10-bit、Fm+、任意多阶段组合及自动 GPIO 总线清理也留给有设备或板端证据的专项阶段。

## 实现和后续验收

1. Phase 11.1 已验证通用 API 参数、生命周期、三种事务、长度上限、回绕、时限、错误退出及重入。F407 后端按固定时钟合同编译，按官方参考静态审查 1/2/N 字节接收和 STOP。活动故障保留原诊断，需要时禁用外设直到显式释放和重新初始化。 [Phase 11.1 报告（归档索引）](../development/evidence-index.md#evidence-12)
2. Phase 11.2 完成 Board C 启动文件、链接脚本、HSE 与 PCLK1 的离线集成。Debug/Release 整机链接通过，实际启动、ES0182 的硅修订适用性和物理线时序待验证。 [Phase 11.2 报告（归档索引）](../development/evidence-index.md#evidence-13)
3. Phase 11.3 验证 Board C 裸机 WHO_AM_I、配置回读、基础测量、NACK、超时、设备复位恢复及普通固件恢复。波形、Board C FreeRTOS 和跨硅修订验证待取得。 [板端结果（归档索引）](../development/evidence-index.md#evidence-14)
4. Phase 12.1 复验 DM-MC02 H723 寄存器 Mock、共享 API 和候选构建。现场无可用 I2C 对端，实板事务、恢复、RTOS 共存及波形均为 NOT TESTED。 [验收记录（归档索引）](../development/evidence-index.md#evidence-15)

引脚、电气、候选和证据缺口见 [资源审计](i2c-resource-audit.md)。
