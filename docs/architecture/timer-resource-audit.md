# 定时器资源审计

Phase 10.0。本页区分芯片能力、板级连线及当前项目所有者。`待确认` 表示未建立可分配的板级证据。参考程序中的初始化属于官方例程，项目所有者以当前 RM-EC 代码为准。完整证据路径见 `out/phase100/timer-resource-matrix.json`。

- DM-MC02 快照 `0ad8a919495c6da38f36b9352ca1118e490ef4c2`。芯片能力来自 DS13313 Rev 4 表 4、§3.31、封装 AF 表，以及同系列 CMSIS `stm32h723xx.h` 的 `IS_TIM_*`。 [官方示例 TIM](../../reference/dmmc02/例程/CtrBoard-H7_ALL/Core/Src/tim.c) · [数据手册](../../reference/dmmc02/说明书/数据手册/stm32h723vg.pdf) · [V1.0 原理图 PDF 第 2 页](../../reference/dmmc02/2D图纸/原理图/CtrBoard-H7_V1.0-240124.pdf)
- Board C 快照 `59d12b1adcd321dbf1f9e9166aef5eb95ab657bf`。芯片能力来自官方例程附带 CMSIS；板级映射来自教程与示例。**历史状态（Phase 10.0 审计时）**曾记录 F407 只有预设、没有可运行固件。当前 RM-EC 已接入可运行的 Board C 固件，资源矩阵以下列出当前所有权。 [官方 TIM 配置](../../reference/board_c/20.standard_robot/Src/tim.c) · [C 板教程](../../reference/board_c/RoboMaster开发板C型嵌入式软件教程文档.pdf)

## 时钟与系统所有权

在 `develop` 基线 `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71` 上，Board C RTOS 的 TIM7 由 HAL Tick 持有。UART V1 检查 TIM7 中断和计数器开启后读取 HAL 毫秒值。RGB PWM 独占 TIM5 计数器，三路共享 PSC/ARR，按通道释放。H723 UART V1 独占 TIM5，在 APB1 `/1` 下用 1 MHz 计数器轮询，释放时关闭门控。H723 TIM12 PWM 按板载蜂鸣器配置独占，HAL TIM23 按启动时基配置，RTOS SysTick 由 FreeRTOS 管理。一个共享申请与释放合同会把借读系统时基、独占轮询和通道共享混在一起。后续以同一计数器上的两个实际消费者为验证条件，分别证明重配、停用及中断时序对另一方安全。

H723 常规定时器从所属 APB 定时器内核取时钟，读取 D2 APB1/APB2 分频与 `TIMPRE`。`TIMPRE=0` 时，APB `/1` 或 `/2` 取 HCLK，余下取 `2 × PCLKx`。`TIMPRE=1` 时，APB `/1`、`/2` 或 `/4` 取 HCLK，余下取 `4 × PCLKx`。TIM23/24 属 APB1 timer kernel，门控在 APB1H。LPTIM 的独立内核 mux 可选相应 PCLK、PLL2/3、LSE、LSI、`per_ck`，LPTIM3–5 共用选择。RM-EC 当前设计以 HSI/div1 及复位分频运行，名义 HSI 为 64 MHz，候选需读实际 RCC 并验证模型。官方 ALL 480 MHz 是另一套时钟配置，HSE 24 MHz、HCLK 240 MHz、PCLK1/2 120 MHz，定时器为 240 MHz。 [RM-EC 启动](../../platform/stm32h7/firmware/dmmc02_platform.c) · [TIM23 频率算法](../../platform/stm32h7/firmware/rtos/dmmc02_hal_timebase_tim23.c)

F407 参考使用 HSE 12 MHz、HCLK 168 MHz，APB1 `/4` 至 42 MHz、APB2 `/2` 至 84 MHz，timer kernel 分别 84/168 MHz。该参考下 APB `/1` 时 timer=PCLK，否则 `2 × PCLK`，应按目标器件和配置确认。 [Board C PWM CubeMX](../../reference/board_c/4.PWM_light/pwm_light.ioc)

