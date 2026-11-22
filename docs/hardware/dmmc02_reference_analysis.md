# 达妙 DM-MC02 官方参考工程分析

分析基线为 `kit-miao/dm-mc02` 的 `master`，提交 `0ad8a919495c6da38f36b9352ca1118e490ef4c2`。相对路径以 `reference/dmmc02/` 为根。下文 `ALL` 指 `例程/CtrBoard-H7_ALL/`，`MPU`、`FDCAN`、`OV5640` 等缩写对应 `例程/CtrBoard-H7_<名称>/`。**已验证**指本快照源码、工程配置、手册或数据手册提供直接证据。**推导**指根据上述配置计算。**NOT VERIFIED** 指缺少构建或实板证据。

## 板卡、芯片与构建

| 项目 | 依据与结论 |
| --- | --- |
| 板型及版本 | 根 `README.md` 命名 DM-MC02，`说明书/达妙科技DM-MC-Board02电机开发板使用说明书V1.1.pdf` 命名 DM-MC-Board02。`2D图纸/原理图/CtrBoard-H7_V1.0-240124.pdf` 与 `CtrBoard-H7_V1.0-管脚标注图240127.pdf` 对应 V1.0。V1.1 是说明书版本，团队手中 PCB 版本需核对丝印。 |
| MCU | **STM32H723VGT6**，LQFP100，单核 Cortex-M7，带单/双精度 FPU，器件头的 `__CM7_REV=0x0100` 标注 r1p0。依据为手册 §2、原理图第一页 U14、`ALL/CtrBoard-H7_ALL.ioc` 的 `Mcu.CPN/Mcu.Package`、`ALL/MDK-ARM/CtrBoard-H7_ALL.uvprojx` 的 `Device/Cpu/Define` 与 `ALL/Drivers/CMSIS/Device/ST/STM32H7xx/Include/stm32h723xx.h`。头文件家族宏为 `STM32H723xx`。 |
| 工程入口 | `ALL/CtrBoard-H7_ALL.ioc`、`ALL/MDK-ARM/CtrBoard-H7_ALL.uvprojx`、`ALL/Core/Src/main.c`。ALL 的 `Core` 为生成的入口与外设，`App`、`Bsp`、`Algorithm` 为示例应用代码，`Drivers`、`Middlewares` 和 `USB_DEVICE` 提供依赖与 USB。 |
| 工具链 | ALL 的 `.ioc` 由 CubeMX 6.10.0 生成，目标为 MDK-ARM V5.27。打开 `.uvprojx` 构建，工程标记 ARMCC 5.06 update 7 build 960、STM32H7xx_DFP 3.1.1。已有生成源码，CubeMX 用于重新生成。`Cpu` 中的 `CLOCK(12000000)` 为工程元数据，运行时频率由 RCC 代码配置。GNU 构建为 NOT VERIFIED。未发现板端 GCC/CMake 构建入口，CMSIS 子树的 `CMakeLists.txt` 属于 DSP 等第三方工程。 |
| 启动与链接 | `ALL/MDK-ARM/startup_stm32h723xx.s:Reset_Handler` 调用 `SystemInit` 后进入 ARMCC `__main`。`ALL/Core/Src/system_stm32h7xx.c:SystemInit` 条件启用 FPU、恢复 RCC，并有条件化的向量表重定位代码，`USER_VECT_TAB_ADDRESS` 默认未定义。ALL 的 `.uvprojx` 从目标配置生成布局，`ScatterFile` 为空，仓库无 `.sct`、`.ld` 或 `.map`。 |
| HAL / CMSIS | `.ioc:ProjectManager.FirmwarePackage` 标为 STM32CubeH7 1.11.1，`ALL/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal.c` 为 HAL 1.11.1，`ALL/Drivers/CMSIS/Include/cmsis_version.h` 为 CMSIS-Core(M) 5.3，`ALL/Drivers/CMSIS/Device/ST/STM32H7xx/Include/stm32h7xx.h` 为 CMSIS Device 1.10.3。 |
| 资料目录 | 根目录为 `说明书/`、`2D图纸/`、`3D模型/`、`图片/`、`例程/` 和三种 README 文件。例程目录有 18 个工程，包括 ALL、ADC、CAN、FDCAN、UART、RS485、DBUS、TIM、USB、MPU、OV5640、LCD、W25Q64、KEY、BUZZER、WS2812、IMU、IMU_TempCtrl。 |

