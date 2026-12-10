# 双板能力矩阵

状态更新 · 2026-12-10。远端 `main` 为 `93ec76f6d7b449d34475d98623d6636725d0ed80`，当前 `develop` 为 `d2baf24f02fb9e874adf976afce6d1949ade0148`，PR #141 合并后 Actions `48564082662` 成功 41/41。L6 通用应用状态/安全运行时仍在源码内，PR #136 已集成。Issue #18 已关闭，旧写入 BLOCKED 条目为历史快照。当前 develop 的精确源码包 `RM-EC-develop-d2baf24.zip` 尚未复建。前一代码树 `ff268f5` 的源码包独立复建 Host 184/184、标准双板 ARM 10/10、Robot/BMI088 组合 6/6，16 个 ELF/MAP/HEX 核验通过。PR #134 正同步 develop 中 PR #141 的台账记录，历史错帧未排除，物理发送端 UNKNOWN。UART/CAN/RS485 真实对端和当前 Robot Release 运行态验收仍 **HARDWARE VERIFICATION PENDING / NOT TESTED**，按各现场记录判定。MC02 Topic/Daemon Debug/Release 结果见[集中硬件验收](../development/HARDWARE_ACCEPTANCE.md#2026-12-10-mc02-topicdaemon-debugrelease-实板试次)。


状态更新 · 2026-12-10。远端 `main` 为 `93ec76f6d7b449d34475d98623d6636725d0ed80`，`develop` 为 `ff268f527799ede79ef214f540b9319da2c0d3b6`，PR #140 合并后 Actions `48552975043` 为 41/41。L6 通用应用状态/安全运行时仍存在于当前源码，PR #136 已集成。Issue #18 已关闭，旧写入 BLOCKED 条目保留为历史快照。develop `4ceeee4` 的固定源码包在 H 盘空目录复建 Host 184/184、标准双板 ARM 10/10、Robot/BMI088 组合 6/6，16 个 ELF/MAP/HEX 核验通过；该源码代码树未因 PR #140 文档提交变化，精确 `ff268f5` 包尚未生成。PR #134 已同步当前 develop 至 `e3c74172fa25446b970aaf826fa79e2e3ccf9484`，该 head Push/PR Actions 48555221001 / 48555234503 均 41/41。历史错帧未被排除，物理发送端 UNKNOWN。UART/CAN/RS485 真实对端和当前 Robot Release 的运行态验收仍 **HARDWARE VERIFICATION PENDING / NOT TESTED**，依具体记录判定。MC02 Topic/Daemon Debug/Release 结果见[集中硬件验收](../development/HARDWARE_ACCEPTANCE.md#2026-12-10-mc02-topicdaemon-debugrelease-实板试次)。

