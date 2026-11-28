# DMMC02 BSP

接入后负责 DMMC02 的板级连接、外设资源分配和组件接口适配。使用 DMA 的板级接口需标明对应内存、缓冲区所有权、对齐与 Cache 维护责任。参见 [DMMC02 资料清单](../../docs/hardware/dmmc02.md)。

I2C V1 的 `dmmc02_i2c1` 绑定 PB8 SCL 和 PB9 SDA，AF4 开漏。P16 第 22/24 针与摄像头 SCCB 共线，只能同时由一个总线功能使用。构建时设置 `RMEC_DMMC02_I2C_V1=ON`，由应用显式初始化。板级设备复位需根据已接设备另行绑定。 [I2C 使用说明](../../docs/modules/i2c.md)

同一构建包含 `dmmc02_i2c2`，绑定 PB10 SCL 和 PB11 SDA，AF4 开漏，与外接 LCD 控制功能互斥。两路共享 D2PCLK1 和 GPIOB 门控，各自持有引脚、控制器门控与复位位。I2C2 已通过 Phase 12.2 的实板通信和测距测试，I2C1 实板为 NOT TESTED。 [资源矩阵（归档索引）](../../docs/development/evidence-index.md#evidence-2)