## 时钟与内存

随库 `说明书/数据手册/stm32h723vg.pdf`（DS13313 Rev 4）标称最高 550 MHz。手册 §2、原理图和 `ALL/Core/Inc/stm32h7xx_hal_conf.h:HSE_VALUE` 标明 HSE 24 MHz。ALL 的 `Core/Src/main.c:SystemClock_Config` 选择 LDO、VOS0、PLL1 M/N/P/Q/R = 2/40/1/4/2，Flash latency 3。对应 `.ioc:RCC.*` 为 CPU/SYSCLK 480 MHz、HCLK/AXI 240 MHz、APB1–4 120 MHz。FDCAN 取 PLL1Q 120 MHz，USB 选择 HSI48，ADC 取 PLL2P 96 MHz 再经过 `/64`，SPI6 取 HSE。通过 `main.c`、`adc.c`、`fdcan.c`、`spi.c` 及 `.ioc` 交叉核对。

ALL 的 `HAL_RCC_MCOConfig` 把 MCO1 选到 HSI。相机例程 `OV5640/Core/Src/main.c` 选 HSE 直出 24 MHz，与手册 §2 相符。涉及相机时应采用相机例程与实际板上 MCO 测量作为依据。

HSI 保持启用且 `/1`，名义 64 MHz，`HSICalibrationValue=64` 是校准码。`system_stm32h7xx.c:148–149` 的 `SystemCoreClock` 和 `SystemD2Clock` 初值均为 64 MHz，`stm32h7xx_hal_rcc.c:1220–1235` 按 RCC 配置更新，预期分别为 480 MHz、240 MHz。`RCC.MCO1PinFreq_Value` 为 64 MHz，实板频率和校准误差为 NOT VERIFIED。

| 外设内核 | ALL 配置及频率 | 证据 |
| --- | --- | --- |
| FDCAN1/2/3 | PLL1Q，120 MHz | `fdcan.c` MSP 和 `.ioc:RCC.FDCANFreq_Value` |
| SPI1/2 和 SPI6 | PLL1Q 120 MHz，`/4` 和 `/32` 分别得 30 MHz、3.75 MHz。SPI6 取 HSE 24 MHz，`/4` 得 6 MHz | `spi.c` 的时钟源和 `BaudRatePrescaler` |
| USART1/10、USART2/3、UART7 | USART1/10 用 APB2，其余用 APB1，均为 120 MHz | `usart.c:266–425` 和 `.ioc:RCC.USART*Freq_Value` |
| ADC1 | PLL2 M/N/P = 2/16/2，PLL2P 96 MHz，异步 `/64` 得 1.5 MHz | `adc.c:48–49,116–125` |
| TIM1/2、TIM23 | `.ioc` 报 TIM1/2 240 MHz。TIM23 用 PCLK1 和 APB1 分频信息计算时基，按例程配置推导输入 240 MHz，时基计数 1 MHz | `.ioc:RCC.Tim*OutputFreq_Value`、`stm32h7xx_hal_timebase_tim.c:62–85` |
| USB、OCTOSPI2 | USB HSI48。OCTOSPI2 kernel 源为 D1 HCLK 240 MHz，例程 `Init.ClockPrescaler=3` | `.ioc:RCC.USB*`、`USB_DEVICE/Target/usbd_conf.c`、`octospi.c:62,99–100` |

以下物理容量由 DS13313 §3.3 和 `stm32h723xx.h` 的地址宏交叉核对。564 KiB 合计含备份 SRAM，ITCM 和 AXI 共享的 192 KiB 只计算一次。

