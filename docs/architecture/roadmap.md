# RM-EC 实施路线

| 顺序 | 输入与交付 | 验收条件 |
|---|---|---|
| 1 双板应用入口 · 软件通过 | 使用现有 BSP、Core、Components、Middleware、轮式装配，独立 Robot Debug/Release 和启动符号 | 两板 Host 回归与 ARM 矩阵，校验入口、镜像名、默认静默和资源冲突，原台架及达妙监听继续构建 |
| 2 两板启动与通信 · 部分完成 | MC02 已核对普通镜像。RS485 公共字节端口、协议回调和只接收候选已编译，原 Classic CAN 路径保留 | Board C 的 Horco 只读和候选恢复预期已核验。2026-12-03 Board C CAN Debug/Release 控制器内环回各 16/16 并恢复静默；外部 CAN ACK、真实 UART 输入和 MC02 RS485 仍等待现场对端与采样链路。MC02 新镜像受 #18 门禁约束 |
| 3 设备与中间件 | 复用 Motor、IMU、协议解析、消息、诊断和服务。订立各用户的所有权、时标、单位与故障状态 | 至少两板共享的实际消费者可端到端运行。针对选定设备覆盖初始化、失联、释放和恢复 |
| 4 外设剩余覆盖 | 按实际设备需求补 UART RX/TX、PWM/Timer、GPIO、ADC、I2C1 及 DMA 等。逐项校验板卡网络、时钟、IRQ 与端点 | Host 合同与双板相关 Debug/Release，加真实传输、量测或带对端的记录。历史证据按覆盖范围沿用 |
| 5 轮式实机 | 使用已核对的 CAN、电机、遥控和裁判配置以及真实车型装配 | 反馈、指令、功率、失联、零输出与恢复可用数据关联。按现场设备复核调度、低速和定位 |
| 6 交付 | 维护架构、接口索引、移植指南、测试记录、源码清单和已知限制 | 干净源码可复建，双板证据按版本追溯，团队成员可由正常入口完成开发与验证 |

## 五阶段与六项交付映射

