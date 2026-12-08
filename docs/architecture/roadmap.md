# RM-EC 实施路线

| 顺序 | 输入与交付 | 验收条件 |
|---|---|---|
| 1 双板应用入口 · 软件通过 | 使用现有 BSP、Core、Components、Middleware、轮式装配，独立 Robot Debug/Release 和启动符号 | 两板 Host 回归与 ARM 矩阵，校验入口、镜像名、默认静默和资源冲突，原台架及达妙监听继续构建 |
| 2 两板启动与通信 · 部分完成 | MC02 已核对普通镜像。RS485 公共字节端口、协议回调和只接收候选已编译，原 Classic CAN 路径保留 | Board C 的 Horco 只读和候选恢复预期已核验。两板 UART 与 CAN 及 MC02 RS485 等待真实输入、对端与采样链路。MC02 新镜像受 #18 门禁约束 |
| 3 设备与中间件 | 复用 Motor、IMU、协议解析、消息、诊断和服务。订立各用户的所有权、时标、单位与故障状态 | 至少两板共享的实际消费者可端到端运行。针对选定设备覆盖初始化、失联、释放和恢复 |
| 4 外设剩余覆盖 | 按实际设备需求补 UART RX/TX、PWM/Timer、GPIO、ADC、I2C1 及 DMA 等。逐项校验板卡网络、时钟、IRQ 与端点 | Host 合同与双板相关 Debug/Release，加真实传输、量测或带对端的记录。历史证据按覆盖范围沿用 |
| 5 轮式实机 | 使用已核对的 CAN、电机、遥控和裁判配置以及真实车型装配 | 反馈、指令、功率、失联、零输出与恢复可用数据关联。按现场设备复核调度、低速和定位 |
| 6 交付 | 维护架构、接口索引、移植指南、测试记录、源码清单和已知限制 | 干净源码可复建，双板证据按版本追溯，团队成员可由正常入口完成开发与验证 |

## 五阶段与六项交付映射

五阶段路线来自原始方案，六项交付是本仓库当前的验收拆分。阶段映射交叉覆盖，不代表前一阶段已经达到发布成熟度。

| 原始阶段 | 对应六项交付 | IMPLEMENTED | SOFTWARE VERIFIED | INDEPENDENTLY REVIEWED | INTEGRATED | HARDWARE VERIFIED | RELEASED | 尚未满足的阶段退出条件 |
|---|---|---|---|---|---|---|---|---|
| Phase 1 · 工程基础 | 1、6 | PARTIAL。F407/H723 工程和工作流已建立，G431 板级接入未开始 | PASS for Board C / DM-MC02 Host 与 ARM presets | PASS。CI、构建和提交流程有实际审查 | PASS 到 `develop` | PARTIAL。Board C 有历史调试与恢复证据，当前换手验收未做 | NO | Board C 与 DM-MC02 从同一源码包完成队员换手、调试与回退演练。原阶段另要求选定 G431 板卡后完成干净构建。版本发布按既有门禁选 Tag。 |
| Phase 2 · 基础设施 | 1、2、4 | PARTIAL。System Core、两板 RTOS、UART/CAN/SPI/I2C/PWM/ADC/RS485 已实现，通用 Timer 和完整日志出口仍有余项 | PASS for registered Host/ARM profiles and dependency gates | PASS。#17 由 PR #60 收敛并合入 | PASS 到 `develop` | PARTIAL。部分 Board C 外设有历史实测。当前通信线侧仍 NOT TESTED。MC02 S0/S1 只读归档已 PASS；新候选写入须逐次满足 Issue #18 的目标、保护、涉写完整扇区备份与恢复条件 | NO | 完成两板当前候选的真实通信、外设与故障恢复采证。 |
| Phase 3 · 核心模块 | 3、4 | PARTIAL。当前选定 Motor、算法、IMU、DBUS、裁判、Message Center 与监督服务已实现 | PASS。当前组件和调用链有 Host/ARM 回归 | PASS。主要模块及集成 PR 已审 | PASS 到 `develop`。Robot 使用遥控/裁判、Topic/Daemon、DJI CAN 与反馈监督 | PARTIAL。C620/M3508、BMI088 等有历史证据，当前全链路未完成复测 | NO | 对实际选用设备核验协议、量纲、失联、恢复和状态输出。 |
| Phase 4 · 机器人应用 | 1、5 | PARTIAL。当前为双板轮式 Robot 示例，完整车型应用待接入 | PASS。当前轮式 Robot Debug/Release、周期、输入恢复与输出安全回归通过 | PASS。相关启动、UART 和监督变更已独立审查 | PASS 到 `develop`。两板使用同一轮式业务与装配入口 | NOT TESTED。真实遥控、裁判、CAN 电机及整车运动未按当前固件完成联验 | NO | 交付项 5 验收轮式实车的反馈、输出、断线停车、恢复和重新使能。原阶段的云台、发射机构、电容、Robot Command、视觉通信及功率管理由工作包 7 跟踪，按实际车型物料与配置分别验收接口、故障恢复及整机行为。 |
| Phase 5 · 工程化提升 | 2–6 | PARTIAL。Host/CI、源码清单、台架、诊断和构建门禁已建设 | PASS。对应 SHA 的 CI 与干净源码复建已归档 | PASS。PR #60 已获独立 APPROVE | PASS 到 `develop` | PARTIAL。2026-11-28 的 Board C 台架覆盖静默内环回、ADC 采样和 I2C 地址 NACK 恢复。当前通信候选尚未实测 | NO | 基于最终候选 `develop` 重建发布源码包，归档候选哈希、限制和恢复件，完成真实台架与团队交接。 |