| Memory Region | Base Address | Size | CPU Accessible | DMA Accessible | Cache | Source |
| --- | --- | --- | --- | --- | --- | --- |
| 内部 Flash | `0x08000000` | 1 MiB | 是 | DS 图 3 有跨域读取通路，ALL 未用作 DMA 缓冲 | ALL I/D-Cache 关闭 | DS 图 3、`ALL .uvprojx:21` |
| ITCM | `0x00000000` | 64–256 KiB | 是，TCM 端口 | MDMA。DMA1/2、BDMA 无 TCM 直达路径 | TCM 路径 | DS §3.3.2、§3.12、`D1_ITCMRAM_BASE` |
| DTCM | `0x20000000` | 128 KiB | 是，TCM 端口 | MDMA。DMA1/2、BDMA 无 TCM 直达路径 | TCM 路径 | DS §3.3.2、§3.12、`D1_DTCMRAM_BASE` |
| D1 AXI SRAM | `0x24000000`，共享区起点 `0x24020000` | 128–320 KiB | 是 | DMA1/2 经 D2→D1 桥，MDMA 经 AXI | ALL D-Cache 关闭，其他例程查 MPU | DS 图 3、`D1_AXISRAM1_BASE`、`D1_AXISRAM2_BASE` |
| D2 AHB SRAM1 / SRAM2 | `0x30000000` / `0x30004000` | 各 16 KiB | 是，跨域桥 | DMA1/2 在 D2 直接可达，MDMA 经 D1→D2 | ALL D-Cache 关闭 | DS §3.3.2、图 3、`D2_AHBSRAM1_BASE`、`D2_AHBSRAM2_BASE` |
| D3 SRAM4 | `0x38000000` | 16 KiB | 是，跨域桥 | BDMA 本域可达，DMA1/2 经 D2→D3 | ALL D-Cache 关闭 | DS §3.3.2、图 3、`D3_SRAM_BASE` |
| D3 Backup SRAM | `0x38800000` | 4 KiB | 受备份域访问控制 | DS 图 3 给出 D3 通路，访问条件/用例为 NOT VERIFIED | ALL 无使用证据 | DS §3.3.2、图 3、`D3_BKPSRAM_BASE` |
| 板外 QSPI Flash | `0x70000000` 为 OCTOSPI2 映射窗口 | W25Q64JV，8 MiB | W25Q64 例程入口初始化并测试间接访问，另有内存映射函数，入口启用为 NOT VERIFIED | 外存 DMA 实际用法为 NOT VERIFIED | 实际映射属性为 NOT VERIFIED | 手册 §15、器件头 `OCTOSPI2_BASE`、`ALL/Core/Src/octospi.c`、`W25Q64/Devices/W25Q64/w25q64.c:138–174` |

DS 指 `说明书/数据手册/stm32h723vg.pdf`，地址宏位于 `ALL/Drivers/CMSIS/Device/ST/STM32H7xx/Include/stm32h723xx.h:2054–2072`。CPU 和 DMA 栏描述手册总线能力，地址读写还受时钟、权限、控制器和方向影响。`ALL .uvprojx:21,247–254,308–309` 声明 Flash、128 KiB DTCM 和 320 KiB AXI。仓库没有 map 来证明 `.data`、`.bss`、栈或堆的最终落点，实板 ITCM/AXI 分配和 Option Bytes 为 NOT VERIFIED。MPU 的 `.RAM_D1` 是源码段名，`.RAM_D2/.RAM_D3` 是定义，OV5640 的 `0x24000000` 是明确的运行时指针。手册参数表写作 `8Mb`，§15 使用 8 Mbytes，表中按芯片型号及 §15 记录。

## 外设和板级接口

