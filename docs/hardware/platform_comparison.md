# Board C 与 DM-MC02 平台差异

表中参数来自固定快照的官方综合工程与原厂资料。两块实板的运行状态尚待验证。逐项来源和例程差异见 [Board C 审计](board_c_reference_analysis.md)与 [DM-MC02 审计](dmmc02_reference_analysis.md)。

| 项目 | Board C | DMMC02 / DM-MC02 | RM-EC 设计影响 |
| --- | --- | --- | --- |
| MCU | STM32F407IG，Keil `STM32F407IGHx`，UFBGA176。实板订货后缀待确认 | STM32H723VGT6，LQFP100 | 分别选择 Device/SVD、启动代码和调试目标 |
| CPU | 单核 Cortex-M4F | 单核 Cortex-M7，单/双精度 FPU | 各自确定 `-mcpu`、FPU、浮点 ABI 和 RTOS 端口 |
| 时钟 | HSE 12 MHz，核心与 AHB 168 MHz，APB1/2 为 42/84 MHz | HSE 24 MHz，ALL 核心 480 MHz、AHB 240 MHz、APB1–4 120 MHz | 平台拥有 RCC 与时钟树，驱动依据实际 kernel clock 计算时序 |
| Flash | 1 MiB 内部 | 1 MiB 内部，外接 W25Q64JV 8 MiB | 分别确认擦除布局、启动区和参数存储规划 |
| SRAM | 128 KiB 主 SRAM + 64 KiB CCM | 564 KiB 含 Backup，ITCM/AXI 共享 192 KiB，含 DTCM、D2/D3 SRAM | 各自链接布局，明确各 DMA 控制器可达区域 |
| Cache / MPU | HAL 启用 Flash 接口缓存 | M7 I/D-Cache 各 32 KiB，32 B 行，ALL 关闭，独立例程配置不同 | H7 Cache 和 MPU 归平台，DMA 交接由 BSP 负责 |
| DMA | DMA1/2，Stream + Channel | DMA1/2 + DMAMUX1，另有 MDMA 与 BDMA，带跨域限制 | 统一方向、生命周期和所有权，具体通道、地址、对齐由目标配置提供 |
| CAN | bxCAN1/2，综合例程 Classic 1 Mbit/s | 三路 FDCAN，ALL 使用 Classic 1 Mbit/s，单例有 FD+BRS | 可复用帧格式与纯协议，CAN FD 作为可选能力，过滤器与 RAM 配置独立 |
| UART | USART1/3/6，USART3 常见于 DBUS 例程 | USART1/2/3/10、UART7，例程另用 UART5 接 SBUS，有两路 RS485 | 由 BSP 提供串口用途、物理层、收发方向、空闲事件与缓冲策略 |
| SPI / I2C | 综合例程 SPI1/2，I2C1/2/3 | ALL SPI1/2/6，板级 IIC 接口与示例复用有差异，OV5640 用 GPIO SCCB | 驱动以总线事务为接口。片选、模式、时钟与复用由 BSP 绑定 |
| ADC | ADC1 内温、ADC3 采电源 | ALL ADC1 双通道、16 位和 DMA | 共用采样结果接口，通道、分辨率、分压与参考电压由板级提供 |
| PWM / TIM | 综合例程有 TIM1/3/4/5/8/10，手册标出外部 PWM 接口 | ALL 有 TIM1/2/3/12，手册标 4 路外部 PWM | 对业务使用脉宽、周期等单位。板端负责时钟、通道和电源映射 |
| RTOS | FreeRTOS 10.0.1，1 kHz，heap_4，阈值 5 | FreeRTOS 10.3.1，1 kHz，heap_4，阈值 5。ALL HAL 时基 TIM23 | 锁定内核版本，逐目标选择端口、配置和 ISR 优先级 |
| Debug | 官方 SWD，另有 BOOT 配置及 micro USB 接口 | 官方 SWD，Keil 引用 H72x/H73x 1 MiB Flash 算法 | 共享调试工作流，目标脚本、复位和 Flash 参数逐板验收 |
| Toolchain | Keil MDK / ARMCC 5.06u6 | Keil MDK / ARMCC 5.06u7 | RM-EC GNU 构建需要各自的可追溯启动文件、链接布局和 ARM ELF 验证 |

## 移植边界与接口建议

1. **跨平台复用**。优先复用项目自有的协议编解码、环形缓冲、数学和纯状态逻辑，配套主机测试。引用第三方代码前按文件核对来源和许可。
2. **平台专属**。启动、链接、时钟、NVIC、DMA 路由、MPU、Cache、HAL 和 IRQ 分派各自由 Platform 维护。BSP 将板上的总线、引脚、收发器、电源与逻辑用途关联。
3. **Cache 和 DMA**。H7 需要独立的平台实现。建议在 BSP 的 DMA 通道边界维护可达内存、方向、最小对齐和 CPU/DMA 所有权。实际使用缓存区时，在交接点选择正确的维护操作。把相邻共享缓存行纳入测试。
4. **缓冲区**。统一管理约束和验证方式，优先明确每个传输所用的静态 section 和 map 断言。若出现多个消费者及共享需求，再评估通用分配器。
5. **Clock API**。首版可共享供驱动查询的有限时钟契约，板端保留 RCC 配置。实际需求明确后再定义通用 API。
6. **IRQ 配置**。先统一优先级规则、命名和检查，由各目标维护 IRQ 表，标记是否调用 `FromISR`。现有证据尚无通用动态 IRQ 配置接口的需求。
7. **Board Capability**。建议静态描述可选能力，至少区分 Classic CAN / FD、RS485、DMA 约束和 PWM 通道，供 BSP 注入和整机组装校验。
8. **F407 首板**。优先验证板卡身份、最小 GNU 启动、GPIO 或 UART 观测、SWD，并用单路 Classic CAN 或一条 DMA 路径建立后续对照。
9. **H7 验证**。先核对共享 SRAM 选项位、链接 map 和时钟。随后用 ADC 或 UART DMA 验证地址与一致性，按独立用例开启 D-Cache，最后验证 RTOS 优先级与 FDCAN Classic/FD。相机和外存留作后续组合测试。

许可边界见 [许可证审计](reference_licenses.md)。
