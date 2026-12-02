# 模块成熟度目录

按模块名、板卡或等级搜索本页。L0 为试验，L1 为软件开发，L2 需要对应硬件证据，L3 需要实际车型及比赛版本验收。当前各模块均无 L3 证据。

| 模块 | 范围 | 等级 | 可核对证据 |
|---|---|---|---|
| System Core / FreeRTOS | Board C、DM-MC02 | L2 | Phase 14 双板时基和运行记录，`out/phase14/phase14-report.md` |
| GPIO / PWM | DM-MC02 | L2 | Phase 08.3 实体按键和 Phase 10.3 蜂鸣器停用证据。PB15 直接波形待测 |
| UART V1 | DM-MC02 USART1 | L2 | Phase 07.3T 环回和 Phase 08.3 共存 |
| SPI / BMI088 | Board C SPI1、DM-MC02 SPI2 | L2 | Phase 14 两板实际采样 |
| I2C / IST8310 | Board C I2C3 | L2 | Phase 11.3 裸机和 Phase 14 RTOS |
| I2C / VL53L0X | DM-MC02 I2C2 外接 | L2 | Phase 14 启停、近远对照和异常恢复 |
| I2C1 | DM-MC02 | L1 | 主机和目标构建，实板待测 |
| Classic CAN / DJI 电机 / 轮式控制 | 两板 | L1 | Host 分组、失联与零命令，ARM 镜像；隔离物理总线待验 |
| Classic CAN / 达妙反馈台架 | 两板 | L1 | Host 验证精确 RX ID、静默设置、监督在线/超时/硬件错误/恢复屏障和禁用输出。Board C 与 DM-MC02 DM-listen Debug 固件候选已编译、生成 ELF/MAP/HEX。实机反馈与参数待验 |
| DBUS / 裁判 | 两板正常入口 | L1 | BSP IRQ 到消费路径的 Host 测试覆盖接收时标、积压、断流、回绕和 CRC，MC02 921600 持续吞吐待验 |
| PID / Filter / CRC | 通用组件 | L1 | `rmec_protocol_components` 与 Host 底盘链路 |
| Message Center / Motor Service / Daemon / Logger | 静态服务 | L1 | 独立 Host 用例与两板链接 |
| Task Registry / 跨任务通知 / 诊断事件 | 本轮软件路径 | L1 | Host 注册、回绕和双订阅者替身；固件实调度与串口待验 |
| 诊断基础台架 | Board C 非执行器候选 | L2 | 既有 ISR 队列、负载、IWDG 实测，`out/release-a-diagnostics/report.md` |
| SPI DMA | DM-MC02 BMI088 候选 | L0 | SRAM1 缓冲区和 IRQ 链接，缓存开启的数据一致性待测 |

[21 章对照](../architecture/engineering-audit.md)