| 项目 | 文件证据与适用范围 |
| --- | --- |
| FDCAN | ALL 的 `.ioc` 与 `Core/Src/fdcan.c` 给出 FDCAN1 PD0/PD1、FDCAN2 PB5/PB6、FDCAN3 PD12/PD13（RX/TX），Classic Normal，PLL1Q 120 MHz，名义 prescaler 24，TSEG1/2=2/2，SJW=1，换算 1 Mbit/s。三个 MessageRAMOffset 为 `0`、`0x406`、`0x812`，HAL `FDCAN_CalcultateRamBlockAddresses` 以 32 位字作偏移。按每路 1 个标准过滤器、32 个 RX FIFO0 元素、32 个 TX FIFO 元素以及每个 8 字节载荷元素占 4 字计算，ALL 每路用 257 字，三个起点后的区间无重叠且落在 DS §3.42 所列 10 KiB 内。独立 FDCAN 例程用 FD+BRS，`.ioc` 的 kernel clock 为 80 MHz，配置和 ALL 分开审查。该例 FDCAN2 的 DataTimeSeg2=1、DataSyncJumpWidth=2 需在采用前核对。说明书 §3 规定 CAN 收发器使用 5 V，需 USB 或板卡 24 V 供电。 |
| UART / RS485 / SBUS | ALL `Core/Src/usart.c` 和 `.ioc` 配置 USART1 PA9/PA10、UART7 PE8/PE7、USART10 PE3/PE2（TX/RX），另有 RS485 USART2 PD5/PD6/PD4、USART3 PD8/PD9/PB14（TX/RX/DE），ALL 初始速率均为 921600。说明书 §6 的 SBUS 表列 PC02，但 V1.0 原理图的反相电路输出网名为 `UART5_RX(PD02)`，管脚图也标 PD02。`DBUS/Core/Src/usart.c:44–47,147` 配置 UART5 RX/PD2、100000、9 位字长含偶校验、2 停止位。RM-EC 应按图纸和代码核对实板接收路径，接口位置核对 §4、§8 和管脚图。 |
| SPI / 扩展 | `ALL/Core/Src/spi.c`、`.ioc`、原理图及手册 §10–16。SPI1 连接 LCD，ALL 用 SCK PB3/MOSI PD7，手册标 PB4 为扩展 MISO。SPI2 对应 BMI088，SCK PB13/MISO PC2_C/MOSI PC1，CPOL 高、第二边沿、分频 32。SPI6 在 PC12/PA7 输出，PA7 接 WS2812。另有 OCTOSPI2 Flash、LCD、DCMI 摄像头和扩展排针。 |
| I2C / SCCB | 原理图和手册 §14、§18 给出 LCD 的 IIC2 PB10/PB11 与摄像头/扩展 PB8/PB9（SCL/SDA）。ALL 将 PB10/PB11 设为 LCD_BLK/LCD_RES，未在 `main.c` 初始化硬件 I2C。OV5640 用 `User/sccb.c` 的 GPIO 模拟 SCCB，见该例 `User/ov5640.c:sccb_init` 调用。 |
| Ethernet | DS §3.44 和器件头确认片内 MAC。已审 V1.0 原理图、手册接口表及原厂工程入口未提供板级 PHY 或 Ethernet 初始化证据，板级可用性为 NOT VERIFIED。 |
| ADC / DMA | `ALL/Core/Src/adc.c` 的 ADC1 通道 4（PC4）和 19（PA5），16 位、连续采样，DMA1 Stream0、半字对齐、循环模式。`Core/Src/dma.c` 设置 DMA IRQ，`App/key_task.c` 用 `volatile uint16_t adc_val[2]` 接收。DBUS、OV5640 有独立 UART 或 DCMI DMA 用例，配置以各自 `.ioc` 和 MSP 为准。 |
| PWM / TIM | ALL `.ioc` 和 `Core/Src/tim.c` 配置 TIM1 CH1/CH3、TIM2 CH1/CH3、TIM3 CH4、TIM12 CH2。管脚图和说明书 §7 标出外接四路 PWM 和可控 5 V 电源，板内定时器用途按同图复核。 |
| GPIO / SWD | ALL `.ioc`、`Core/Src/gpio.c`、原理图、手册 §9、§19 记录 LCD 控制线、IMU 片选/中断、摄像头复位/待机及可控电源。SWDIO PA13、SWCLK PA14，四针连接器为 3.3 V、GND、SWCLK、SWDIO。原理图另有复位按键和 BOOT0 焊盘。 |
| USB | ALL `.ioc` 的 `USB_OTG_HS` 在 PA11/PA12 使用内部 FS Device 模式，USB CDC 在 `Core/Src/freertos.c` 中调用 `MX_USB_DEVICE_Init`。板级接口见手册 §5。 |

## DMA 路由与缓冲区

`stm32h7xx_hal_dma.h:229,264,268–269,295,311` 给出 DMAMUX1 请求 ID，`stm32h7xx_hal_dma.c` 的 `DMA_CalcDMAMUXChannelBaseAndMask` 对应 Stream 与 DMAMUX 通道。控制器能力来自数据手册，以下为可追溯的示例路径。

