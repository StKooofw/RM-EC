# RoboMaster 开发板 C 官方参考工程分析

基线为 `RoboMaster/Development-Board-C-Examples` 的 `master`，提交 `59d12b1adcd321dbf1f9e9166aef5eb95ab657bf`。下文路径相对于 `reference/board_c/`。配置以 `20.standard_robot/` 为综合对照，`0.new_cubemx_program/` 用于核对最小入口。**已验证**指固定快照中的源码、工程配置或手册能直接证明。**推导**指由配置计算。**NOT VERIFIED** 指缺少构建或实板证据。

## 芯片、工程和启动

| 项目 | 结论与依据 |
| --- | --- |
| 芯片 | STM32F407IG 系列，Keil 目标 `STM32F407IGHx`，CubeMX 标注 UFBGA176。证据为 `20.standard_robot/MDK-ARM/standard_robot.uvprojx` 的 `Device`、`Define=STM32F407xx`，`standard_robot.ioc` 的 `Mcu.Name`、`Mcu.Package`，教程 PDF §0.4.2 的 CubeMX 芯片选择和 `Drivers/CMSIS/Device/ST/STM32F4xx/Include/stm32f407xx.h`。工程中的 `x` 为订货后缀通配，实际芯片最后一位需丝印或 BOM 确认。 |
| CPU / 存储 | Cortex-M4 带 FPU。内部 Flash 1 MiB，`0x08000000–0x080FFFFF`。192 KiB SRAM 分为 `0x20000000` 的 128 KiB 与 `0x10000000` 的 64 KiB CCM。证据为 Keil `Cpu` 的 `IROM/IRAM/IRAM2` 和教程 §10.3.1。 |
| 工程入口 | 最小工程 `0.new_cubemx_program/zero_program.ioc`、`MDK-ARM/zero_program.uvprojx` 和 `Src/main.c`。综合工程 `20.standard_robot/standard_robot.ioc`、`MDK-ARM/standard_robot.uvprojx` 和 `Src/main.c`。25 个 `.ioc`，主要由编号例程组成，每份有独立的 `Inc`、`Src`、`Drivers`、`MDK-ARM`，部分有 `Middlewares` 和业务代码。`readme.md` 列出 LED、定时器、按键、ADC、UART、DMA、Flash、传感器、CAN、USB/RTOS 等内容。 |
| 编译器与构建 | `.ioc` 的 `ProjectManager.TargetToolchain` 为 MDK-ARM V5，两个 `.uvprojx` 的 `pCCUsed` 为 ARMCC 5.06 update 6 build 750。通过 µVision 打开 `.uvprojx` 选目标并 Build。生成后的源码已入库，常规构建读取 `.uvprojx`，CubeMX 用于再生成。根 `readme.md` 列历史 CubeMX 5.2.1、DFP 2.13.0 与 FW_F4 V1.21.1。两个 `.ioc` 的 `MxCube.Version=5.2.1`，固件包字段标为 FW_F4 V1.24.1，最小和综合 `.uvprojx` 的 `PackID` 分别为 2.13.0 和 2.10.0。 |
| 启动和 SystemInit | `20.standard_robot/MDK-ARM/startup_stm32f407xx.s` 声明初始栈、向量表，`Reset_Handler` 调用 `SystemInit` 并进入 ARMCC `__main`。`Src/system_stm32f4xx.c:SystemInit` 条件启用 FPU、复位 RCC 并设置 `VTOR`，此例默认 Flash、偏移 0。`Src/main.c:SystemClock_Config` 设置应用时钟。 |
| 链接 | `standard_robot.uvprojx` 的 `umfTarg=1`，`ScatterFile` 为空，内存配置在 `TargetArmAds`。当前树未找到 `.sct`、GNU `.ld` 或链接 map。内存范围可作核对，实际段放置须由目标构建验证。 |
| 依赖版本 | `Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal.c` 的宏为 HAL 1.7.6。`Drivers/CMSIS/Include/cmsis_version.h` 为 CMSIS-Core(M) 5.1，`Drivers/CMSIS/Device/ST/STM32F4xx/Include/stm32f4xx.h` 的 Device 版本为 2.6.3。 |

## 时钟与外设

综合工程 `standard_robot.ioc` 的 `RCC.*`、`Inc/stm32f4xx_hal_conf.h:HSE_VALUE` 与 `Src/main.c:SystemClock_Config` 给出 HSE 12 MHz、PLL M/N/P/Q = 6/168/2/7，SYSCLK/HCLK 168 MHz，APB1 42 MHz，APB2 84 MHz，PLLQ 48 MHz，Flash latency 5，电压档 Scale 1。Keil `Cpu` 的 `CLOCK(25000000)` 以及 `system_stm32f4xx.c` 的条件后备定义均为 25 MHz，导入时应检查各编译单元实际取得的 HSE 宏和 `SystemCoreClock`。最小工程 `zero_program` 配置 PLLQ=4、84 MHz，USB 入口需取综合工程经过核对的 48 MHz 配置。