DM-MC02 RTOS 链接 TIM23 HAL 时基，计数 1 MHz，`ARR=999`，IRQ 调 `HAL_IncTick`。FreeRTOS 1 kHz SysTick 由端口绑定并配置。裸机由 SysTick 调 HAL，TIM23 保留以避免配置间冲突。System Core 的 `now_ms` 来自 `HAL_GetTick`，RTOS delay 用 `vTaskDelay`，裸机用 `HAL_Delay`。UART V1 初始化重置 TIM5 并占用到释放，配置开关关闭时也应保留以兼容。生产监控依赖调度器或 HAL 时基，未检出 RTC/LPTIM 或额外通用 Timer 所有者。PWM 限于自己实例的门控、计数器和 AF；不修改时钟树、NVIC 分组、共享中断、系统 Tick。 [RTOS 链接](../../platform/stm32h7/firmware/rtos/integration.cmake) · [RTOS Tick](../../platform/stm32h7/firmware/rtos/FreeRTOSConfig.h) · [UART TIM5](../../platform/stm32h7/firmware/stm32h7_uart.c) · [System Core 延时适配](../../platform/stm32h7/firmware/dmmc02_context.c)

## DM-MC02 资源矩阵

| 实例 | 类型／位宽 | 内核时钟 | 通道／互补／Break・死区 | DMA・触发 | 当前 RM-EC 所有者 | 板级引脚或用途 | 冲突 | 结论 | 证据 |
|---|---|---|---|---|---|---|---|---|---|
| TIM1 | Advanced 16-bit | D2 APB2 timer kernel | 4 CC/PWM 通道，CMSIS 另列内部 CH5/6 比较；可上/下数及中心对齐 / CH1–3 N / 有，细分功能依实例 | UDE DMA，TRGO，从模式 | 所审 RM-EC 路径未见所有者 | P11 信号3 PE9 AF1 CH1、信号4 PE13 AF1 CH3 | 外接负载与板版待核，计数器及 MOE 共享 | 外接口候选（负载待确认） | stm32h723xx.h 基址与 IS_TIM_*、stm32h723vg.pdf DS13313 Rev 4 表 4、§3.31、AF 表、CtrBoard-H7_V1.0-240124.pdf PDF p.2、tim.c:286–370 |
| TIM2 | General Purpose 32-bit | D2 APB1 timer kernel | 4 CC/PWM 通道；可上/下数及中心对齐 / 无 / 无 | UDE DMA，TRGO，从模式 | 所审 RM-EC 路径未见所有者 | P11 信号1 PA0 AF1 CH1、信号2 PA2 AF1 CH3 | 外接负载与板版待核，PSC/ARR 共享 | 外接口候选（负载待确认） | stm32h723xx.h 基址与 IS_TIM_*、stm32h723vg.pdf DS13313 Rev 4 表 4、§3.31、AF 表、CtrBoard-H7_V1.0-240124.pdf PDF p.2、tim.c:286–370 |
| TIM3 | General Purpose 16-bit | D2 APB1 timer kernel | 4 CC/PWM 通道；可上/下数及中心对齐 / 无 / 无 | UDE DMA，TRGO，从模式 | 所审 RM-EC 路径未见所有者 | PB1 AF2 CH4 → Q9 IMU 加热 | 板载加热，保留给热控 | 板载专用保留 | stm32h723xx.h 基址与 IS_TIM_*、stm32h723vg.pdf DS13313 Rev 4 表 4、§3.31、AF 表、CtrBoard-H7_V1.0-240124.pdf PDF p.2、tim.c:286–370 |
| TIM4 | General Purpose 16-bit | D2 APB1 timer kernel | 4 CC/PWM 通道；可上/下数及中心对齐 / 无 / 无 | UDE DMA，TRGO，从模式 | 所审 RM-EC 路径未见所有者 | UNKNOWN：可用板级引脚未核定 | 未核定板级路由及复用冲突 | 待确认 | stm32h723xx.h 基址与 IS_TIM_*、stm32h723vg.pdf DS13313 Rev 4 表 4、§3.31、AF 表 |
| TIM5 | General Purpose 32-bit | D2 APB1 timer kernel | 4 CC/PWM 通道；可上/下数及中心对齐 / 无 / 无 | UDE DMA，TRGO，从模式 | UART V1 1 MHz 私有时间源（UART 启用期间） | UNKNOWN：可用板级引脚未核定 | USART1 初始化重置 TIM5，计数和刻度不能重配 | 已占用／保留 | stm32h723xx.h 基址与 IS_TIM_*、stm32h723vg.pdf DS13313 Rev 4 表 4、§3.31、AF 表、stm32h7_uart.c:43–113 |
| TIM6 | Basic 16-bit | D2 APB1 timer kernel | 0，仅基本时基/触发 / 无 / 无 | UDE DMA，TRGO，无从模式 | 所审 RM-EC 路径未见所有者 | 不适用 | 未核定板级路由及复用冲突 | 无 PWM 输出 | stm32h723xx.h 基址与 IS_TIM_*、stm32h723vg.pdf DS13313 Rev 4 表 4、§3.31、AF 表 |
| TIM7 | Basic 16-bit | D2 APB1 timer kernel | 0，仅基本时基/触发 / 无 / 无 | UDE DMA，TRGO，无从模式 | 所审 RM-EC 路径未见所有者 | 不适用 | 未核定板级路由及复用冲突 | 无 PWM 输出 | stm32h723xx.h 基址与 IS_TIM_*、stm32h723vg.pdf DS13313 Rev 4 表 4、§3.31、AF 表 |
| TIM8 | Advanced 16-bit | D2 APB2 timer kernel | 4 CC/PWM 通道，CMSIS 另列内部 CH5/6 比较；可上/下数及中心对齐 / CH1–3 N / 有，细分功能依实例 | UDE DMA，TRGO，从模式 | 所审 RM-EC 路径未见所有者 | UNKNOWN：可用板级引脚未核定 | 未核定板级路由及复用冲突 | 待确认 | stm32h723xx.h 基址与 IS_TIM_*、stm32h723vg.pdf DS13313 Rev 4 表 4、§3.31、AF 表 |
| TIM12 | General Purpose 16-bit | D2 APB1 timer kernel | 2 CC/PWM 通道 / 无 / 无 | 无 UDE DMA，TRGO，从模式 | `dmmc02_buzzer_pwm` 独占 TIM12 | PB15 AF2 CH2 → Q2 / BUZZER1 | 与 TIM8 共享 IRQ 向量，V1 采用无 IRQ 的输出 | ACCEPTED，停用和反初始化数字低电平 PASS | DS13313 Rev 4 表 4／AF 表、V1.0 原理图第 2 页、BUZZER `tim.c:43–109`、Phase 10.1 板端样本 |
| TIM13 | General Purpose 16-bit | D2 APB1 timer kernel | 1 CC/PWM 通道 / 无 / 无 | 无 UDE DMA，无 TRGO，无从模式 | 所审 RM-EC 路径未见所有者 | UNKNOWN：可用板级引脚未核定 | 未核定板级路由及复用冲突；与 TIM8 共享 IRQ 向量 | 待确认 | stm32h723xx.h 基址与 IS_TIM_*、stm32h723vg.pdf DS13313 Rev 4 表 4、§3.31、AF 表、stm32h723xx.h TIM8_BRK_TIM12_IRQn／UP_TIM13_IRQn／TRG_COM_TIM14_IRQn |
| TIM14 | General Purpose 16-bit | D2 APB1 timer kernel | 1 CC/PWM 通道 / 无 / 无 | 无 UDE DMA，无 TRGO，无从模式 | 所审 RM-EC 路径未见所有者 | UNKNOWN：可用板级引脚未核定 | 未核定板级路由及复用冲突；与 TIM8 共享 IRQ 向量 | 待确认 | stm32h723xx.h 基址与 IS_TIM_*、stm32h723vg.pdf DS13313 Rev 4 表 4、§3.31、AF 表、stm32h723xx.h TIM8_BRK_TIM12_IRQn／UP_TIM13_IRQn／TRG_COM_TIM14_IRQn |
| TIM15 | General Purpose 16-bit | D2 APB2 timer kernel | 2 CC/PWM 通道 / CH1N / 有，细分功能依实例 | UDE DMA，TRGO，从模式 | 所审 RM-EC 路径未见所有者 | UNKNOWN：可用板级引脚未核定 | 未核定板级路由及复用冲突 | 待确认 | stm32h723xx.h 基址与 IS_TIM_*、stm32h723vg.pdf DS13313 Rev 4 表 4、§3.31、AF 表 |
| TIM16 | General Purpose 16-bit | D2 APB2 timer kernel | 1 CC/PWM 通道 / CH1N / 有，细分功能依实例 | UDE DMA，无 TRGO，无从模式 | 所审 RM-EC 路径未见所有者 | UNKNOWN：可用板级引脚未核定 | 未核定板级路由及复用冲突 | 待确认 | stm32h723xx.h 基址与 IS_TIM_*、stm32h723vg.pdf DS13313 Rev 4 表 4、§3.31、AF 表 |
| TIM17 | General Purpose 16-bit | D2 APB2 timer kernel | 1 CC/PWM 通道 / CH1N / 有，细分功能依实例 | UDE DMA，无 TRGO，无从模式 | 所审 RM-EC 路径未见所有者 | UNKNOWN：可用板级引脚未核定 | 未核定板级路由及复用冲突 | 待确认 | stm32h723xx.h 基址与 IS_TIM_*、stm32h723vg.pdf DS13313 Rev 4 表 4、§3.31、AF 表 |
| TIM23 | General Purpose 32-bit | D2 APB1 timer kernel（APB1H 门控） | 4 CC/PWM 通道；可上/下数及中心对齐 / 无 / 无 | UDE DMA，TRGO，从模式 | RTOS HAL Tick 1 kHz；裸机不编入该实现 | UNKNOWN：可用板级引脚未核定 | HAL / System Core 毫秒及 SPI 时限 | 已占用／保留 | stm32h723xx.h 基址与 IS_TIM_*、stm32h723vg.pdf DS13313 Rev 4 表 4、§3.31、AF 表、dmmc02_hal_timebase_tim23.c:10–68 |
| TIM24 | General Purpose 32-bit | D2 APB1 timer kernel（APB1H 门控） | 4 CC/PWM 通道；可上/下数及中心对齐 / 无 / 无 | UDE DMA，TRGO，从模式 | 所审 RM-EC 路径未见所有者 | UNKNOWN：可用板级引脚未核定 | 未核定板级路由及复用冲突 | 待确认 | stm32h723xx.h 基址与 IS_TIM_*、stm32h723vg.pdf DS13313 Rev 4 表 4、§3.31、AF 表 |
| LPTIM1 | Low Power 16-bit | D2 PCLK1 或 LPTIM1SEL 独立内核选择 | 1 OUT/比较波形，0 常规定时器 CC 通道 / 无 / 无 | LPTIM 自有外部输入、触发，DS13313 表 4 无 DMA 请求 | 所审 RM-EC 路径未见所有者 | UNKNOWN：可用板级引脚未核定 | 未核定板级路由及复用冲突 | 待确认 | stm32h723xx.h 基址与 IS_TIM_*、stm32h723vg.pdf DS13313 Rev 4 表 4、§3.31、AF 表、stm32h7xx_hal_rcc_ex.h:1239–1360 |
| LPTIM2 | Low Power 16-bit | D3 PCLK4 或 LPTIM2SEL 独立内核选择 | 1 OUT/比较波形，0 常规定时器 CC 通道 / 无 / 无 | LPTIM 自有外部输入、触发，DS13313 表 4 无 DMA 请求 | 所审 RM-EC 路径未见所有者 | UNKNOWN：可用板级引脚未核定 | 未核定板级路由及复用冲突 | 待确认 | stm32h723xx.h 基址与 IS_TIM_*、stm32h723vg.pdf DS13313 Rev 4 表 4、§3.31、AF 表、stm32h7xx_hal_rcc_ex.h:1239–1360 |
| LPTIM3 | Low Power 16-bit | D3 PCLK4 或共享 LPTIM345SEL 内核选择 | 1 OUT/比较波形，0 常规定时器 CC 通道 / 无 / 无 | LPTIM 自有外部输入、触发，DS13313 表 4 无 DMA 请求 | 所审 RM-EC 路径未见所有者 | UNKNOWN：可用板级引脚未核定 | 未核定板级路由及复用冲突 | 待确认 | stm32h723xx.h 基址与 IS_TIM_*、stm32h723vg.pdf DS13313 Rev 4 表 4、§3.31、AF 表、stm32h7xx_hal_rcc_ex.h:1239–1360 |
| LPTIM4 | Low Power 16-bit | D3 PCLK4 或共享 LPTIM345SEL 内核选择 | 1 OUT/比较波形，0 常规定时器 CC 通道 / 无 / 无 | LPTIM 自有外部输入、触发，DS13313 表 4 无 DMA 请求 | 所审 RM-EC 路径未见所有者 | UNKNOWN：可用板级引脚未核定 | 未核定板级路由及复用冲突 | 待确认 | stm32h723xx.h 基址与 IS_TIM_*、stm32h723vg.pdf DS13313 Rev 4 表 4、§3.31、AF 表、stm32h7xx_hal_rcc_ex.h:1239–1360 |
| LPTIM5 | Low Power 16-bit | D3 PCLK4 或共享 LPTIM345SEL 内核选择 | 1 OUT/比较波形，0 常规定时器 CC 通道 / 无 / 无 | LPTIM 自有外部输入、触发，DS13313 表 4 无 DMA 请求 | 所审 RM-EC 路径未见所有者 | UNKNOWN：可用板级引脚未核定 | 未核定板级路由及复用冲突 | 待确认 | stm32h723xx.h 基址与 IS_TIM_*、stm32h723vg.pdf DS13313 Rev 4 表 4、§3.31、AF 表、stm32h7xx_hal_rcc_ex.h:1239–1360 |
| SysTick | Cortex 系统计数器 24-bit | FreeRTOS 用核心时钟；裸机 HAL 配置 | 无 V1 PWM 通道 / 无 / 不适用 | 无 PWM DMA | RTOS FreeRTOS Tick / 裸机 HAL Tick | 不适用 | 时基专用 | 已占用／保留 | FreeRTOSConfig.h:8–9,56、dmmc02_platform.c:18–23 |
| RTC | 备份域日历/唤醒 | RCC RTCSEL，LSE/LSI/HSE 分频依芯片 | 无 V1 PWM 通道 / 无 / 不适用 | 无 PWM DMA | 所审 RM-EC 路径未见所有者 | 不适用 | 备份域与低功耗，普通 PWM 不分配 | 待确认 | stm32h723xx.h RTC_BASE、RCC_BDCR_RTCSEL |
| DWT CYCCNT | Cortex 调试周期计数 | 核心时钟及调试启用 | 无 V1 PWM 通道 / 无 / 不适用 | 无 PWM DMA | 未见生产时基所有者 | 不适用 | 调试、休眠与核心时钟相关 | 审计/测量用途待确认 | stm32h723xx.h 配套 CMSIS Cortex 核心头、dmmc02_platform.c:8–11 |
| IWDG / WWDG | 看门狗 | IWDG LSI；WWDG APB 时钟 | 无 V1 PWM 通道 / 无 / 不适用 | 无 PWM DMA | 未见生产计时使用 | 不适用 | 安全监测专用 | 保留 | WWDG 和 RCC 定义 |