2026-12-03 现场进展。Board C 的 `develop` Robot Release 已写入，完整扇区读回和静默启动通过。编程会话的传输异常仍待独立链路复核，Phase 2/4 的当前真实应用和通信验收仍待执行。DM-MC02 只读确认普通 RTOS 镜像与归档一致、双时基推进，该次为只读验证，当前写入准入见[阻塞记录](../development/BLOCKERS.md)。见[双板现场窗口](../development/HARDWARE_ACCEPTANCE.md#2026-12-03-双板现场窗口)。

五阶段路线来自原始方案，六项交付是本仓库当前的验收拆分。阶段映射交叉覆盖，不代表前一阶段已经达到发布成熟度。

| 原始阶段 | 对应六项交付 | IMPLEMENTED | SOFTWARE VERIFIED | INDEPENDENTLY REVIEWED | INTEGRATED | HARDWARE VERIFIED | RELEASED | 尚未满足的阶段退出条件 |
|---|---|---|---|---|---|---|---|---|
| Phase 1 · 工程基础 | 1、6 | PARTIAL。F407/H723 工程和工作流已建立，G431 板级接入未开始 | PASS for Board C / DM-MC02 Host 与 ARM presets | PASS。CI、构建和提交流程有实际审查 | PASS 到 `develop` | PARTIAL。Board C 有历史调试与恢复证据，当前换手验收未做 | NO | Board C 与 DM-MC02 从同一源码包完成队员换手、调试与回退演练。原阶段另要求选定 G431 板卡后完成干净构建。版本发布按既有门禁选 Tag。 |
| Phase 2 · 基础设施 | 1、2、4 | PARTIAL。System Core、两板 RTOS、UART/CAN/SPI/I2C/PWM/ADC/RS485 已实现，通用 Timer 和完整日志出口仍有余项 | PASS for registered Host/ARM profiles and dependency gates | PASS。#17 由 PR #60 收敛并合入 | PASS 到 `develop` | PARTIAL。部分 Board C 外设有历史实测。当前通信线侧仍 NOT TESTED，MC02 新镜像写入 BLOCKED | NO | 完成两板当前候选的真实通信、外设与故障恢复采证。 |
| Phase 3 · 核心模块 | 3、4 | PARTIAL。Motor、算法、IMU、DBUS、裁判、Message Center 与监督已有实现，DJI L4 组适配及第二个监督消费者处于候选 | `develop` 既有功能与 #69/#70 组合的本地 Host/ARM 验证通过。#69 同 SHA Actions 29/29，#70 Actions 作业未分配 runner | #69 `eef61a8`、#70 `9c549f4` 的独立内容复审通过，团队审查待完成 | 既有功能已进入 `develop`，#69/#70 未合入 | **HARDWARE VERIFICATION PENDING**。C620/M3508、BMI088 有历史证据，当前全链路未复测 | NO | 完成同 SHA CI 和团队审查。合入后按实际设备核验协议、量纲、失联、恢复和输出安全。 |
| Phase 4 · 机器人应用 | 1、5 | PARTIAL。当前为双板轮式 Robot 示例，完整车型应用待接入 | PASS。当前轮式 Robot Debug/Release、周期、输入恢复与输出安全回归通过 | PASS。相关启动、UART 和监督变更已独立审查 | PASS 到 `develop`。两板使用同一轮式业务与装配入口 | NOT TESTED。真实遥控、裁判、CAN 电机及整车运动未按当前固件完成联验 | NO | 交付项 5 验收轮式实车的反馈、输出、断线停车、恢复和重新使能。原阶段的云台、发射机构、电容、Robot Command、视觉通信及功率管理由工作包 7 跟踪，按实际车型物料与配置分别验收接口、故障恢复及整机行为。 |
| Phase 5 · 工程化提升 | 2–6 | PARTIAL。Host/CI、源码清单、台架、诊断和构建门禁已建设 | PASS。对应 SHA 的 CI 与干净源码复建已归档 | PASS。PR #60 已获独立 APPROVE | PASS 到 `develop` | PARTIAL。2026-11-28 的 Board C 台架覆盖静默内环回、ADC 采样和 I2C 地址 NACK 恢复。2026-12-03 Board C CAN Debug/Release 内环回各通过 16/16，外部通信待验 | NO | 基于最终候选 `develop` 重建发布源码包，归档候选哈希、限制和恢复件，完成真实台架与团队交接。 |

### 六项交付状态

| 交付 | 当前状态 | 退出判据与后续条件 |
|---|---|---|
| 1 双板应用入口 | 软件 PASS，已集成，实板 PARTIAL | 两板 Robot Debug/Release、入口、默认静默与启动门禁通过。Board C 的 `216eed9` 静默 Debug 和 Release 已实测。真实输入和总线仍需按 #14–#16 验收。 |
| 2 两板启动与通信 | 软件 PASS，实板 PARTIAL | CAN、异步 UART、V1 兼容和 MC02 RS485 候选均已集成。真实对端、持续通信、错误及恢复仍 NOT TESTED。 |
| 3 设备与中间件 | 软件 PASS，硬件 PARTIAL | 已接入 Robot 输入、Topic/Daemon、CAN Motor、Motor Supervision 和独立 BMI088 运行时示例。#69/#70 的两种协议消费者组合通过本地回归，待团队审查和同 SHA CI。 |
| 4 外设剩余覆盖 | 部分软件 PASS | SPI2 DMA、I2C、ADC、PWM 等有实现和专项回归。具体物理信号、DMA 线侧数据与定时资源仍分项验收。 |
| 5 轮式实机 | 软件通过，实机 NOT TESTED | 当前正式镜像仍默认静默。真实车体、执行器、输入信号和停车/恢复链尚未以同一固件版本联验。 |
| 6 交付 | 进行中 | 系统候选 `fba6c58` 的干净源码离线复建通过 Host 182/182、ARM 34/34。源码、配置及镜像摘要见[交接台账](../development/project-status.md)。正式发布仍需锁定 `develop` 候选，完成双板实板和团队换手。 |

## 双板验收证据与当前候选

| 阶段 | 已有板端证据 | 当前候选状态与验收条件 |
|---|---|---|
| RGB PWM | Board C `9ab49ca` 独立 Debug/Release 通过 TIM5 三路配置、引脚释放与回退核验 | 交付项 4 的频率、占空比及启停波形纳入[集中示波器验收](../development/HARDWARE_ACCEPTANCE.md#rgb-示波器验收卡) |
| 调试与备份 | 两板用各自的 Horco 核验目标身份。Board C 的 S0–S2 和 MC02 的 S0/S1 分别完成双读。MC02 S0 匹配可信归档与从恢复 HEX 重建的整扇区 | MC02 按 #18 的 Horco 单工具路径准入。首次写入待记录实测供电、测点与执行器隔离。 [当前阻塞记录](../development/BLOCKERS.md) |
| 正式固件 | 2026-11-28 的 Board C Robot Debug/Release 候选静默启动通过，并验证当次普通固件和两个受影响扇区的恢复 | Board C `303b77c` 静默 Debug/Release 启动与回退 **PASS**。两板真实输入与完整闭环 **HARDWARE VERIFICATION PENDING**。MC02 新镜像写入依赖 #18 |
| Components | 2026-12-04 Board C `216eed9` 静默 Robot／BMI088 Debug/Release 的启动和持续采样实测 PASS。板载 ADC 有历史实测，I2C3 地址 NACK 恢复在同载荷的 `303b77c` 传感器 Debug/Release 获证据复核 | MC02 新候选、Board C 姿态夹具及当前候选故障恢复待实板验收 |
| Middleware | 2026-11-28 的 Board C 验收候选完成 bxCAN 静默内环回 128/128 | Board C 当前 Debug/Release 的 bxCAN 控制器内环回各通过 16/16。双板 CAN 外部线路和 MC02 P4 RS485 仍 **NOT TESTED**。隔离总线采 CAN 帧、ACK 和实际故障恢复，P4 需要真实对端与差分采样 |
| Applications | 当前轮式整车输入及执行链 **NOT TESTED** | 按交付项 5 接入真实遥控、裁判、执行器及整车配置后逐项验收 |

现场证据按[集中硬件验收](../development/HARDWARE_ACCEPTANCE.md)收集，限制及继续推进范围见[阻塞记录](../development/BLOCKERS.md)。各步骤完成后更新[能力矩阵](capability-matrix.md)、[差距分析](architecture-gap-analysis.md)和[执行日志](execution-log.md)。其他板卡在获得目标和板级原始资料后按相同流程接入。