下表中的 `Src` 和 `.ioc` 均指 `20.standard_robot/`，每项参数代表参考例程的配置。

| 项目 | 配置与位置 |
| --- | --- |
| CAN | CAN1 PD0/PD1、CAN2 PB5/PB6，经典 bxCAN、Normal。`Src/can.c:MX_CAN1_Init/MX_CAN2_Init` 和 `.ioc` 的 CAN 配置给出 APB1 42 MHz、预分频 3、BS1=10、BS2=3、SJW=1，计算速率 1 Mbit/s。RX0 中断优先级 6。 |
| UART | `Src/usart.c` 和 `.ioc` 给出 USART1 PA9/PB7、USART3 PC10/PC11、USART6 PG14/PG9（TX/RX）。USART1/6 为 115200、8N1。USART3 为 100000、8 位字长含偶校验、1 停止位，属于对应接收机例程配置。 |
| SPI | `.ioc`、`Src/spi.c`。SPI1 PB3/PB4/PA7，SPI2 PB13/PB14/PB15（SCK/MISO/MOSI）。综合示例均为主机、CPOL 高、第二边沿、分频 256。SPI1 关联板载 BMI088，片选 PA4/PB0。 |
| DMA | `.ioc` 的 `Dma.*`、`Src/dma.c` 与各 MSP 初始化。SPI1 RX/TX 为 DMA2 Stream2/3，I2C2 TX 为 DMA1 Stream7，USART3 RX 为 DMA1 Stream1，USART6 RX/TX 为 DMA2 Stream1/6，USART1 TX 为 DMA2 Stream7。生成初始化配置使用 Normal，移植前还应检查例程是否在运行时重配 DMA。 |
| I2C | `Src/i2c.c:MX_I2C1/2/3_Init` 和 `.ioc`。三个实例均为 400 kHz。I2C1 PB8/PB9，I2C2 PF1/PF0，I2C3 PA8/PC9（SCL/SDA）。IST8310 的单独用例见 `11.ist8310/`。 |
| ADC | `.ioc` 与 `Src/adc.c`。ADC1 读内部温度，ADC3 通道 8 对应 `PF10/ADC_BAT`。电压采样另见 `7.ADC_24V_power/`，工程量换算需核对实际分压与 VDDA。 |
| PWM / TIM | `.ioc` 与 `Src/tim.c`。综合例程配置 TIM1 CH1–4、TIM8 CH1–2、TIM3 CH3、TIM4 CH3、TIM5 CH1–3 及 TIM10 CH1，按 GPIO 复用表和手册区分外部 PWM 与板内用途。独立参考为 `4.PWM_light/`、`5.servo_motor/` 和 `14.PWM_SNAIL/`。 |
| GPIO / SWD | `.ioc` 和 `Src/gpio.c`。PA0 为 KEY，PH10/11/12 为 RGB LED，PC4/5 为 IMU 中断，SWDIO/SWCLK 为 PA13/PA14。接口类别及方向可查 `RoboMaster开发板C型嵌入式软件教程文档.pdf` 的板卡简介和外设章节。 |
| USB | `.ioc` 的 `USB_OTG_FS` 和 `USB_DEVICE` 为 Device/CDC FS，PA11/PA12 对应 D−/D+，初始化参考 `Src/usb_device.c`、`Src/usbd_conf.c`。 |
| 中断 / RTOS | `.ioc` 使用 `NVIC_PRIORITYGROUP_4`，DMA、USB 和多数 EXTI 为 5，CAN RX0 和 EXTI0 为 6，USART3 为 4，USART6 为 5，PendSV/SysTick 为 15。`Inc/FreeRTOSConfig.h` 的系统调用优先级阈值为 5，USART3 优先级 4 的 ISR 若使用 RTOS API 必须另行审查。`15.freeRTOS_LED/` 和 `20.standard_robot/` 具备 FreeRTOS，后者 `task.h` 标注 V10.0.1，`.uvprojx` 选 RVDS ARM_CM4F、`heap_4.c`，配置为 1 kHz tick 和 24 KiB 堆。 |

## 启动后的时钟与 DMA

- `Src/system_stm32f4xx.c:136` 将 `SystemCoreClock` 初值设为 16 MHz。`Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_rcc.c:693` 在切钟后按系统时钟和 AHB 分频更新它。工程启用 `USE_HAL_DRIVER`，`stm32f4xx.h` 的条件包含把项目 HAL 配置引入，预期 HSE 使用 12 MHz。168 MHz 是静态推导，实板读数为 NOT VERIFIED。
- `Inc/stm32f4xx_hal_conf.h:150–152` 的指令、数据 Cache 开关面向 Flash 接口，由 `stm32f4xx_hal.c:HAL_Init` 操作。与 H7 Cortex-M7 的 SRAM 数据缓存一致性问题对应的是不同硬件。