### 六项交付状态

| 交付 | 当前状态 | 退出判据与后续条件 |
|---|---|---|
| 1 双板应用入口 | 软件 PASS，已集成 | 两板 Robot Debug/Release、入口、默认静默与启动门禁通过。正式实板行为仍需按 #14–#16 证据验收。 |
| 2 两板启动与通信 | 软件 PASS，实板 PARTIAL | CAN、异步 UART、V1 兼容和 MC02 RS485 候选均已集成。真实对端、持续通信、错误及恢复仍 NOT TESTED。 |
| 3 设备与中间件 | 软件 PASS，硬件 PARTIAL | 已接入 Robot 输入、Topic/Daemon、CAN Motor、Motor Supervision 和独立 BMI088 运行时示例。其余外设按真实消费者继续验证。 |
| 4 外设剩余覆盖 | 部分软件 PASS | SPI2 DMA、I2C、ADC、PWM 等有实现和专项回归。具体物理信号、DMA 线侧数据与定时资源仍分项验收。 |
| 5 轮式实机 | 软件通过，实机 NOT TESTED | 当前正式镜像仍默认静默。真实车体、执行器、输入信号和停车/恢复链尚未以同一固件版本联验。 |
| 6 交付 | 进行中 | 系统候选 `bf87d69` 的干净源码离线复建通过 Host 183/183、ARM 38/38。源码、配置及镜像摘要见[交接台账](../development/project-status.md)。正式发布仍需锁定 `develop` 候选，完成双板实板和团队换手。 |

## 双板验收证据与当前候选

| 阶段 | 已有板端证据 | 当前候选状态与验收条件 |
|---|---|---|
| 调试与备份 | Board C 的 COM11 Horco 取得 `0x100f6413`，Sector 0、1、2 各两份只读均与归档一致。MC02 Horco 历史复读匹配普通固件 | 2026-12-08 Horco S0/S1 双读和双盘归档 PASS。新镜像写入按 Issue #18 对本次目标、线束、保护状态、完整扇区备份、恢复件与写后核验逐项审查 |
| 正式固件 | 2026-11-28 的 Board C Robot Debug/Release 候选静默启动通过，并验证当次普通固件和两个受影响扇区的恢复 | 当前双板 Robot 候选 **NOT TESTED**，MC02 新镜像实测依赖 #18 |
| Components | 2026-11-28 的 Board C 独立设备候选覆盖 BMI088 连续 SPI 样本、板载 ADC 和 I2C3 地址 NACK 恢复 | 当前候选 **NOT TESTED**。按选用镜像记录启动、连续采样及恢复 |
| Middleware | 2026-11-28 的 Board C 验收候选完成 bxCAN 静默内环回 128/128 | 当前双板 CAN 和 MC02 P4 RS485 候选 **NOT TESTED**。隔离总线采 CAN 帧、ACK 和实际故障恢复，P4 需要真实对端与差分采样 |
| Applications | 当前轮式整车输入及执行链 **NOT TESTED** | 按交付项 5 接入真实遥控、裁判、执行器及整车配置后逐项验收 |

