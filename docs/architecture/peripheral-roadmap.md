# RM-EC 外设路线图

Phase 10.3 关闭 PWM V1，冻结公共 API，接受 TIM12 CH2／PB15 AF2 作为 DM-MC02 板载蜂鸣器绑定。Phase 10.2 的 P11 PA0／TIM2 CH1 保留为独立仪器记录。Phase 11.1 完成 I2C V1 离线实现、Host 验证及 F407 静态库编译。 [PWM 模块](../modules/pwm_timer.md) · [定时器台账](timer-resource-audit.md) · [I2C 模块](../modules/i2c.md)

| 顺序 | 交付范围与条件 |
|---|---|
| 1 I2C（Phase 12.3） | 冻结 API 下收尾静态多控制器架构，交付 VL53L0X 组件。Board C I2C3 与 DM-MC02 I2C2 沿用已有实板证据，I2C1 为离线实现 |
| 2 ADC | 适合作为 I2C 首板条件不足时的后续候选。核对官方 ADC1、板级量测路径、输入范围、参考与校准 |
| 3 CAN/FDCAN | 先统一 Classic CAN 帧和状态语义，再审计 bxCAN/FDCAN、收发器供电、终端和对端 |
| 按需求 通用 Timer | 有独立捕获、编码器或触发需求后定义合同，保留 TIM23、SysTick、TIM5 及已分配 PWM 资源 |
| 按需求 DMA | 随选定外设的实际吞吐需求审计内存可达性、缓存一致性、请求映射、IRQ 和所有权 |

Board C I2C3（PA8/PC9）与 IST8310 已取得实板功能证据。ES0182、波形和 Board C FreeRTOS 共存仍待独立验证。DM-MC02 摄像头 SCCB 与 P16 共线，LCD 路径存在 GPIO 用途冲突。 [资源审计](i2c-resource-audit.md) · [I2C V1 设计](i2c-v1-design.md) · [实板报告（归档索引）](../development/evidence-index.md#evidence-18)

G431 随目标板确认具体封装 AF、引脚及资源。未能完成安全首板核验时，ADC 可另行开展架构审计。

Board C 和 G431 逐板审查和移植。输入捕获、编码器、同步、多通道和高级 PWM 以使用场景为依据分期选型。 [架构](overview.md) · [官方参考索引](../../reference/README.md)