| 传输 | DMA / Stream / Channel | 初始化来源与运行路径 |
| --- | --- | --- |
| SPI1 RX / TX | DMA2 / 2、3 / 3 | `Src/spi.c:112–140`，两个方向均 Normal。`bsp/boards/bsp_spi.c` 写入运行时缓冲地址和传输长度。 |
| I2C2 TX | DMA1 / 7 / 7 | `Src/i2c.c:139–155`，Normal。`bsp/boards/bsp_i2c.c` 单独维护发送序列。 |
| USART3 RX | DMA1 / 1 / 4 | `Src/usart.c:170–182` 为 Normal 初始值。`bsp/boards/bsp_rc.c:20–42` 装载 M0AR/M1AR、启用 DBM，接收路径使用双缓冲。 |
| USART6 RX / TX | DMA2 / 1、6 / 5 | `Src/usart.c:216–248` 为 Normal 初始值。上层行为以实际消费者为准。 |
| USART1 TX | DMA2 / 7 / 4 | `Src/usart.c:127–139` 为 Normal。 |

`Src/dma.c:44–64` 将所列 DMA IRQ 设为 5。实际 DMA 缓冲地址和是否落入 DMA 可达 SRAM 需用 GNU map 和地址读数核验。`Inc/FreeRTOSConfig.h:105–125` 使用 4 个 NVIC 优先级位，阈值 `5 << 4 = 0x50`。`application/INS_task.c:547` 有通知任务的 `FromISR` 路径，移植需连同 EXTI 路由检查。`Src/freertos.c:147–185` 可追溯各任务及栈；USB 初始化在任务路径中调用。

## 调试与板载器件

- 教程 PDF §0.4.3–0.4.4 展示 µVision 生成 HEX、选择下载器、Flash Download 和进入调试。`standard_robot.uvprojx:135` 设置调试前下载，官方 SWD 接口见教程板卡简介和 `.ioc` PA13/PA14。本阶段未烧录。CMSIS-DAP 的 SWD 识别、复位方式和下载结果为 NOT VERIFIED。教程 §0.3 同时列出 BOOT 和 micro USB 接口，RM-EC 的 USB DFU 下载路径尚无验证。
- `Src/main.c:121–143` 是综合初始化顺序。LED 与按键见 `Src/gpio.c`。BMI088 片选和 SPI1 见 `13.spi_bmi088/` 与综合 `bsp/boards/`。IST8310 的 DRDY/RESET 与 I2C 对照 `11.ist8310/`，蜂鸣器 PD14/TIM4 CH3 见 `5.buzzer/` 和综合 `.ioc`。OLED 例程见 `12.oled/`，实际板卡是否装配以实物为准。
- 本快照的 GNU 独立构建状态为 **NOT VERIFIED**。25 个工程入口是 MDK，ARMCC 启动汇编使用 `AREA`、`DCD`、`PROC` 与 `__main`，需另取同器件 GNU 启动、明确链接段和检查 HAL、RTOS port 以及数学库 ABI 后再验证。

## RMEC 接入边界

用最小例程和综合 `.ioc` 核对芯片、时钟、SWD、Flash/RAM，以及与实板版本一致的板级引脚。先用有来源的 STM32CubeF4 GNU 启动和链接配置做最小工程，再按单外设例程核验资源。ARMCC 汇编、旧二进制数学库、课程应用、硬编码参数存储区与任务组合需要独立评估。尚需确认团队实际 PCB 版本、完整订货后缀、对应版本原理图或正式连接器资料、启动区策略和实板时钟/SWD 证据。上游软件按 GPL-3.0-or-later 声明，第三方文件单独核对。[许可审查](reference_licenses.md)

## Source Evidence

- `0.new_cubemx_program/zero_program.ioc:9–10`、`20.standard_robot/MDK-ARM/standard_robot.uvprojx:13–21` 和教程 PDF §0.4.2 固定工程目标与封装。精确订货后缀及实物修订均为 NOT VERIFIED。
- `20.standard_robot/standard_robot.ioc` 的 `RCC.*`、`Dma.*`、`NVIC.*`、`*.Signal` 记录生成输入。`20.standard_robot/Src/` 的 init、MSP 和 IRQ，以及 `bsp/boards/` 的运行时重配决定此快照的实际代码路径。
- `20.standard_robot/MDK-ARM/startup_stm32f407xx.s:183–191`、`Src/system_stm32f4xx.c:166–200` 和 `.uvprojx:363–373` 是 GNU 迁移时对照启动与链接的依据。