本次枚举范围内不存在的实例为 `TIM9`、`TIM10`、`TIM11`、`HRTIM`。表中 DMA 标记指 UDE 能力，CC/DMA Burst、DMAMUX 和具体触发路由须按后续所用事件核查。

## Board C 资源矩阵

| 实例 | 类型／位宽 | 内核时钟 | 通道／互补／Break・死区 | DMA・触发 | 当前 RM-EC 所有者 | 板级引脚或用途 | 冲突 | 结论 | 证据 |
|---|---|---|---|---|---|---|---|---|---|
| TIM1 | Advanced 16-bit | APB2 timer kernel | 4 CC/PWM 通道；可上/下数及中心对齐 / CH1–3 N / 有，细分功能依实例 | UDE DMA，TRGO，从模式 | RM-EC Board C 固件未接入 | PE9/PE11/PE13/PE14 AF1 CH1–4，官方舵机输出 | 外接负载，且 IRQ 与 TIM9/10/11 分组共享 | 官方候选（RM-EC 待移植） | stm32f407xx.h 基址与 IS_TIM_*、tim.c:410–567、RoboMaster开发板C型嵌入式软件教程文档.pdf §4–5 |
| TIM2 | General Purpose 32-bit | APB1 timer kernel | 4 CC/PWM 通道；可上/下数及中心对齐 / 无 / 无 | UDE DMA，TRGO，从模式 | RM-EC Board C 固件未接入 | UNKNOWN：可用板级引脚未核定 | 未核定板级路由及复用冲突 | 待确认 | stm32f407xx.h 基址与 IS_TIM_* |
| TIM3 | General Purpose 16-bit | APB1 timer kernel | 4 CC/PWM 通道；可上/下数及中心对齐 / 无 / 无 | UDE DMA，TRGO，从模式 | RM-EC Board C 固件未接入 | PC8 AF2 CH3，综合例程 | 与舵机示例 PC8/AF3 复用互斥 | 官方候选（RM-EC 待移植） | stm32f407xx.h 基址与 IS_TIM_*、tim.c:410–567、RoboMaster开发板C型嵌入式软件教程文档.pdf §4–5 |
| TIM4 | General Purpose 16-bit | APB1 timer kernel | 4 CC/PWM 通道；可上/下数及中心对齐 / 无 / 无 | UDE DMA，TRGO，从模式 | RM-EC Board C 固件未接入 | PD14 AF2 CH3，蜂鸣器 | 板载负载 | 官方候选（RM-EC 待移植） | stm32f407xx.h 基址与 IS_TIM_*、tim.c:410–567、RoboMaster开发板C型嵌入式软件教程文档.pdf §4–5 |
| TIM5 | General Purpose 32-bit | APB1 timer kernel | 4 CC/PWM 通道；可上/下数及中心对齐 / 无 / 无 | UDE DMA，TRGO，从模式 | Board C PWM V1，独立 RGB 诊断入口与 Sensor 诊断共用 | PH10/11/12 AF2 CH1/2/3，RGB | RGB 三路共享 PSC/ARR，GPIO 与 AF 互斥 | 已由 RM-EC 绑定；波形待实测 | `platform/stm32f407/firmware/stm32f407_board_io.c`、`tests/hardware/board_c_rgb_observe.c`、`tests/unit/stm32f407_rgb_pwm_test.c` |
| TIM6 | Basic 16-bit | APB1 timer kernel | 0，仅基本时基/触发 / 无 / 无 | UDE DMA，TRGO，无从模式 | RM-EC Board C 固件未接入 | 不适用 | 未核定板级路由及复用冲突 | 无 PWM 输出 | stm32f407xx.h 基址与 IS_TIM_* |
| TIM7 | Basic 16-bit | APB1 timer kernel | 0，仅基本时基/触发 / 无 / 无 | UDE DMA，TRGO，无从模式 | Board C FreeRTOS HAL Tick（TIM7） | 不适用 | HAL 时基专用；Robot 启动不得暂停 | 已占用／保留，无 PWM 输出 | `platform/stm32f407/firmware/main.c`、`platform/stm32f407/firmware/rtos/timebase_tim7.c`、`platform/stm32f407/firmware/rtos/board_c_rtos.c` |
| TIM8 | Advanced 16-bit | APB2 timer kernel | 4 CC/PWM 通道；可上/下数及中心对齐 / CH1–3 N / 有，细分功能依实例 | UDE DMA，TRGO，从模式 | RM-EC Board C 固件未接入 | PC6、PI6 AF3 CH1/2；舵机独立例另用 PC8 CH3 | 外接负载，IRQ 与 TIM12/13/14 分组共享 | 官方候选（RM-EC 待移植） | stm32f407xx.h 基址与 IS_TIM_*、tim.c:410–567、RoboMaster开发板C型嵌入式软件教程文档.pdf §4–5 |
| TIM9 | General Purpose 16-bit | APB2 timer kernel | 2 CC/PWM 通道 / 无 / 无 | 无 UDE DMA，无 TRGO，从模式 | RM-EC Board C 固件未接入 | UNKNOWN：可用板级引脚未核定 | 未核定板级路由及复用冲突 | 待确认 | stm32f407xx.h 基址与 IS_TIM_* |
| TIM10 | General Purpose 16-bit | APB2 timer kernel | 1 CC/PWM 通道 / 无 / 无 | 无 UDE DMA，无 TRGO，无从模式 | RM-EC Board C 固件未接入 | PF6 AF3 CH1，综合例程 | 官方 IMU 加热用途，保留核对 | 板载专用保留 | stm32f407xx.h 基址与 IS_TIM_*、tim.c:410–567、RoboMaster开发板C型嵌入式软件教程文档.pdf §4–5 |
| TIM11 | General Purpose 16-bit | APB2 timer kernel | 1 CC/PWM 通道 / 无 / 无 | 无 UDE DMA，无 TRGO，无从模式 | RM-EC Board C 固件未接入 | UNKNOWN：可用板级引脚未核定 | 未核定板级路由及复用冲突 | 待确认 | stm32f407xx.h 基址与 IS_TIM_* |
| TIM12 | General Purpose 16-bit | APB1 timer kernel | 2 CC/PWM 通道 / 无 / 无 | 无 UDE DMA，无 TRGO，从模式 | RM-EC Board C 固件未接入 | UNKNOWN：可用板级引脚未核定 | 未核定板级路由及复用冲突 | 待确认 | stm32f407xx.h 基址与 IS_TIM_* |
| TIM13 | General Purpose 16-bit | APB1 timer kernel | 1 CC/PWM 通道 / 无 / 无 | 无 UDE DMA，无 TRGO，无从模式 | RM-EC Board C 固件未接入 | UNKNOWN：可用板级引脚未核定 | 未核定板级路由及复用冲突 | 待确认 | stm32f407xx.h 基址与 IS_TIM_* |
| TIM14 | General Purpose 16-bit | APB1 timer kernel | 1 CC/PWM 通道 / 无 / 无 | 无 UDE DMA，无 TRGO，无从模式 | RM-EC Board C 固件未接入 | UNKNOWN：可用板级引脚未核定 | 未核定板级路由及复用冲突 | 待确认 | stm32f407xx.h 基址与 IS_TIM_* |
| SysTick | Cortex 系统计数器 24-bit | FreeRTOS 用核心时钟；裸机 HAL 配置 | 无 V1 PWM 通道 / 无 / 不适用 | 无 PWM DMA | RM-EC 未接入；官方 standard_robot 的 HAL Tick | 不适用 | 时基专用 | 未来系统保留 | stm32f4xx_it.c:162–169 |
| RTC | 备份域日历/唤醒 | RCC RTCSEL，LSE/LSI/HSE 分频依芯片 | 无 V1 PWM 通道 / 无 / 不适用 | 无 PWM DMA | 所审 RM-EC 路径未见所有者 | 不适用 | 备份域与低功耗，普通 PWM 不分配 | 待确认 | stm32f407xx.h RTC_BASE、RCC_BDCR_RTCSEL |
| DWT CYCCNT | Cortex 调试周期计数 | 核心时钟及调试启用 | 无 V1 PWM 通道 / 无 / 不适用 | 无 PWM DMA | 未见生产时基所有者 | 不适用 | 调试、休眠与核心时钟相关 | 审计/测量用途待确认 | stm32f407xx.h 配套 CMSIS Cortex 核心头、dmmc02_platform.c:8–11 |
| IWDG / WWDG | 看门狗 | IWDG LSI；WWDG APB 时钟 | 无 V1 PWM 通道 / 无 / 不适用 | 无 PWM DMA | 未见生产计时使用 | 不适用 | 安全监测专用 | 保留 | WWDG 和 RCC 定义 |