2026-12-03 新现场证据见[双板现场窗口](../development/HARDWARE_ACCEPTANCE.md#2026-12-03-双板现场窗口)。Board C 的当前 `develop` Robot Release 已写入并完成同一路径整扇区内容对账，静默启动、HAL/RTOS 时基和 Robot 任务推进通过。DM-MC02 的通过项限于既有普通 RTOS 镜像的只读匹配和时基推进。当前双板真实输入、线侧和应用行为继续分项验收。

2026-12-04 完成 Board C `303b77c` Robot 静默 Debug/Release 的写入、全扇区读回、运行和恢复。DM-MC02 在历史普通 RTOS Debug 上通过非破坏性镜像及运行状态复核。当前真实外设与通信对端仍按对应候选执行。 [本轮板端证据](../development/HARDWARE_ACCEPTANCE.md#2026-12-04-双板运行与-flash-复核)

2026-12-10 Board C 的 `ba2d995` 双任务 Topic/Daemon 外置应用 Debug/Release 已完成现场运行、超时/恢复采样、Sector 0 候选读回及原扇区恢复，结果 PASS WITH CONDITIONS；供电电压未记录，Debug GDB 采样发生一次可恢复 CMSIS-DAP 计数异常。该结果不提升 UART/CAN/RS485 或整车验收状态。MC02 后续候选另见本日 Topic/Daemon Debug/Release 实板记录。Issue #18 已关闭。

2026-12-10 MC02 `979a11d` Robot Debug 启动，CAN 为 RUNNING/SILENT，Robot 任务推进 383 周期，arm=0 且输入 inhibit。Debug 写后整扇区匹配。referee RX 出现 58 gaps、末次 framing reason 与分类计数不一致，原因 UNKNOWN。后续 r2 记录确认 Release HEX Verify 及完整 S0 读回匹配，扇区 SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。MEM-AP 再读 S0 完整匹配。已定位到 OpenOCD Verify 的 CRC 工作区覆盖 UART 活跃数据，触发实测 HardFault。禁用工作区后核心快照 10/10，现有 Release 干净启动及静默任务推进 PASS，Debug 同流程和真实对端仍待验。直接 HIDAPI 批次读取通过，运行态 OpenOCD 在默认及单包模式均复现计数错帧，同请求直接 HIDAPI 重放复现 54 笔旧报告，xPack 和固定 OpenOCD 0.12.0 均复现，Windows ReadFile 收到重复报告并关联 UCX 额外 IN 完成；UCX 未保存物理 USB payload，发送端 UNKNOWN。Issue #18 CLOSED，不限制后续 MC02 操作。证据见[MC02 Robot 记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-10-mc02-robot-debugrelease-启动试次)及[错帧调查](../development/cmsis-dap-command-framing-investigation.md)。

板端栏引用指定历史镜像或本轮读回。Host 表示对应合同或替身测试，ARM 表示代码编译链接，集成说明实际消费者。实板结果按配置和实测范围继承。`out/` 证据路径相对于仓库根。

| 层和能力 | 接口与实现 | Host | DM-MC02 ARM、集成与板端 | Board C ARM、集成与板端 |
|---|---|---|---|---|
| Core 启动、错误、时间 | `components/system/rmec_{system,board,time,error}.h` 与同名实现，两板 `main.c` 和 RTOS 入口 | 生命周期、回绕、并发、Core/BSP/L6 依赖和反向链接替身 | 裸机与 FreeRTOS 启动，已登记 RTOS 镜像使用应用回调与运行时门禁。ARM 构建拒绝调试参数换序。System Core 不引入平台头文件；Robot 链接检查覆盖 BSP 不依赖 L6、外设后端无直接 BSP 符号引用 | 裸机与 FreeRTOS 启动，已登记 RTOS 镜像使用应用回调与运行时门禁。ARM 构建拒绝优化参数换序。System Core 不引入平台头文件；Robot 链接检查覆盖 BSP 不依赖 L6、外设后端无直接 BSP 符号引用；历史双时基、暂停恢复、ISR 检查通过 |
| GPIO | `rmec_gpio.h`，`stm32h7_gpio.c`、`stm32f407_board_io.c` 与板级绑定 | 公共接口、H723 寄存器替身 | 板级按键，GPIO V1 候选，Phase 08.3 | PA0 候选和普通板级状态，Phase 14 启动电平，切换待验 |
| UART | 同步 `rmec_uart.h` 和异步 `rmec_uart_async.h`，BSP 注入端口与 profile | 公共状态机、两板后端、初次启动失败及运行时恢复、陈旧输入拒绝 | Robot 异步 DBUS/裁判 RX。默认和 921600 配置构建通过。线侧 **NOT TESTED** | Robot 异步 DBUS/裁判 RX。TIM7 启动及故障恢复有 Host 回归。线侧 **NOT TESTED** |
| SPI | `rmec_spi.h`，H723 SPI2 与 F407 SPI1 后端 | 通用传输、F407 资源替身、MC02 SPI2 DMA 中止和重试 | BMI088 正常示例和历史实测，DMA 异常恢复已集成，线侧 **NOT TESTED** | BMI088 正常示例和历史双片选实测 |
| I2C | `rmec_i2c.h`，`stm32h7_i2c.c`、`stm32f407_i2c.c` | 状态机、后端恢复 | I2C1 选配，裸机和 RTOS Host 覆盖组合读超时、重建及 I2C2 隔离，新增线侧 **NOT TESTED**。I2C2 外接 VL53L0X 历史有测距和恢复 | I2C3 绑定、IST8310 候选。历史裸机/RTOS 含 NACK 恢复 |
| PWM | `rmec_pwm.h`，H723 PWM 后端、F407 板级 I/O 后端 | 公共接口、H723 定时计算、Board C 真实 RGB 调用与部分资源释放 | TIM12 CH2 蜂鸣器候选运行，直接波形待验。TIM2 独立候选有历史波形 | TIM5 CH1/CH2/CH3 接蓝、绿、红。独立裸机 RGB 和 Sensor 任务共用 PWM V1 观察入口，Debug/Release 均构建通过。波形 **NOT TESTED** |
| Timer | `rmec_time.h` 和两板专用 Tick、UART/PWM 定时后端 | 时间回绕与上下文 | RTOS SysTick、HAL TIM23、UART V1 私有 TIM5、PWM TIM12 各有所有者 | RTOS SysTick、HAL TIM7 和 PWM TIM5 各有所有者。UART V1 借用 HAL Tick 的读时接口 |
| ADC | `rmec_adc.h`、两板 ADC 后端与 `RMEC_ADC_BENCH` 的 `rmec_adc_observe` | 换算、MC02 ADC12 资源清理、真实观察入口超时重试和外部占用 | ADC1 观察入口在启动超时后重试一次。Host 验证 ADC12 释放再获取、模拟引脚初始化和双通道采样。实板 PC4/PA5 **NOT TESTED** | 观察入口单次启动。PF10、温度通道和 VREFINT 有历史采样，物理标定待验 |
| Classic CAN | `rmec_can.h`、`rmec_can_rx.h` 与 `rmec_can_instance.h`，两板实例后端 | 过滤、溢出、bus-off 检测、批次时效、应用组帧和台架故障后积压丢弃 | FDCAN1 经典帧接入 Robot/台架/静默监听，三个入口共用接收时效合同。真实总线、ACK、对端、Bus-Off 与恢复待验 | `ba2d995` 公共 CAN instance 默认 SILENT，命令 2 切到 bxCAN internal silent-loopback 16/16，API 状态和错误为 PASS。S0/S1 候选读回匹配；恢复工具 Verify 返回 0。恢复后完整扇区读回遇到 Horco DAP 失败，完整试次 PARTIAL/BLOCKED。物理 CAN 总线 NOT TESTED |
| RS485 | `rmec_rs485_port.h`、`rmec_rs485_rx.h`、`rmec_rs485_async.h`、MC02 USART2 后端及板级绑定 | V1/异步 claim 互斥、TXE/TC 超时回滚、字节预算与断流恢复 | BSP 持有 P4 绑定及 V1 端口，V1 与异步实例共享 USART2 资源。异步只收／应答工装已集成，默认只收。方向、周转和对端 **NOT TESTED** | 无内建端口 |
| Motor | `rmec_motor.h`、`rmec_dji_motor.h`、`rmec_dm_motor.h` 和自定义后端示例 | 轴能力、反馈、量程、DJI 组适配与安全帧、通用 Motor Supervision | Robot 通过 L4 DJI 组适配路由反馈并编码控制/安全帧。实现提交 Host 155/155、双板 Robot ARM Debug/Release 及 921600 Release 5/5、PR Actions 29/29，独立审查 APPROVE；PR #69 已合入 `develop` `70c41a5`。线侧取消、周期和栈余量待验 | 同一 Robot 和 DJI 组适配源码，Debug/Release 构建通过。Motor 真实对端及失联恢复 **HARDWARE VERIFICATION PENDING**；Issue #18 已关闭，不限制候选部署 |
| 达妙只收监听 | `application/can_bench/dm_listen.c` 复用通用 Motor Supervision | 精确过滤、在线反馈、普通空 FIFO、超时、旧批次拒绝与恢复 | 两板各有只收 Debug/Release 配置。MC02 启动只对 FDCAN 配置前的 HSE 等待超时重试。真实对端待验 | 相同监督与反馈入口。真实对端待验 |
| IMU、磁力计、距离 | `rmec_imu.h`、`rmec_bmi088.h`、`rmec_ist8310.h`、`rmec_vl53l0x.h` | 协议、轴向/时效、故障恢复 | BMI088 两板共用，Phase 14 实测。VL53L0X I2C2 历史 10 轮启停与近远对照 | BMI088 历史实测，后续 IMU 连续窗口。IST8310 历史实测 |
| 输入协议与算法 | `rmec_dbus.h`、`rmec_referee.h`、PID/Filter/CRC 头文件 | CRC、断流、积压、回绕、控制计算 | Robot 消费 DBUS 和 Referee，921600 构建。真实 UART 对端待验 | 同一解析和算法。真实 UART 对端待验 |
| 服务与诊断 | `rmec_services.h`、`rmec_task_registry.h`、`rmec_diagnostics.h`、Message/Topic/Daemon 与 RTOS 通知 | 多订阅、失联、静态服务、诊断与计数饱和 | 当前 `979a11d` MC02 Topic/Daemon Debug/Release 已在 H723 运行，双消费者均读到 11、检测 STALE 并恢复到 29，错误计数为零。供电数值沿用 2026-12-08 现场测量，本轮未重测 | `ba2d995` 双任务 Topic/Daemon 外置应用 Debug/Release 现场运行、状态转换和恢复计数 PASS WITH CONDITIONS；供电电压未记录。UART/CAN/RS485 另行验收 |
| Robot Application Framework State/Safety | `robots/framework/rmec_application_runtime.h` 的状态、故障原因、输出权限和应用显式恢复接口 | Host 184/184，覆盖状态转换、原因保留、输出动作失败锁存和显式恢复 | PR #136 merge SHA `ad108094347c03f4441677c297c91cc29743b279`，外置 Topic/Daemon Debug/Release 与 System Core 门禁通过；实板 **HARDWARE VERIFICATION PENDING** | 同一外置应用 Debug/Release、System Core 门禁和独立 HEX 导出核对通过；实板 **HARDWARE VERIFICATION PENDING** |
| 轮式应用 | `rmec_chassis.h`、`robot_ports.h`、`robots/wheeled/assembly.c` | 默认及合成装配、限幅、失联与重使能 | 同一正式控制应用 Debug/Release，默认静默。实体整机待验 | Robot Debug 启动、安全 inhibit 实测通过条件；Release Flash 操作异常后状态 UNKNOWN，待只读恢复和重测；referee RX 58 gap 分类计数异常 UNKNOWN；真实输入/执行器整机仍待验 |
| 构建交付 | `CMakePresets.json`、`tools/team`、CI、VS Code | `develop` `ba2d995` 固定源码包提交绑定 530 项通过，Host CTest 183/183 | H 盘空目录复建 Debug/Release、RTOS、Robot、BMI088、CAN bench；ELF/MAP/HEX 10/10 | H 盘空目录复建 Debug/Release、RTOS、Robot、BMI088、CAN bench；ELF/MAP/HEX 10/10；CAN instance internal fixture clean build 0 warnings。外置 Topic/Daemon 应用 2/2 |

关键证据为 `out/phase083/phase083-report.md`、`out/phase103/phase103-report.md`、`out/phase14/phase14-report.md`、`out/board-c-swd-review/report.md`、`out/peripheral-closeout/report.md`、`out/m3508-12rpm/report.md`、`out/m3508-drop/report.md`、`out/m3508-position-retest/report.md`、`out/topic-board/report.md`、`out/can-freshness/report.md` 和 `out/a-layer-acceptance/report.md`。当前实施与本轮验证见[执行日志](execution-log.md)。

双板验收阶段已补齐 Robot、BMI088 和 CAN 台架的 Debug/Release 构建记录，以及 MC02 只收和应答两种 RS485 候选。BMI088 正式示例统一使用设备生命周期接口，RS485 工装经 Host 应答和失败路径验证。

C 板 SWD 恢复后，当前两种 Robot 固件静默启动、BMI088 连续样本、ADC 三通道 32 轮、IST8310 地址 NACK 恢复、bxCAN 静默内环回 128/128 均有本轮实测。两扇区及普通固件均已恢复验证。MC02 普通固件获 Horco 只读核对，新增固件和物理外部通信仍待验。 [当前验收流程](../development/dual-board-validation.md) · [实测记录](execution-log.md)

本轮 `develop` 批次包含 [#27](https://github.com/StKooofw/RM-EC/pull/27)、[#4](https://github.com/StKooofw/RM-EC/pull/4) 、[#25](https://github.com/StKooofw/RM-EC/pull/25)、[#7](https://github.com/StKooofw/RM-EC/pull/7)、[#20](https://github.com/StKooofw/RM-EC/pull/20) 和 [#9](https://github.com/StKooofw/RM-EC/pull/9)。每次合并的精确 SHA、测试与产物见[执行日志](execution-log.md#2026-12-01-develop-软件集成)。

后续批次纳入 #10 双板 CAN 专用台架、#11 MC02 P4 异步工装和 #32 UART 现场准备记录。Board C 与 MC02 的新增线侧验收仍为 **NOT TESTED**。见[执行日志](execution-log.md#2026-12-01-develop-软件集成)。

2026-12-01 更新。Board C 的 Horco 只读已验证，Sector 0/1 保全与 Sector 2 对账均有新证据。双板 UART 三份 Debug 诊断候选离线验明中断向量、缓冲区及 HEX。UART、CAN、RS485 和 Robot 线侧仍 **NOT TESTED**。合并基线 `97845a44687864395ee0101ae9c9d7f06b13ed2c` 的 Host 139/139，双板 Robot ARM Debug/Release 4/4。见[执行日志](execution-log.md#board-c-horco-与当前验收基线)。

2026-12-02 更新。远端 `develop` `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71` 的源码包从新目录复建，Host CTest 155/155、发布 ARM 预设 10/10。30 个 ELF/MAP/HEX 已校验，10 份 HEX 与同一 ELF 的独立重导出逐字节一致。此为软件复建证据。该历史快照中的 Board C/MC02 通信及整车实板项目尚未通过，MC02 Flash 写入当时为 Issue #18 **BLOCKED**。见[当前源码包复建](execution-log.md#2026-12-02-develop-ec2c37f-干净源码包复建)。

2026-12-01 更新。CAN 静默 RX 聚合对账及 MC02 P4 离线事务关联工具已进入 develop。工具不代替 ACK、Bus-Off、差分释放或设备业务验收。两板 Robot/CAN、MC02 RS485 及 BMI088/DMA 新线侧项目仍 **NOT TESTED**。当时 MC02 Flash 写入为 **BLOCKED**。当前软件基线 `5860a01ae68a778dd6cffb2ab535bfc17667de88` 的 #58 合并后 Host 150/150、工程 Python 28/28、P4 测试 10/10。见[集中硬件验收](../development/HARDWARE_ACCEPTANCE.md)和[执行日志](execution-log.md)。