现场证据按[集中硬件验收](../development/HARDWARE_ACCEPTANCE.md)收集，限制及继续推进范围见[阻塞记录](../development/BLOCKERS.md)。各步骤完成后更新[能力矩阵](capability-matrix.md)、[差距分析](architecture-gap-analysis.md)和[执行日志](execution-log.md)。其他板卡在获得目标和板级原始资料后按相同流程接入。

## 2026-12-08 Robot Application Framework 交付盘点

本盘点绑定远端 `develop` `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71`，以及尚未集成的 PR #113 `cd5b6acaab7774ca9b86f975bfd5dcb8ba535ecf`、PR #114 `167be207186da77e8356553711f09246f344faf5`。两个 head 的 push 和 PR Actions 均成功，独立技术复审均为 **APPROVE**，团队正式批准待取得。外置双任务 Topic/Daemon 应用已通过双板 Debug/Release 软件验证，实际运行与换手仍待验。 [系统组合证据](../development/project-status.md#独立应用与系统候选)

| L6 能力 | 当前代码和实际消费者 | 状态与缺口 |
|---|---|---|
| 应用入口与生命周期 | `components/system/rmec_system.h` 的 `rmec_system_application_t` 以回调描述应用任务创建；两板 RTOS 入口向 System Core 交付应用描述符。PR #114 的 `robots/starter/application.c` 提供独立入口。 | **IMPLEMENTED**。starter 与默认 RTOS 应用配置有 Host/ARM 证据。两板 starter 实际启动仍 **HARDWARE VERIFICATION PENDING**。 |
| Robot Configuration | `robots/wheeled/assembly.c` 注入板级 CAN、UART/DBUS 端口及轮式应用参数。PR #114 允许通过 `RMEC_APPLICATION_SOURCE` 选择独立应用，并使用隔离构建目录。 | 轮式配置和双板构建已验证。模板说明如何选择公开组件、配置设备并构建；队员独立换手尚未完成。 |
| 公共组件装配 | 轮式应用使用 DBUS、裁判、DJI Motor、Motor Supervision 和控制接口。BMI088 示例是另一独立应用消费者。 | 多个软件消费者与双板构建已存在。当前版本的实物输入及设备联验仍待完成。 |
| Tasks 与周期 | Robot 与 starter 分别由应用回调创建静态 FreeRTOS 任务。starter 每 100 ms 发布并读取 Topic 消息。 | Host/ARM 和 GDB 启动参数验证已有记录。starter 板端周期观察及队员调试待验。 |
| 应用 State 与 Safety | System Core 管理平台初始化、板卡就绪、Ready、Running、Error。轮式应用独立管理使能、输入时效、电机监督和故障恢复。 | 系统生命周期和参考应用安全逻辑已实现。通用层未提供独立的整机 State/Safety facade。先按公开服务和应用组合保持边界，遇到真实多消费者需求后再扩展，不增加无消费者的包装接口。 |
| Message/Event 与 Diagnostics | 轮式应用使用 Topic、Daemon、Logger、Motor Supervision；starter 消费 Topic；INFRA 诊断有独立运行时与 Host 回归。 | Topic、诊断的生产消费者已验证。独立 Event API 与 L6 组合的完整合同仍须对照原稿进一步确认。 |
| 模板与开发工作流 | PR #114 的 `robots/starter/README.md` 记录复制应用源、设置 `RMEC_APPLICATION_SOURCE`、选择板卡 preset、隔离构建和观察运行 tick。 | 模板构建、配置负例、descriptor 绑定门禁及干净源码重建有软件证据。实际板端启动、独立开发者操作回执尚未取得。 |
| 跨 MCU 与机器人复用 | starter 和轮式应用是不同消费者；同一 starter 源码为 F407/H723 分别配置构建。 | 软件复用证据已有。跨板现场运行与队员独立新建、修改应用仍待验。第二种完整车型业务不作为通用框架的验收前置条件。 |

当前 L6 可标记为入口、静态任务、轮式装配和 Topic 消费 **IMPLEMENTED**；对应 Host/ARM、配置门禁和构建 **SOFTWARE VERIFIED**；PR #113/#114 的上述 head 均 **INDEPENDENTLY REVIEWED**；两项 PR 均未 **INTEGRATED**；当前参考应用和 starter 的实物联验 **HARDWARE VERIFICATION PENDING**；尚未 **RELEASED**。实现和职责细节见[六层架构](overview.md)与[轮式参考应用](../../robots/wheeled/README.md)。