本次枚举范围内不存在的实例为 `TIM15`、`TIM16`、`TIM17`、`TIM23`、`TIM24`、`HRTIM`、`LPTIM`。表中 DMA 标记指 UDE 能力，CC/DMA Burst、DMAMUX 和具体触发路由须按后续所用事件核查。

## 候选取舍与板级边界

Phase 10.1 已将 DM-MC02 的 TIM12 CH2／PB15 AF2 静态分配给板载蜂鸣器 PWM V1。诊断实测启用时 PB15 IDR 有高、低读值，停用及反初始化时 IDR 为低，TIM23、SysTick 与 UART/SPI 的相关门控和引脚快照一致。具体资料见本机 `out/phase101/phase101-report.md`。物理波形和实物 PCB 修订待验证。 [当前模块状态](../modules/pwm_timer.md)

Phase 10.2 在 P11 PA0 路径完成 TIM2 CH1／AF1 示波器补充实验，归档为独立诊断资源。Phase 10.3 接受 TIM12 CH2／PB15 AF2 作为板载蜂鸣器 V1 绑定。PCB Revision **UNKNOWN** 和 PB15 波形 **NOT TESTED** 均为非阻塞。遇到可复现的蜂鸣器异常、修订差异或实际电气问题时再复核该绑定。