| 例程 / 方向 | DMA / Stream / Request | 缓冲区、模式和 IRQ |
| --- | --- | --- |
| ALL ADC1 RX | DMA1 / 0 / `ADC1` 9 | `Core/Src/adc.c:152–165`，循环半字。`App/key_task.c:10,17` 的 `adc_val` 无段或对齐属性，地址 NOT VERIFIED。`Core/Src/dma.c:47` 优先级 5，`stm32h7xx_it.c:175–180` 调 HAL。 |
| DBUS UART5 RX | DMA1 / 1 / `UART5_RX` 65 | `Core/Src/usart.c:165–180`，Normal，`Core/Src/main.c:95` 启动 ReceiveToIdle。缓冲 `User/uart_bsp.c:8` 的 `rx_buff` 地址 NOT VERIFIED。`dma.c:50` 优先级 0。 |
| DBUS USART1 RX | DMA1 / 0 / `USART1_RX` 41 | `usart.c:221–236` 配置 Normal，`main.c:94` 的启动调用被注释，活动路径须对照 IRQ 与实板。`dma.c:47` 优先级 0。 |
| OV5640 DCMI RX、LCD SPI1 TX | DMA1 / 0 / `DCMI_PSSI` 75，DMA2 / 1 / `SPI1_TX` 38 | `Core/Src/dcmi.c:132–150`、`Core/Src/spi.c:119–134`、`User/lcd.c:33`。DCMI 初始 Circular，相机单帧路径可切 Normal，LCD 发送为 Normal。`Core/Src/main.c:86,142–151` 使用 `0x24000000` 图像指针。对应 DMA IRQ 为 0。 |
| OV5640 USART1 TX/RX | DMA1 / 1、3 / `USART1_TX` 42、`USART1_RX` 41 | `Core/Src/usart.c:122–155` 配置 Normal，`dma.c` 优先级 0。缓冲及活动传输为 NOT VERIFIED。 |

## RTOS、Cache 与 DMA 风险

- ALL 的 `task.h` 标注 FreeRTOS 10.3.1。`Core/Inc/FreeRTOSConfig.h` 为 1 kHz tick、抢占、静态与动态分配、15360 字节堆、`configENABLE_MPU=0`。`.uvprojx` 明确选用 `heap_4.c` 和 `RVDS/ARM_CM4F`，入口经 CMSIS-RTOS v1 的 `osKernelStart`。移植 GNU 时按实际 Cortex-M7 内核和修订选择上游端口。
- ALL 的 `.ioc:NVIC.*` 使用 `NVIC_PRIORITYGROUP_4`，FDCAN、DMA、UART、USB 为 5，PendSV/SysTick/TIM23 为 15。TIM23 为 HAL 时基，FreeRTOS 系统调用阈值为 5，见 `Core/Src/stm32h7xx_hal_timebase_tim.c` 和 `FreeRTOSConfig.h`。器件头 `__NVIC_PRIO_BITS=4`，`configPRIO_BITS` 用该宏，`configMAX_SYSCALL_INTERRUPT_PRIORITY=5 << 4 = 0x50`。允许调用 FreeRTOS `FromISR` 的可配置 IRQ 数字优先级须为 5–15。独立例程中优先级 0 的 DMA 不应原样迁入需要这些 API 的任务路径。`Core/Src/freertos.c:138–155` 建立默认任务（Normal/128），以及静态 Key（Realtime/128）、LCD（Normal/256）、IMU（High/1024）、FunTest（BelowNormal/128），静态栈使用对应个数的 `uint32_t` 元素，实际余量为 NOT VERIFIED。
- ALL 的 `.ioc:CORTEX_M7.*` 禁用 I/D-Cache，`MPU_Control=__NULL`，另保留指向 `0x24000000` 的 512 B 区域参数。项目运行入口未发现启用 MPU 或 I/D-Cache 的调用，也未发现针对 ADC 缓冲区的 Cache 维护，`adc_val` 亦未声明专用段或缓存行对齐。MPU 例程在 `Core/Src/main.c` 将 `0x24000000` 起始的 256 KiB Region 0 配为 TEX=1、Cacheable/Bufferable、Non-shareable，允许执行和完整访问 并显式开启 I-Cache，ADC 数组放 `.RAM_D1`；未发现该入口开启 D-Cache。段属性需搭配实际链接布局。
- OV5640 的 `Core/Src/main.c:62–82` 定义起点 `0x24000000` 的 512 KiB MPU Region 0，字段为 TEX=0、Cacheable、Bufferable、Shareable，允许执行和完整访问。`main.c:97` 将 `MPU_Config()` 调用注释，`main.c:102–105` 仍显式启用 I/D-Cache。因此该 512 KiB 区域只是源码中的未调用配置。该例使用绝对地址作相机 DMA 缓冲区，未发现示例业务路径使用按地址的 cache clean/invalidate。该 MPU 区间大于芯片 AXI SRAM 可用范围。未找到对应链接保留区或 map。相机缓冲的运行时属性应按默认内存属性、实际 MPU 状态及控制寄存器核对。`CAN/Core/Src/main.c:75–78` 与 `FDCAN/Core/Src/main.c:75–78` 也开启两种 Cache，示例用途与相机 DMA 不同。

