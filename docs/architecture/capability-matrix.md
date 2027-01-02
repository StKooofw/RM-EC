# 双板能力矩阵

2027-01-02 · [外置应用公共端口](../modules/interface.md#外置应用接口索引)连接 L3 与 L6。两板分别沿用 CAN1/FDCAN1、蓝灯/蜂鸣器、I2C3/I2C1 和 SPI1/SPI2。六例双板 Debug/Release 共 24 组验证到链接实例和镜像，未据此升级板端或独立换手状态。

2027-01-02 · [#398](../development/pr-dependencies.md#2027-01-02-双板输入与外置应用)覆盖 L3–L4 的 CAN 与 P4 工装，以及 [L6 UART 示例](../../robots/starter/README.md#uart-诊断日志)。CAN 恢复失败后禁止直接发送，P4 V1 回显拒绝过期前缀，UART 诊断超时后尝试释放资源并保留已接受字节数。上述故障注入为软件验证。实板证据按固件另列。

2027-01-02 · L3–L4 [串口错误与恢复](../development/HARDWARE_ACCEPTANCE.md#a10bbbe-真实帧错误与新流恢复)。Board C 通过 USART6 发送单次 BREAK，MC02 USART1 记录帧错误并隔离故障字节。115200 Debug/Release 与 921600 Debug 后续合法流完整，高速诊断处理余量仍为 PARTIAL。尚无独立线速、首帧恢复时延或真实设备结论。

2027-01-02 · 两板[外置 UART 收发示例](../../robots/starter/README.md#双板接收诊断消息)均可在不指定 MCU 宏和板级头文件的情况下使用公共绑定。发送使用原有轮询实例，接收使用 BSP 事件时基，二者分别构建。双板 Debug/Release 软件验证通过，新绑定的通信实测与独立换手待验。另见 [a10bbbe 诊断任务的板间字节对账和处理余量](../development/HARDWARE_ACCEPTANCE.md#a10bbbe-高速接收与溢出恢复)。

2027-01-02 · [公共运动学](../modules/chassis_example.md) 已经由 L6 树外输入任务与参考底盘共用，覆盖两板 Debug/Release 构建。固定输入产生的四轮目标只写 RAM，轮向和带载运行待验。[MC02 高速 UART](../development/HARDWARE_ACCEPTANCE.md#正式-robot-高速输入) 在 #391 Release 上完成板间状态与功率分流、CRC 拒收及超时恢复。持续流有触限记录，真实裁判、DBUS 及独立波形采集仍待验。

2027-01-01 · L3 [同步 UART](../modules/uart.md) 引脚检查已合入 #383。L3 轮询发送、异步接收与 L6 [双板诊断示例](../development/HARDWARE_ACCEPTANCE.md#2027-01-01-双板-uart-诊断收发)在两个方向均有 Debug/Release 实测。MC02 同步 RX、引脚故障注入不在本次实板范围内。L6 [#366 就绪保护](../development/HARDWARE_ACCEPTANCE.md#2027-01-01-启动就绪与恢复中断)覆盖 Board C Debug/Release、MC02 Release 的模拟授权回调。MC02 Debug 未测，[原程序已恢复](../development/HARDWARE_ACCEPTANCE.md#2027-01-01-mc02-原程序补写)。

2026-12-30 · 当日 RC `ce7f19ac23392dc3476e2dba75151a7212016e7a` 已在 `develop`，合并 CI 46/46，Host 210/210、ARM 16/16、postlink 16/16。#322 栈区间保护和 #323 CAN 内环回换手任务已软件验证并集成。Board C 标准 Robot Debug/Release 已完成写入、Verify、完整读回、16 组空载运行和原程序恢复，证据仅覆盖启动与安全状态。MC02 原程序恢复已完成并运行 16/16，MC02 新候选运行仍 NOT TESTED。#14/#15/#16 的真实外部对端、独立波形及通信故障恢复仍 HARDWARE VERIFICATION PENDING。正式发布、独立换手和 `main` 合入仍待完成。

2026-12-30 · [反向 UART 恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-30-反向-uart-恢复) · MC02 SRAM 发送、Board C Flash 接收，Debug/Release 坏帧拒收和溢出恢复实测通过。#14 持续吞吐与真实设备待验。#319 PWM 故障期间重复申请返回 BUSY，软件通过，故障注入实板待验。

双板 L6 单任务、Topic 与 ADC 监督示例已接入公共任务统计。跨任务快照沿用统计写入的临界区。实板待验。原 Robot Release 静默恢复仅覆盖原版本。 [现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-29-mc02-robot-release-原程序恢复与持续运行)

2026-12-29 · #14 双板 DBUS 超时残帧拒收与静默清理已由 #308 集成。三种 Host 配置通过，板端 NOT TESTED。既有串口互连不覆盖真实 DBUS 输入。

2026-12-29 · #14 运行中共享时钟源恢复。MC02 两档裁判接口的 Host 回归已验证限频重启、健康端口隔离和新帧重新上线。实板 NOT TESTED。[MC02 补写中断](../development/HARDWARE_ACCEPTANCE.md#2026-12-29-mc02-免擦除恢复中断)后尚未确认 S0。

2026-12-29 · MC02 恢复前 S0 双读 PASS，恢复首块写入失败，写后内容及锁定状态 UNKNOWN，运行态 NOT TESTED。

2026-12-29 · #14 MC02 异步 USART1、UART5 在 IRQ 和 drain 入口检查本组内核时钟选择。偏离 APB 时屏蔽中断、丢弃旧队列并报告硬件 GAP。Host 已验证，实板 NOT TESTED。

2026-12-29 · L6 电机内环回的[反馈过期边界](../development/HARDWARE_ACCEPTANCE.md#2026-12-29-board-c-反馈过期边界)已通过 Board C 双配置实测。MC02 同项待测。

2026-12-29 · L3 CAN1 静默失钟与启动回滚，Board C Debug/Release [板内实测](../development/HARDWARE_ACCEPTANCE.md#2026-12-29-board-c-can1-静默失钟)通过。MC02 对应 FDCAN 候选仅构建，未覆盖 HSE 超时。主动 TX 和线侧电平待测。

2026-12-29 · L6 sensor_guard 的 125 ms 时效包含 ADC 读取过程，超期不再集中补采。Board C 外置延迟注入 Debug/Release 各 9/9，MC02 仅构建和镜像核对，未做该轮实板验证。

2026-12-29 · #15 双板 L3 CAN 实例已通过跨持有者启动失败的 Host 验证。开钟前失败保留原引脚配置并允许释放，运行中失钟仍需显式停机确认隔离。实板待验。

2026-12-29 · #15 双板 L3 CAN V1 失钟锁存、HAL 启动失败后的 TX 隔离与重启失败后的 I/O 拒绝已通过 Host 验证。板端电平、待发帧终态及 Bus-Off 恢复仍待分别验证。

2026-12-29 · L3 UART 异步 RX → L4 裁判解析 → L6 采证任务已在 MC02 Debug 实测拒绝坏 CRC、队列溢出与新帧恢复。[#14 板间回放](../development/HARDWARE_ACCEPTANCE.md#2026-12-29-uart-115200-恢复试次)仍为 PARTIAL。

2026-12-29 · L3 Board C UART 校验和空闲中断异常隔离已合入 `5a77197`，保留早到校验错误等待 RXNE 的路径。MC02 P4 同步和异步路径均在接收及首字节发送前检查方向电平。两项 **HARDWARE VERIFICATION PENDING**，需分别核对故障恢复及真实对端。

2026-12-29 · L6 双板 Robot 输入发布前复查 L3 接收服务。Host 已验证无新 IRQ 时的失效隔离及恢复。真实故障注入与额外检查的周期耗时为 **HARDWARE VERIFICATION PENDING**。

2026-12-27 · L2 Board C 注入诊断任务启动保护已通过 Host 首次派发检查，MC02 的 TIM23 路径未改。L3 MC02 P4 极性检查和 L6 双板串口诊断停滞保护已集成。以上新行为 **HARDWARE VERIFICATION PENDING**。[结果与版本](execution-log.md)

2026-12-27 · [双板 UART 115200 分方向实测](../development/HARDWARE_ACCEPTANCE.md#2026-12-27-双板-uart-互连) Debug/Release 4/4。L3 同步发送、异步接收及软件队列溢出恢复已实测。未覆盖同时全双工或 L4 协议。

2026-12-27 · [普通模式标准 ID 过滤](../development/HARDWARE_ACCEPTANCE.md#2026-12-27-双板-can-标准-id-过滤)双板 Debug/Release 实测 4/4。非匹配标准帧获控制器 ACK 但未交付，随后匹配帧正常。#15 线侧独立捕获、其他帧类型和 Bus-Off 待验。

2026-12-27 · 双板 L6 CAN 内环回按提交时刻判定反馈时效（#274），软件验证通过。12 月 29 日补齐[Board C 电机反馈年龄](../development/HARDWARE_ACCEPTANCE.md#2026-12-29-board-c-电机反馈年龄)双配置实测，MC02 新版待测。MC02 [Classic CAN 队首长度检查](ra04-can-bench-validation.md#mc02-classic-can-接收边界)已覆盖两类入口的 Host 负例，线侧异常帧 NOT TESTED。

2026-12-27 · [CAN FIFO](../development/HARDWARE_ACCEPTANCE.md#2026-12-27-双板-can-fifo) 双板 Debug/Release 控制器级溢出检测、积压隔离和同代次恢复通过。Bus-Off 与滤波负例仍待验。

2026-12-27 · [双板 CAN 互联](../development/HARDWARE_ACCEPTANCE.md#2026-12-27-双板-can-互联)两种构建均通过 bxCAN ↔ FDCAN Classic 实际收发和对端恢复。ACK 槽及 Bus-Off 仍待验。

2026-12-26 · #16 [P4 接收启动顺序](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-p4-接收启动顺序)在异步 Flash 实测中消除了无对端时观察到的 RXNE，24 项终态重启通过。V1 双配置 Flash 另完成 24 次启停及互斥检查，真实对端仍待测。

2026-12-26 · 阶段 5 [MC02 P4 发送终态 Flash 验证](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-p4-发送终态-flash-验证)完成 24 个场景和重启。#16 对端和方向波形待测。

2026-12-26 · 阶段 5 [标准 Robot 静默 Flash 故障恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-robot-静默-flash-故障恢复)覆盖双板 Debug/Release，双串口 12 个注入场景、CAN 12 次初始化恢复。#14、#15 线侧验收仍缺对端。

2026-12-26 · 阶段 4 L6 [公共电机服务与 CAN 内环回](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-电机内环回从-flash-启动)在 9845c07 双板 Flash Debug/Release 完成 12 轮反馈及超时失能。#15 真实对端独立验收。

2026-12-26 · 阶段 4 L6 双任务外置应用已完成[双板 Debug/Release Flash 启动](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-topic-与-daemon-从-flash-启动)，34 次完整超时恢复，原镜像已恢复。独立换手仍待本人操作。

2026-12-26 · L6 sensor_guard [ADC 转换失败保护](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-adc-转换失败保护)（15bef68）双板 Debug/Release Flash 实测通过，12 次恢复均须重新使能，4 次 PWM 故障锁定。原镜像均已恢复，外部波形与负载待测。

[MC02 DMA 失钟恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-mc02-dma-失钟恢复)覆盖 D-Cache 开启时的独立 BMI088 台架，两套 Flash 各三轮。

轮询 SPI 的[BMI088 失钟恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-bmi088-失钟恢复)已在双板 SRAM 各 6/6、双板 Flash 各 6/6 通过。DMA 和物理断线另验。

L6 的 ADC 监督示例可在输入新鲜时识别[运行中 PWM 失效](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-运行中-pwm-失效)并撤销许可，双板 Debug/Release 已验证。

[PWM 输出路径失效](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-pwm-输出路径失效)保护已覆盖双板后端。双板 Debug/Release 实测通过，检测限于 API 调用时，外部波形未测。

[双板电机示例内环回](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-双板电机示例内环回)已验证反馈解码、使能前拒绝、PID 计算与失联失能，控制量仅存于 RAM。

MC02 的[P4 异步发送终态与重启](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-p4-异步发送终态与重启)实测覆盖部分发送、完成优先、确认丢失隔离及旧票据拒绝。对端接收情况未知。

MC02 的[P4 发送失效保护](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-p4-发送失效保护)覆盖 TEACK 或 DEM 丢失时拒绝继续发送及确认完成，真实对端待测。

[Robot CAN 自动恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-robot-can-自动恢复)已覆盖双板 Debug/Release 控制器意外进入初始化模式。Bus-Off 与对端收发待测。

Board C、MC02 的[Robot 双串口自动恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-robot-双串口自动恢复)已在 SRAM 实测。单路故障仅重启该路，两路同时失效均恢复。真实帧收发与恢复后重新使能待测。

双板 Robot 静默模式[使能请求清除](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-静默模式清除使能请求)已验证，实际使能和带载停车待测。

[双板 Topic 运行恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-双板-topic-运行恢复)在 0952059 的四套 SRAM 配置均通过。应用许可撤销和失能回调已实测，外部执行器未接入。

[双板 Robot 静默启动](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-双板-robot-静默启动)在 fcfa670 的 SRAM Debug 和 Release 各 16 组通过。#14–#16 真实通信与负载保护另验。

异步 UART 在 IRQ 入口检查 UE、RE 和[接收中断使能位](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-异步-uart-接收中断丢失)，失效时废弃旧队列并报告硬件断流。[无 IRQ 时](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-无中断时读取接收队列)双板在下一次 drain 入口检查 NVIC、接收配置及时间基准。线路静默仍依赖消费者超时保护。双板 Host 与 [RE 丢失实测](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-异步-uart-接收器失效)通过。MC02 重启后允许新的 IDLE 事件。[TIM23 更新中断停用](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-mc02-异步-uart-时间基准)期间触发 UART5 IRQ 的故障恢复已实测。

[同步 UART](../development/HARDWARE_ACCEPTANCE.md#2026-12-25-同步-uart-方向丢失)双板 USART 失效后拒绝字节并可释放重建。MC02 另验证接收关闭时缓冲不变。未确认线侧交付。

[双板电机反馈](../development/HARDWARE_ACCEPTANCE.md#2026-12-25-公共输入与电机反馈)由 L6 静态任务调用 L3 CAN 绑定、L4 DJI 解码与 L5 通用控制。两板内环回均覆盖反馈中断、零输出与显式再使能。真实电机和 #15 线侧验收仍待测。

[ADC 短暂停](../development/HARDWARE_ACCEPTANCE.md#2026-12-25-adc-短暂停与使能)期间 L6 示例拒绝新的 PWM 使能，双板在外部负载隔离条件下实测通过。

[CAN 意外初始化](../development/HARDWARE_ACCEPTANCE.md#2026-12-25-can-意外进入初始化模式)双板 L3 已识别运行中 INIT 并进入故障隔离。Host 和双板内部环回覆盖未入控制器的票据撤销。

[CAN1 内部环回与发送确认](../development/HARDWARE_ACCEPTANCE.md#2026-12-25-can1-内部环回与发送确认)覆盖双板 FIFO 溢出恢复、过滤和撤销竞态。参考应用迟到确认失能已由 Host 验证，线侧仍待验。

[Topic 到期失能](../development/HARDWARE_ACCEPTANCE.md#2026-12-25-topic-到期失能)通过双板 Release SRAM 通知注入，覆盖 L6 示例与 Topic、Daemon、安全运行时联动。

[P4 失效实测](../development/HARDWARE_ACCEPTANCE.md#2026-12-24-p4-接收器丢失与双板-uart-故障注入)覆盖 MC02 异步 RS485 接收失效、隔离及重启，双板 UART 失钟后恢复，MC02 CAN 静默启动。#14–#16 对端未测。

5027052 的 L4 BMI088 → Topic → L5 倾角 → L6 Robot 已验证 Board C Flash 和 MC02 SRAM Debug/Release。MC02 新版 Flash 与真实动态精度待测。[实测范围](../development/HARDWARE_ACCEPTANCE.md#2026-12-24-双板倾角失效修复实测)

[6fc0eb2 实测](../development/HARDWARE_ACCEPTANCE.md#2026-12-24-pid-降额与组合应用)覆盖 L4 BMI088、L5 姿态与 L6 Robot 的双板静默运行及外置 PI 固定输入。MC02 Release 严格同时间戳、同序号 0/12，未证实同代快照。仅 Board C 完成本候选独立 CAN 台架静默检查。

MC02 UART5 与 P4 USART2 双接收口同时启用，P4 释放再启动期间 UART5 代次不变。未接入真实数据源。[共存实测](../development/HARDWARE_ACCEPTANCE.md#2026-12-24-mc02-uart5-与-p4-接收共存)

L6 外置应用经 ADC、Topic、应用安全状态和板载 PWM 完成暂停、恢复及显式重新使能，双板 Debug/Release 各 7/7。[实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-24-双板外置应用-20-ms)

MC02 独立 DMA 台架 `a55bc1a` 开启 D-Cache，双配置各 16/16 组快照一致。Debug 两组发布晚于采样 1 ms。[原始结果与限制](../development/HARDWARE_ACCEPTANCE.md#2026-12-24-mc02-dma-开启缓存)

MC02 SPI2 DMA `6d82e83` 的 Flash Debug/Release 分别完成 16/16 组不停机取样与原镜像恢复。D-Cache 关闭。 [实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-15-mc02-dma-不停机快照)

双板 L6 外置 ADC→Topic→PWM Release `249b29f` 首样本屏蔽提前使能、超时失能和显式恢复通过。外部负载待验。 [实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-15-首个-adc-样本与提前使能)

2026-12-15，PR #224 `852720b1a15c38947560e96bb26d65d2c2d3cc0e` 已合入 `develop` `860e70228ec36cab40ef15794db4df833d75e69f`。外置应用对公共 SPI 的正常申请和释放在 Board C 与 DM-MC02 Release 外置 SPI ID 应用上完成实板验证。两板均通过写前双读、候选 Verify、32/32 次 `0x0f` 读取、任务计时推进、零核心故障和原镜像恢复。片选准备失败及释放失败由 Host 注入覆盖。合并后独立技术复核通过。该项为 **IMPLEMENTED · SOFTWARE VERIFIED · INDEPENDENTLY REVIEWED · INTEGRATED · HARDWARE VERIFIED**，不覆盖动态 BMI088、真实通信对端或外部负载。 [实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-15-pr-224-双板-spi-资源所有权实板验收)

2026-12-14，当前 RC 的双板 ADC→Topic→PWM 外置 Release 完成板载负载下七个检查点和原镜像恢复。公共组件、应用状态及安全接口由同一应用源码消费。外部负载安全、ADC 标定与波形保持待验。 [实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-14-rc-fc9fc11-adc-topic-pwm-安全链)

2026-12-14，RC `fc9fc11` 双板 Robot＋BMI088 Debug/Release 从 Flash 启动、板载传感器消费、执行器隔离下的静默失能、原镜像恢复均通过。四种配置各 12/12 组核心安全状态通过。真实输入、线侧、外部负载与独立换手待验。 [实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-14-rc-fc9fc11-双板-robot-与-bmi088)

2026-12-14，双板外置 CAN Release 实测静默启停、TX 输出释放及原镜像恢复。修订后的 P4 RX Release 完成正常启停和回退。隔离错误分支由 Host 注入覆盖。线侧通信和物理故障恢复仍待验。 [实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-14-双板外置-can-release-与-p4-隔离修复)

2026-12-14，双板 UART RX 外置示例 Debug/Release 和 DM-MC02 P4 RX-only Release 已通过无对端的 Flash 启停及原镜像恢复。两板 UART 真实流量、CAN 线侧及 P4 方向周转继续等待对端和波形证据。 [实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-14-双板外置-uart-rx-与-dm-mc02-p4-rs485-启停)

2026-12-14 Board C INFRA Release 补齐 RC `5a46dad` 的任务超预算、TIM7 ISR 诊断积压、IWDG 复位与恢复实板证据。外部 UART 日志和实际负载安全验证仍待采证。 [现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-14-board-c-rc-5a46dad-诊断负载isr-积压与看门狗复位)

2026-12-14 DM-MC02 INFRA Release 补齐 RC `5a46dad` 的任务超预算、TIM23 ISR 诊断积压和恢复实板证据。 [MC02 现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-14-dm-mc02-rc-5a46dad-诊断负载与-isr-积压)

2026-12-14 Board C 当前 RC `5a46dad` 的 Robot＋BMI088 Debug/Release 已取得板载传感器消费和静默失能实板证据，原镜像回退通过。真实通信、实际负载和独立换手仍按原判据验收。 [现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-14-board-c-rc-5a46dad-robot-bmi088-debugrelease-实板复验)

2026-12-14 当前候选 `5a46dad`。DM-MC02 Robot＋BMI088 Release 从 Flash 启动并通过 12/12 组运行态采样，包括 BMI088 新鲜数据、RTOS 推进及执行器隔离条件下的静默失能。恢复原镜像已整扇区对账。Debug 与已测 HEX 逐字节一致。真实 UART/CAN/P4 RS485、实际负载和独立队员换手保持待验。以下日期化记录对应各自镜像。 [板端证据](../development/HARDWARE_ACCEPTANCE.md#2026-12-14-dm-mc02-rc-5a46dad-robot-bmi088-release-与回退)

状态更新 · 2026-12-11。最新远端 `develop` 为 `0301ab3f6d2dc4b4cf3e392dd6018efaafc526a6`，PR #161 合并后的 Actions 正在运行 `48748615262`。精确源码包 `RM-EC-develop-0301ab3.zip` 已生成并完成 manifest/提交绑定校验，ZIP SHA-256 为 `BD54FD181DC6888CA06DD7B8199154497C57C0FA810CC2CDCC1D451E6CC70350`。当前 shell 缺少本地 MSVC 编译器，空目录 Host 复建尚未完成，故不将归档标为本地复建 PASS。固件内容仍绑定已验证的 RC `8335026138da018ef9d9cd88a3fb6f5accfe99e7`。Issue #18 已关闭，Board C 身份与 S0/S1 只读预检完成，MC02 Topic/Daemon Debug/Release 为 PASS WITH CONDITIONS，CMSIS-DAP 错帧物理来源仍 UNKNOWN。UART/CAN/RS485 真实对端、当前 Robot Release 运行态、独立开发者换手和正式发布仍 **HARDWARE VERIFICATION PENDING / NOT TESTED**。

2026-12-03 新现场证据见[双板现场窗口](../development/HARDWARE_ACCEPTANCE.md#2026-12-03-双板现场窗口)。Board C 的当前 `develop` Robot Release 已写入并完成同一路径整扇区内容对账，静默启动、HAL/RTOS 时基和 Robot 任务推进通过。DM-MC02 的通过项限于既有普通 RTOS 镜像的只读匹配和时基推进。当前双板真实输入、线侧和应用行为继续分项验收。

2026-12-04 完成 Board C `303b77c` Robot 静默 Debug/Release 的写入、全扇区读回、运行和恢复。DM-MC02 在历史普通 RTOS Debug 上通过非破坏性镜像及运行状态复核。当前真实外设与通信对端仍按对应候选执行。 [本轮板端证据](../development/HARDWARE_ACCEPTANCE.md#2026-12-04-双板运行与-flash-复核)

2026-12-10 Board C 的 `ba2d995` 双任务 Topic/Daemon 外置应用 Debug/Release 已完成现场运行、超时/恢复采样、Sector 0 候选读回及原扇区恢复，结果 PASS WITH CONDITIONS；供电电压未记录，Debug GDB 采样发生一次可恢复 CMSIS-DAP 计数异常。该结果不提升 UART/CAN/RS485 或整车验收状态。MC02 后续候选另见本日 Topic/Daemon Debug/Release 实板记录。Issue #18 已关闭。

2026-12-10 MC02 `979a11d` Robot Debug 启动，CAN 为 RUNNING/SILENT，Robot 任务推进 383 周期，arm=0 且输入 inhibit。Debug 写后整扇区匹配。referee RX 出现 58 gaps、末次 framing reason 与分类计数不一致，原因 UNKNOWN。Robot Release 写入时 Horco 失去 CMSIS-DAP 通讯，Verify 和读回未完成，Flash/核心状态 UNKNOWN；恢复工作包因该链路问题 BLOCKED，证据见[MC02 Robot 记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-10-mc02-robot-debugrelease-启动试次)。Issue #18 保持 CLOSED。

板端栏引用指定历史镜像或本轮读回。Host 表示对应合同或替身测试，ARM 表示代码编译链接，集成说明实际消费者。实板结果按配置和实测范围继承。`out/` 证据路径相对于仓库根。

| 层和能力 | 接口与实现 | Host | DM-MC02 ARM、集成与板端 | Board C ARM、集成与板端 |
|---|---|---|---|---|
| Core 启动、错误、时间 | `components/system/rmec_{system,board,time,error}.h` 与同名实现，两板 `main.c` 和 RTOS 入口 | 生命周期、回绕、并发、Core/BSP/L6 依赖和反向链接替身 | 裸机与 FreeRTOS 启动，已登记 RTOS 镜像使用应用回调与运行时门禁。ARM 构建拒绝调试参数换序。System Core 不引入平台头文件；Robot 链接检查覆盖 BSP 不依赖 L6、外设后端无直接 BSP 符号引用 | 裸机与 FreeRTOS 启动，已登记 RTOS 镜像使用应用回调与运行时门禁。ARM 构建拒绝优化参数换序。System Core 不引入平台头文件；Robot 链接检查覆盖 BSP 不依赖 L6、外设后端无直接 BSP 符号引用；历史双时基、暂停恢复、ISR 检查通过 |
| GPIO | `rmec_gpio.h`，`stm32h7_gpio.c`、`stm32f407_board_io.c` 与板级绑定 | 公共接口、H723 寄存器替身 | 板级按键，GPIO V1 候选，Phase 08.3 | PA0 候选和普通板级状态，Phase 14 启动电平，切换待验 |
| UART | 同步 `rmec_uart.h` 和异步 `rmec_uart_async.h`，BSP 注入端口与 profile | 公共状态机、两板后端、初次启动失败及运行时恢复、陈旧输入拒绝 | Robot 异步 DBUS/裁判 RX。默认和 921600 配置构建通过。线侧 **NOT TESTED** | Robot 异步 DBUS/裁判 RX。TIM7 启动及故障恢复有 Host 回归。线侧 **NOT TESTED** |
| SPI | `rmec_spi.h`，H723 SPI2 与 F407 SPI1 后端 | 通用传输、F407 资源替身、MC02 SPI2 DMA 中止和重试 | MC02 实板 SRAM 轮询与修复后 DMA 获得连续新鲜 BMI088 样本，DMA 覆盖 D-Cache 开关。#179 修复后 Flash Debug 也取得稳定新鲜样本。Flash Release 暴露 SPI2 复位后首笔 CFG1 写入丢失 MBR，修复后 3/3 次无断点启动获得新鲜样本。实物故障恢复、线侧波形及安装轴标定待验。 [现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-13-dm-mc02-spi2-dma-release-复位时序复验) | BMI088 正常示例和历史双片选实测 |
| I2C | `rmec_i2c.h`，`stm32h7_i2c.c`、`stm32f407_i2c.c` | 状态机、后端恢复 | I2C1 选配，裸机和 RTOS Host 覆盖组合读超时、重建及 I2C2 隔离，外置 L6 `03260e5` Release I2C1 启停 5/5。新增线侧 **NOT TESTED**。I2C2 外接 VL53L0X 历史有测距和恢复 | I2C3 绑定 IST8310。RC `79a0895` 在裸机完成 1000 次 ID 读取、16 组采样、NACK 与短超时重建。RTOS 传感器任务在 NACK 后继续采样并释放。 [现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-14-board-c-板载-ist8310-与-i2c3-恢复)外置 L6 `03260e5` Release I2C3 启停 5/5。 [现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-11-双板外置-l6-i2c-启停) |
| PWM | `rmec_pwm.h`，H723 PWM 后端、F407 板级 I/O 后端 | 公共接口、H723 定时计算、Board C 真实 RGB 调用与部分资源释放 | TIM12 CH2 蜂鸣器候选运行，直接波形待验。TIM2 独立候选有历史波形 | TIM5 CH1/CH2/CH3 接蓝、绿、红。独立裸机 RGB 和 Sensor 任务共用 PWM V1 观察入口，Debug/Release 均构建通过。波形 **NOT TESTED** |
| Timer | `rmec_time.h` 和两板专用 Tick、UART/PWM 定时后端 | 时间回绕与上下文 | RTOS SysTick、HAL TIM23、UART V1 私有 TIM5、PWM TIM12 各有所有者 | RTOS SysTick、HAL TIM7 和 PWM TIM5 各有所有者。UART V1 借用 HAL Tick 的读时接口 |
| ADC | `rmec_adc.h`、两板 ADC 后端与 `RMEC_ADC_BENCH` 的 `rmec_adc_observe` | 换算、MC02 ADC12 资源清理、真实观察入口超时重试和外部占用 | ADC1 观察入口在启动超时后重试一次。Host 验证 ADC12 释放再获取、模拟引脚初始化和双通道采样。`de08c07` 实板启动与末轮 PC4/PA5 转换通过。外部电压响应、标定和故障恢复待验。 [现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-13-dm-mc02-adc1-双通道转换) | 观察入口单次启动。PF10、温度通道和 VREFINT 有历史采样，物理标定待验 |
| Classic CAN | `rmec_can.h`、`rmec_can_rx.h` 与 `rmec_can_instance.h`，两板实例后端 | 过滤、溢出、bus-off 检测、批次时效、应用组帧和台架故障后积压丢弃 | FDCAN1 经典帧接入 Robot/台架/静默监听，三个入口共用接收时效合同。RC `84287c4` 的内部静默环回 16/16，31 ms 回到静默，真实总线、ACK、对端、Bus-Off 与恢复待验。 [实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-14-dm-mc02-rc-84287c4-can-控制器静默内环回) | `ba2d995` 公共 CAN instance 默认 SILENT，命令 2 切到 bxCAN internal silent-loopback 16/16，API 状态和错误为 PASS。S0/S1 候选读回匹配；恢复工具 Verify 返回 0。恢复后完整扇区读回遇到 Horco DAP 失败，完整试次 PARTIAL/BLOCKED。物理 CAN 总线 NOT TESTED |
| RS485 | `rmec_rs485_port.h`、`rmec_rs485_rx.h`、`rmec_rs485_async.h`、MC02 USART2 后端及板级绑定 | V1/异步 claim 互斥、TXE/TC 超时回滚、字节预算与断流恢复 | BSP 持有 P4 绑定及 V1 端口，V1 与异步实例共享 USART2 资源。异步只收／应答工装已集成，默认只收。方向、周转和对端 **NOT TESTED** | 无内建端口 |
| Motor | `rmec_motor.h`、`rmec_dji_motor.h`、`rmec_dm_motor.h` 和自定义后端示例 | 轴能力、反馈、量程、DJI 组适配与安全帧、通用 Motor Supervision | Robot 通过 L4 DJI 组适配路由反馈并编码控制/安全帧。实现提交 Host 155/155、双板 Robot ARM Debug/Release 及 921600 Release 5/5、PR Actions 29/29，独立审查 APPROVE；PR #69 已合入 `develop` `70c41a5`。线侧取消、周期和栈余量待验 | 同一 Robot 和 DJI 组适配源码，Debug/Release 构建通过。Motor 真实对端及失联恢复 **HARDWARE VERIFICATION PENDING**；Issue #18 已关闭，不限制候选部署 |
| 达妙只收监听 | `application/can_bench/dm_listen.c` 复用通用 Motor Supervision | 精确过滤、在线反馈、普通空 FIFO、超时、旧批次拒绝与恢复 | 两板各有只收 Debug/Release 配置。MC02 启动只对 FDCAN 配置前的 HSE 等待超时重试。真实对端待验 | 相同监督与反馈入口。真实对端待验 |
| IMU、磁力计、距离 | `rmec_imu.h`、`rmec_bmi088.h`、`rmec_ist8310.h`、`rmec_vl53l0x.h` | 协议、轴向/时效、故障恢复 | BMI088 两板共用，Phase 14 实测。VL53L0X I2C2 历史 10 轮启停与近远对照 | BMI088 历史实测，后续 IMU 连续窗口。IST8310 历史实测 |
| 输入协议与算法 | `rmec_dbus.h`、`rmec_referee.h`、PID/Filter/CRC 头文件 | CRC、断流、积压、回绕、控制计算 | Robot 消费 DBUS 和 Referee，921600 构建。真实 UART 对端待验 | 同一解析和算法。真实 UART 对端待验 |
| 服务与诊断 | `rmec_services.h`、`rmec_task_registry.h`、`rmec_diagnostics.h`、Message/Topic/Daemon 与 RTOS 通知。任务可独立上报和恢复故障，中断队列按需接入 | 多订阅、失联、静态服务、诊断与计数饱和；Robot deadline fault 恢复时输出累计次数和末次故障时刻 | 当前 `979a11d` MC02 Topic/Daemon Debug/Release 已在 H723 运行，双消费者均读到 11、检测 STALE 并恢复到 29，错误计数为零。供电数值沿用 2026-12-08 现场测量，本轮未重测 | `ba2d995` 双任务 Topic/Daemon 外置应用 Debug/Release 现场运行、状态转换和恢复计数 PASS WITH CONDITIONS；供电电压未记录。UART/CAN/RS485 另行验收 |
| Robot Application Framework State/Safety | `robots/framework/rmec_application_runtime.h` 的状态、故障原因、输出权限和应用显式恢复接口 | Host 184/184，覆盖状态转换、原因保留、输出动作失败锁存和显式恢复 | `dbe1fa5` 的周期应用 Debug/Release 实板各观测 11 轮合成输入超时、失能和显式恢复，PASS WITH CONDITIONS | `dbe1fa5` 的周期应用 Debug/Release 同样各观测 11 轮，PASS WITH CONDITIONS。两板实际负载、物理输出和独立换手待验。 [现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-11-双板-l6-周期应用运行及恢复) |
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


2026-12-29 · PR #293 ADC startup fault and PWM release path completed Board C and MC02 board-local Debug/Release and resource-conflict trials. Flash write, Verify, full readback, runtime guard state, and restore evidence are recorded in `docs/development/HARDWARE_ACCEPTANCE.md`. Board-local state path is HARDWARE VERIFIED. External waveform, load, and protocol-peer behavior remain HARDWARE VERIFICATION PENDING.
