# I2C V1 资源与官方参考审计

Phase 11.3 已用 Board C 的 I2C3 与 IST8310 完成首板裸机验收。实板读得 `WHO_AM_I=0x10` 并取得有效测量。原理图给出上拉与供电设计，阻值、电压和波形未独立实测。下文保留早期设计审计和参考资料。 [Phase 11.3 报告（归档索引）](../development/evidence-index.md#evidence-3)

## Board C · STM32F407IGHx

| 审查项 | 结论与证据 |
|---|---|
| 连线 | DJI《RoboMaster 开发板 C 型用户手册》印刷页 16（PDF 页 18）给出 U11 IST8310，SCL/SDA 为 `I2C3_SCL` / `I2C3_SDA`。印刷页 18 的引脚表对应 PA8 / PC9，复位 PG6、数据就绪 PG3。官方 `11.ist8310/Src/i2c.c:59–80` 配置两线 AF4 开漏并开启 GPIOA、GPIOC、I2C3 时钟。 |
| 电气设计 | 手册图中 R124（SCL）和 R125（SDA）均为 4.7 kΩ，接 `VCC_3V3_IMU`。U11 的 DVDD、AVDD 也接该轨。例程另启 GPIO 内部上拉。移植参数由板级上拉和实际波形决定。 |
| 实装与共享 | 手册电路确认 U11 设计连接，Phase 11.3 的 ID、配置回读及测量确认当前目标上的设备可用。PCB 修订、BOM/焊接选项及总线额外负载未独立确认。综合例程把 OLED 放在 I2C2，BMI088 放在 SPI1。 |
| 只读候选 | IST8310 `0x0E`（7-bit），读 `WHO_AM_I`（`0x00`），期待 `0x10`。事务为 `S → 0x1C ACK → 0x00 ACK → Sr → 0x1D ACK → 0x10 NACK → P`。`0x1C/0x1D` 为线上的地址字节。写阶段只设置寄存器指针，首轮诊断排除复位与配置寄存器写入，先确认器件已供电且脱离复位。 |
| RM-EC 集成 | `platform/stm32f407/firmware/CMakeLists.txt` 将 I2C 静态库链接到 Phase 11.2 的裸机准备镜像。`bsp/board_c/board_c_i2c.c` 绑定 PA8/PC9。包含这两脚的五份官方 `.ioc` 均将其分给 I2C3。准备镜像中无静态冲突，PA8 的 MCO1 复用仍为互斥选项。最终应用与实物仍须核对引脚所有权和外部负载。 [门禁（归档索引）](../development/evidence-index.md#evidence-4) |

官方 `11.ist8310/Src/main.c:86–103,121–151` 从 `HAL_Init` 和时钟树进入 GPIO、I2C3，再进入 `ist8310_init` 和主循环磁场读取。`ist8310.ioc:115` 与 HAL 配置采用 HSE 12 MHz，PLL `M=6/N=168/P=2` 给出 SYSCLK 168 MHz，APB1 `/4` 得 42 MHz。`system_stm32f4xx.c:67–69` 另有 25 MHz 的编译回退值，移植时统一确认各编译单元的 HSE 定义和实板晶振。I2C3 例程为 400 kHz、Fast-mode duty 2、7-bit。依 F4 HAL `stm32f4xx_hal_i2c.h:656–661` 计算，42 MHz 对应 `CR2.FREQ=42`、`CCR=35`（`FS=1, DUTY=0`）、`TRISE=13`。这些是参考例程的名义参数。首板诊断速率由 applicable errata、上升时间及目标约束共同决定。

`bsp/boards/ist8310driver.c:26–27,57–84,131–136` 将器件 ID 检查和从 `0x03` 连续读取 6 B 分开。完整初始化先通过 PG6 复位并延时，再读取 ID、写配置寄存器并读回核对。`ist8310driver_middleware.h:23` 定义地址 `0x0E`，对应 `.c:67,86,105,125,138–155,197,213` 的阻塞 `HAL_I2C_Mem_Read/Write` 调用左移地址、传入 10 ms、依赖 `HAL_Delay`，并丢弃 HAL 返回值。这条例程调用链运行在裸机主循环。可借鉴引脚、连线、ID 与传输顺序，RM-EC 由设备层表达寄存器和复位协议，由通用驱动传播错误与整笔超时。

例程 F4 HAL 在 `stm32f4xx_hal_i2c.c:431–524` 配置 PE、`CR2.FREQ`、`TRISE`、`CCR`。`HAL_I2C_Mem_Read`（2530 起）先用内部固定 25 ms 等 BUSY，再通过 `I2C_RequestMemoryRead`（6453 起）写指针并发 repeated START。接收 1、2、N 字节分别处理 ACK、POS、ADDR、BTF、STOP。通用状态等待（6797）、主机地址等待（6831）和 ACK 失败处理（7038）给出 flag 等待及 AF/NACK 逻辑。应借鉴芯片时序，统一替换固定 BUSY 预算和 HAL tick 语义，明确异常收尾。综合 `20.standard_robot/Src/i2c.c:32–189` 初始化 I2C1/2/3，I2C2 占用 DMA1 Stream7，OLED 的实际 DMA 调用见 `components/devices/OLED.c:401` 及 `bsp/boards/bsp_i2c.c:256`。HAL 提供 IRQ/DMA 入口，独立 IST8310 例程选择 polling。

## DM-MC02 · STM32H723VGT6

Phase 12.1 只读确认当前目标为 H723 Z 修订。官方设计资料未列板载 IST8310，当前未提供 I2C 对端或 P16 实测数据。 [Phase 12.1 电气记录（归档索引）](../development/evidence-index.md#evidence-5)

| 路径 | 已确认设计 | 决策与待核 |
|---|---|---|
| PB8 / PB9 | DS13313 Rev 4 表 8 对应 I2C1 AF4，也可映射 I2C4 AF6。V1.0 原理图页 6 将 `DCMI_SCL(PB08)` / `DCMI_SDA(PB09)` 连接到摄像头 SIO_C/SIO_D 与 P16 针 22/24。图中两路 SCCB 各有 10 kΩ 上拉到 `VCC_3V3`，摄像座另有 2.8 V 和 1.5 V 供电。 | 同一对脚只能绑定一个实例，且 GPIO SCCB 与硬件 I2C 互斥。模块实装、实际 I/O 容限、并联上拉、外接负载及电平实测为 **UNKNOWN**。 |
| PB10 / PB11 | DS13313 表 8 对应 I2C2 AF4。原理图页 5 走外接 LCD `U13` 针 6/7，针 1 是 `VCC_5VS` 供电脚。`CtrBoard-H7_ALL.ioc:275–282` 和 `Core/Src/gpio.c:100` 把两脚用作 `LCD_BLK` / `LCD_RES` GPIO 输出。 | LCD 用途有直接冲突。原理图该页没有为这两条线给出可确认的本板 I2C 上拉，外接 LCD 布线、上拉和总线电压为 **UNKNOWN**。 |
| OV5640 | `CtrBoard-H7_OV5640/Core/Src/main.c:133` 调 `ov5640_init`。`User/ov5640.c:31–52,217–235` 与 `ov5640.h:88–89` 读取 `0x300A/0x300B`，期望 `0x5640`。`User/sccb.h:7,11–17` 用地址字节 `0x78`（7-bit `0x3C`）和 PB8/PB9。`User/sccb.c:313–383` 的读流程使用 GPIO 并在寄存器指针后 STOP，再 START。 | 摄像示例依赖模块供电、复位、时钟与 SCCB 行为，完整初始化还写器件配置。硬件 I2C repeated START 兼容性、独立只读上电条件和装配待确认。当前未确定板载 I2C 对端。 |

`CtrBoard-H7_ALL/Core/Src/main.c` 没有初始化硬件 I2C。`.ioc:496–497` 列出的 120 MHz 是 CubeMX 时钟树数值，随 ALL 打包的 H7 HAL 提供初始化、阻塞内存读及 STOP/NACK 等待参考。Phase 12.0 在 P16 绑定 I2C1 AF4，采用现有 RM-EC 64 MHz D2PCLK1，实板条件待验证。 [DM-MC02 资源审计（归档索引）](../development/evidence-index.md#evidence-6)

## MCU 端差异

| MCU | 实例、时钟、AF | 时序与事务 | 错误与恢复 |
|---|---|---|---|
| F407 | 设备 CMSIS `stm32f407xx.h:1094–1096` 定义 I2C1/2/3，时钟来自 APB1 PCLK1。Board C 三组官方 AF4 绑定为 PB8/PB9、PF1/PF0、PA8/PC9。 | RM0090 的经典接口。`CR2.FREQ`、`CCR`、`TRISE` 支持 Standard/Fast。使用 `SB/ADDR/TXE/RXNE/BTF` 与 `DR`。按 `SR1` 后 `SR2` 清 ADDR，1/2/多字节接收须匹配 ACK/POS 与 STOP 时序。 | `SR1.AF/BERR/ARLO/OVR` 按对应规则清除，`SR2.BUSY` 须区分外部占线和内部状态。可做针对实例的 PE/SWRST/RCC 复位与重新初始化，外部设备仍可能拉低总线。 |
| H723 | 设备 CMSIS `stm32h723xx.h:2444–2448` 与 DS13313 确认 I2C1–5。I2C1/2/3/5 的共享选择为 `D2CCIP2R.I2C1235SEL`（PCLK1/PLL3R/HSI/CSI），I2C4 的 `D3CCIPR.I2C4SEL` 独立（PCLK4/PLL3R/HSI/CSI）。AF 见上表，其他实例按封装核查。 | RM0468 的硬件计数接口。按 kernel clock、滤波、边沿及 SDA/SCL 约束计算 `TIMINGR` 的 PRESC、SCLDEL、SDADEL、SCLH、SCLL。Standard/Fast 可用，Fm+ 依引脚和电气条件。用 `TXIS/RXNE`、`NBYTES`、`TC/TCR`、`AUTOEND/STOPF` 管理阶段、重载和收尾。 | `ISR` 读 NACKF/BERR/ARLO/OVR 等，按 `ICR` 清除，BUSY 结合引脚判断。复位限本实例，核对 `ES0491 §2.18`。 |
| G431 | 厂商 `stm32g431xx.h:1089–1095,8046–8063` 定义 I2C1/2/3，各有 `RCC_CCIPR.I2CxSEL`。CubeG4 RCC 扩展头给出 PCLK1/SYSCLK/HSI。引脚 AF 须使用具体封装 AF 表，目标板映射 **UNKNOWN**。 | RM0440 与 CubeG4 HAL 使用 `TIMINGR`、`TXIS/RXNE`、`NBYTES`、`TC/TCR`、`AUTOEND/STOPF`。Standard/Fast 可用，Fm+ 作为独立引脚与电气核验。HAL/LL 时序字段可借鉴，RCC 及时序值按 G431 重算。 | `ISR/ICR` 与实例复位。不能以共享寄存器名字推断与 H723 的勘误和恢复顺序相同。 |

ES0491 §2.18.1/.2 对 H723 A/Z 有主模式相关条目。前者规定 kernel 采样约束，按规范最小数据建立时间分别至少为 4/10/20 MHz（Standard/Fast/Fm+）。后者说明主模式可能产生虚假 BERR，事务本身可继续，后端须依硅修订应用说明并保留诊断。§2.18 的从机限制及 TXDR 双写条目还须在实现时按实际传输和时钟比逐项筛选。F407 **ES0182** 和 G431 **ES0431** 的 ST 下载本轮未成功，适用修订和完整 I2C 条目保持 **UNKNOWN**。F407 起始速率、异常 STOP 与短接收顺序，以及 G431 采样、BERR 与超时恢复均在相应 backend 启用前关闭此证据缺口。离线实现根据原厂 CMSIS/HAL 的实际状态机开展。

三个 MCU 的外设 STOP/复位用于处理本实例状态。物理总线清理按 NXP UM10204 Rev 7.0 §3.1.16 与 BSP 电气条件评估。SCL 被外部保持低时，应在板级确认复位或供电路径。SCL 已释放而 SDA 卡低时，规范给出最多九个时钟脉冲的途径。当前设计将此操作留给有电气及所有权证据的 BSP 专项验证。

Phase 11.1 重试 ES0182 与 ES0431 的原厂下载，记录见 [获取日志（归档索引）](../development/evidence-index.md#evidence-7)。ES0431 对应 G431/G441，H723 对应本地已有的 ES0491。F407 的实际硅修订、适用勘误和可启用速率仍待核验。

## 资源隔离

- DM-MC02 的 GPIO User Key PA15、USART1 PA9/PA10、SPI2 PB13 与 PC0–PC3、PWM TIM12 CH2 PB15，与候选 SCL/SDA 没有直接焊盘重叠。I2C1 由 `bsp/dmmc02/dmmc02_i2c.c` 静态绑定。若采用摄像头方案，另审查 PB12 RESET、PC5 PWDN 和 PA8 MCO1。
- 现有 DM-MC02 定时器所有权为 TIM23 HAL Tick（RTOS）、SysTick FreeRTOS Tick（RTOS）或 HAL Tick（裸机）、TIM5 UART 硬件计时。I2C 仅消费 System Core 绑定时基。参考 `timer-resource-audit.md`、`stm32h7_uart.c:106–113`、`dmmc02_hal_timebase_tim23.c` 及 `dmmc02_platform.c:19`。
- V1 polling 无 I2C event/error IRQ、DMA/DMAMUX 或独占定时器需求。Board C 导入须排查官方应用 UART、SPI1/BMI088、TIM4 蜂鸣器以及其他 PWM、OLED、GPIO 和 MCO/DMA/IRQ 配置。PA8 作为 I2C3_SCL 时不可并用 MCO1。I2C2 OLED 的现有 DMA 路径不随 I2C3 导入。尚未集成的 Board C 所有权最终核对待完成。

板级资料、关键位置与可核对快照见 [官方参考审计（归档索引）](../development/evidence-index.md#evidence-8) 和 [资源矩阵（归档索引）](../development/evidence-index.md#evidence-9)。