- DS §3.1 和 `Drivers/CMSIS/Include/core_cm7.h:2234–2235` 给出 I/D-Cache 各 32 KiB、缓存行 32 B。CMSIS 的 Cache 例程含 `__DSB` / `__ISB`，项目应用和 BSP 未找到独立的按地址维护或 DMA 所有权屏障。未发现生效且有链接证据的专用 Non-cacheable DMA 区域。现有证据支持 ALL 通过关闭 D-Cache 避开一致性问题，MPU 例通过仅开 I-Cache 运行 ADC DMA，相机例显式开 D-Cache 却未找到完整的一致性协议。相机例的实际 cache 行为为 NOT VERIFIED。

## 调试与风险清单

- 手册 §9 指定 SWD 下载，举例 J-Link 和 ST-Link。`ALL/MDK-ARM/CtrBoard-H7_ALL.uvoptx:143–148` 引用 1 MiB 的 Keil Flash 算法，`.uvprojx:135` 启用调试前下载。工程调试器会话配置和探头标识仅作证据。CMSIS-DAP/OpenOCD 的板级目标识别、复位方式与烧录回读为 NOT VERIFIED。
- 将 DMA 缓冲错链到 DTCM 会让 DMA1/2 无法访问。把相机定址当作正式内存保留可能与链接器分配重叠。把单例的 DMA IRQ 0 直接接入 RTOS 可能违反系统调用优先级约束。将 CAN FD 时序、MCO 来源或 PCB 修订跨例程套用都需重新核对。

## RMEC 接入与待核对项

板级原理图、管脚图、DS13313、ALL 的 `.ioc` 和单外设 `.ioc` 可以交叉作为平台参数的直接依据。按许可从 ST 的 STM32CubeH7 获取 GNU 启动和目标器件支持，以当前工程的板级时钟、向量表和内存范围核对，先链接并调试最小固件。ARMCC 汇编、旧 FreeRTOS 端口、示例内存布局、外设业务任务和预编译文件需要独立审查。还需确认实板 PCB 修订及丝印、启动/升级区和 Option Bytes，并用实板 SWD、时钟和 Cache/DMA 测试验证。达妙自有材料的复用及完整镜像权限见 [许可审查](reference_licenses.md)。

## Source Evidence

- 手册 §2、V1.0 原理图 U14、`ALL/CtrBoard-H7_ALL.ioc:96,125–126`、`ALL/MDK-ARM/CtrBoard-H7_ALL.uvprojx:13–21,340` 和 `stm32h723xx.h:214–220` 支持芯片身份和内核特性。
- `ALL/Core/Src/main.c:200–328`、`.ioc:22–31,197–225,454–534`、`stm32h7xx_hal_rcc.c` 与外设 MSP 记录时钟与初始化。`ALL/Core/Src/stm32h7xx_it.c` 是 IRQ 分派入口。
- `MPU/Core/Src/main.c:59–124`、`OV5640/Core/Src/main.c:66–151`、DS13313 Rev 4 §3.3.2 和图 3 分别支撑示例策略、绝对地址与器件总线路径。