原理图第 2 页 PB15 经 R20 驱动 Q2 并带 R22 下拉，负载为板载 BUZZER1。官方 BUZZER 使用 `MX_TIM12_Init`，配置上数、PWM1、高有效、CCR 初值 1,000（50%），`HAL_TIM_PWM_Start` 显式启动。参考 PSC=23、ARR=1999，按该例时钟推得 5 kHz。项目使用实际 timer kernel 重新计算。 [BUZZER 定时器](../../reference/dmmc02/例程/CtrBoard-H7_BUZZER/Core/Src/tim.c) · [启动入口](../../reference/dmmc02/例程/CtrBoard-H7_BUZZER/Core/Src/main.c)

P11 四路信号有原理图证据，板端连接方向、实际负载和 5 V 供电状态待核。TIM2 CH1/3 是无外设负载确认后的备用候选。TIM1 CH1/3 还须验证高级定时器 MOE 与共享资源。TIM3 CH4/PB1 接 Q9 加热网，排除首板输出测试。TIM12/13/14 与 TIM8 存在共享 IRQ 组，TIM15/16/17 则需查具体 Break 及路由。示例安装 GPIO AF 的模式可复用，资源保留由 BSP 声明。**历史候选状态（Phase 10.0）**将 TIM5 RGB 与 TIM4 蜂鸣器列为首批待移植方向；当前 TIM5 RGB 已有 PWM V1 绑定，板端波形与负载持续时间仍 **NOT TESTED**。 [C 板 RGB](../../reference/board_c/4.PWM_light/Src/tim.c) · [C 板蜂鸣器](../../reference/board_c/5.buzzer/Src/tim.c)
