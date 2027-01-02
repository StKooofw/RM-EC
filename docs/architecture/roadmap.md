# RM-EC 实施路线

2027-01-02 · 阶段 2 的 BSP 向阶段 4 的[外置应用](../../robots/starter/README.md#选择公共组件)提供四类既有资源。板卡 preset 决定实例，应用负责所有权、配置和失败处理。阶段 5 的独立验收仍需接手人创建自己的任务并提供源码和运行记录。

2027-01-02 · [#398 通信故障处理](../development/pr-dependencies.md#2027-01-02-双板输入与外置应用)将阶段 2 的故障状态传递到阶段 4 的台架或示例应用。CAN 故障必须恢复到新静默代次，MC02 P4 回显不拼接过期前缀，双板 UART 诊断按最后一次字节提交计时。阶段 5 仍分开签收独立换手和现场验收。

2027-01-02 · 阶段 2–4 的[双板串口](../development/uart-bench-validation.md)由 BSP 提供接收时钟与实例，外置应用通过公共 API 使用异步输入或轮询控制台。二者共用同一裁判串口，按镜像互斥。阶段 2 的[线路帧错误](../development/HARDWARE_ACCEPTANCE.md#a10bbbe-真实帧错误与新流恢复)已验证 MC02 隔离及恢复，仍缺独立计量。阶段 3 的[任务诊断接口](../../robots/starter/README.md#uart-诊断日志)支持独立上报和恢复。阶段 5 的[复建与换手](../development/project-status.md)按固定提交分开签收。

2027-01-01 · [五阶段交付快照](../development/project-status.md)区分软件换手与最终验收。阶段 2–4 的[双板 UART 示例](../development/HARDWARE_ACCEPTANCE.md#2027-01-01-双板-uart-诊断收发)已验证轮询发送与异步接收。阶段 5 的[原程序恢复](../development/HARDWARE_ACCEPTANCE.md#2027-01-01-mc02-原程序补写)已完成，#14 仍需真实输入和独立采集，独立接手人另行签收。

2026-12-30 · 当日 RC 为 `ce7f19ac23392dc3476e2dba75151a7212016e7a`，`develop` 合并后 CI 46/46。#322 栈区间保护与 #323 CAN 内环回换手任务已集成，标准 16 份 HEX 与 `725b85e` 逐字节一致。阶段 5 的 MC02 原程序恢复已通过，MC02 新候选运行、真实通信和独立换手仍另验。 [现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-29-mc02-robot-release-原程序恢复与持续运行)

2026-12-29 · 阶段 3–4 的 #14 已集成 #308，阶段 5 仍需真实 DBUS 断流与恢复。#17 软件验收已完成，关闭取决于正式发布和对应 CI。现场恢复、离线调查与独立换手按[交接快照](../development/project-status.md)分别推进。

2026-12-29 · #14 在 #303 的运行时故障隔离之后补齐时钟源恢复路径。[恢复中断](../development/HARDWARE_ACCEPTANCE.md#2026-12-29-mc02-免擦除恢复中断)已由后续完整读回和重启采样结案。真实对端及线侧采集仍待验。

2026-12-29 · #304 更正 MC02 Flash 恢复失败时序。中断当时为 UNKNOWN，后续以 12 月 29 日原程序恢复记录为准。

2026-12-29 · #303 的 MC02 UART 运行中 kernel mux 检查已集成，覆盖 USART1/UART5 的 IRQ 与 drain 路径。实板仍待验。

2026-12-29 · 阶段 3–4 的 #14 增加 MC02 接收中途时钟源偏离验收。真实对端和独立波形仍需另验。

2026-12-29 · 阶段 4–5 组件装配补齐 Board C [反馈过期边界](../development/HARDWARE_ACCEPTANCE.md#2026-12-29-board-c-反馈过期边界)。真实负载与独立换手仍单独验收。

2026-12-29 · 阶段 4–5 的 L6 公共组件组合已补测[Board C 电机反馈年龄](../development/HARDWARE_ACCEPTANCE.md#2026-12-29-board-c-电机反馈年龄)。MC02 与独立队员换手另验。

2026-12-29 · 阶段 3–4 的 #15 已完成 Board C CAN1 静默失钟与资源释放[板内实测](../development/HARDWARE_ACCEPTANCE.md#2026-12-29-board-c-can1-静默失钟)。MC02 另验，阶段 5 线侧验收保留。

2026-12-29 · 阶段 4–5 的 L6 ADC → Topic → PWM 验收增加采集返回延迟。Board C 已完成[两种构建的板内试次](../development/HARDWARE_ACCEPTANCE.md#2026-12-29-adc-采集延迟与-pwm-失能)。MC02 与独立波形仍需单独验收。

2026-12-29 · 阶段 3–4 的 #15 双板 CAN 先验证已持有 TX 的失效隔离，再用独立监听器检查线侧静默和恢复。启动失败与运行中失钟分别验收，保留既有正常流量证据。

2026-12-27 · #17 现场核对 Board C 注入诊断任务首次派发和普通 RTOS 暂停对照。#14 双板警告与恢复文本互收、#16 P4 真实对端和方向波形分开验收。独立换手按固定版本记录，后续修复不沿用旧版实板结论。[执行记录](execution-log.md)

2026-12-27 · [双板 UART 115200 分方向实测](../development/HARDWARE_ACCEPTANCE.md#2026-12-27-双板-uart-互连) Debug/Release 4/4。后续按 #14 分别验收真实 DBUS、裁判协议和 MC02 921600 持续吞吐。

2026-12-27 · #15 [标准 ID 掩码正反例](../development/HARDWARE_ACCEPTANCE.md#2026-12-27-双板-can-标准-id-过滤)已覆盖双板普通模式。下一批按可用对端分开验证静默过滤、扩展帧、远程帧、异常 DLC 及受控 Bus-Off。

2026-12-27 · 阶段 5 的独立换手使用 #274 合入后的 `0affd5f`。#15 继续分开验收标准 ID 掩码、[异常 DLC](ra04-can-bench-validation.md#mc02-classic-can-接收边界)与 Bus-Off，已有 FIFO 过载结果仅适用于原试次。

2026-12-27 · #15 [双板 FIFO](../development/HARDWARE_ACCEPTANCE.md#2026-12-27-双板-can-fifo) 正常收发和过载恢复已验证。保留独立捕获、静默过载、过滤与物理故障注入验收。

2026-12-27 · #15 [双板 CAN 互联](../development/HARDWARE_ACCEPTANCE.md#2026-12-27-双板-can-互联)完成双向单发、静默与恢复。下一步分开验收过滤、过载与物理故障恢复。

2026-12-26 · #16 [P4 接收启动顺序](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-p4-接收启动顺序)在异步 Flash 实测中消除了无对端时观察到的 RXNE，24 项终态重启通过。V1 双配置 Flash 另完成 24 次启停及互斥检查，真实对端仍待测。

2026-12-26 · 阶段 5 [MC02 P4 发送终态 Flash 验证](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-p4-发送终态-flash-验证)完成 24 个场景和重启。#16 对端和方向波形待测。

2026-12-26 · 阶段 5 [标准 Robot 静默 Flash 故障恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-robot-静默-flash-故障恢复)覆盖双板 Debug/Release，双串口 12 个注入场景、CAN 12 次初始化恢复。#14、#15 线侧验收仍缺对端。

2026-12-26 · 阶段 4 L6 [公共电机服务与 CAN 内环回](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-电机内环回从-flash-启动)在 9845c07 双板 Flash Debug/Release 完成 12 轮反馈及超时失能。#15 真实对端独立验收。

2026-12-26 · 阶段 4 L6 双任务外置应用已完成[双板 Debug/Release Flash 启动](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-topic-与-daemon-从-flash-启动)，34 次完整超时恢复，原镜像已恢复。独立换手仍待本人操作。

2026-12-26 · L6 sensor_guard [ADC 转换失败保护](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-adc-转换失败保护)（15bef68）双板 Debug/Release Flash 实测通过，12 次恢复均须重新使能，4 次 PWM 故障锁定。原镜像均已恢复，外部波形与负载待测。

阶段 5，[BMI088 失钟恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-bmi088-失钟恢复)已完成双板轮询 SPI 的 Flash Debug/Release 验收。物理断线、姿态标定与 DMA 故障另验。

阶段 5，[PWM 输出路径失效](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-pwm-输出路径失效)保护按双板分开验收，波形和外部负载另测。

阶段 4 的 L6 公共组件装配已通过[双板电机示例内环回](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-双板电机示例内环回)实测。独立开发者换手需另交本人操作记录。

阶段 5，#16 已实测[P4 异步发送终态与重启](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-p4-异步发送终态与重启)，后续按线侧验收要求核对对端记录和实际收发时序。

阶段 5，L3 的[P4 发送失效保护](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-p4-发送失效保护)已覆盖同步与异步发送。真实对端通信及方向时序仍按 #16 验收。

阶段 5，L6 通过公共串口接口使用 L3 故障检测，已完成[Robot 双串口自动恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-robot-双串口自动恢复)。后续用真实对端验证协议输入与安全恢复。

阶段 5，[双板 Topic 运行恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-双板-topic-运行恢复)已覆盖 L6 对 L2 任务、Topic 通知及 Daemon 超时的实际使用。独立换手另以参与者自己的应用和回执验收。

阶段 5，fcfa670 的 [双板参考应用](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-双板-robot-静默启动)已验证无输入启动。独立队员仍须从模板组装自己的应用并提交构建、运行及恢复回执。

阶段 2，#14 [异步接收失效](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-异步-uart-接收器失效)已验证 Board C 与 MC02 的中断故障和重新启动，双板真实输入仍需独立验收。

阶段 2 [同步 UART 方向丢失](../development/HARDWARE_ACCEPTANCE.md#2026-12-25-同步-uart-方向丢失)验证失效时的字节计数和直接重新初始化。异步双板对端仍按 #14 单独验收。

阶段 5 将 CAN 内环回、反馈解码和电机超时恢复组合为[双板 L6 示例](../../robots/starter/README.md#can-内环回与电机反馈超时)。#15 的真实 ACK 和 Bus-Off 仍需隔离总线。

阶段 5，L6 [ADC 短暂停](../development/HARDWARE_ACCEPTANCE.md#2026-12-25-adc-短暂停与使能)补齐样本过期前的请求丢弃，运行中的 125 ms 失效判据不变。

阶段 5 [CAN 意外初始化](../development/HARDWARE_ACCEPTANCE.md#2026-12-25-can-意外进入初始化模式)双板静默故障注入已通过。#15 仍需独立总线对端。

阶段 5 [CAN1 内部环回与发送确认](../development/HARDWARE_ACCEPTANCE.md#2026-12-25-can1-内部环回与发送确认)补齐控制器内部试次。真实对端、总线故障恢复与负载行为仍按 #15 分别验收。

2026-12-25，阶段 5 [Topic 到期失能](../development/HARDWARE_ACCEPTANCE.md#2026-12-25-topic-到期失能)补齐无新数据唤醒场景。独立队员仍需从包含修复的源码创建应用并实测。

2026-12-24，阶段 5 [P4 失效实测](../development/HARDWARE_ACCEPTANCE.md#2026-12-24-p4-接收器丢失与双板-uart-故障注入)推动 L3 接收状态与公共异步接口修复。#16 仍需真实对端和方向波形。

2026-12-24，阶段 4 的公共倾角和外置算法链接修复已进入阶段 5 [候选 5027052](../development/project-status.md#2026-12-24-发布候选-5027052)。双板真实通信和真人换手仍待验。

2026-12-24，阶段 5 [候选 6fc0eb2](../development/project-status.md#2026-12-24-发布候选-6fc0eb2) 纳入公共 PI 降额修复。双板组合应用已验证静默启动和传感器更新，保留线侧与负载验收。

2026-12-24，阶段 5 [候选 dc38525](../development/project-status.md#2026-12-24-发布候选-dc38525) 已复建。阶段 2 的 MC02 双接收口已完成板上资源检查，线侧验收继续按 #14–#16 执行。

2026-12-24，阶段 4 的外置 20 ms 应用已完成双板 Debug/Release 实板运行。阶段 1、4、5 的真人接手条件仍保留。[实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-24-双板外置应用-20-ms)

2026-12-24，MC02 独立 SPI2 DMA 已覆盖开启 D-Cache 的 Flash Debug/Release。Debug 分段采集，等时判据 PARTIAL。保留实物故障恢复和线侧验证。[原始结果与限制](../development/HARDWARE_ACCEPTANCE.md#2026-12-24-mc02-dma-开启缓存)

2026-12-15，MC02 DMA 独立示例 `6d82e83` 已完成板载传感器不停机快照与回退，物理故障和开启 D-Cache 的 Flash 试次另验。 [实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-15-mc02-dma-不停机快照)

2026-12-15，阶段 4 外置应用 `249b29f` 已验证两板首样本前请求清除。独立换手和真实负载保留现场验收。 [实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-15-首个-adc-样本与提前使能)

2026-12-15，`db0337be9482daf308cce23c6f5f47bccfc66a8e` 精确源码包 SHA-256 `23f7de0330bfd84bb83a84d243e679d3bf30354e99a28e87225a1842b34a98cf`。解包后分步复建 Host 195/195、标准 ARM 10/10、Robot＋BMI088 组合 6/6。双板外置 SPI ID Release 正常启停通过。MC02 DMA Release 复测仍为 PARTIAL，真实通信、负载、独立换手和正式发布待验。 [板端记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-15-mc02-dma-release-复测)

2026-12-14 当前集中验收候选为 `fc9fc11`。本批建立在 `84287c4` 的公共接口和外置应用修复上，纳入应用停用、ADC 超时隔离、启动顺序和诊断增量。双板 Robot＋BMI088 Debug/Release 的启动、板载传感器消费与原镜像恢复通过。真对端、外部负载安全、独立队员实板换手及发布仍按五阶段退出判据。以下历史记录仅对应各自候选。 [实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-14-rc-fc9fc11-双板-robot-与-bmi088)

2026-12-14 当前交付候选 `84287c4` 已纳入公共 GPIO/SPI 和外置应用失能修复。从干净源码包复建 Host 188/188、ARM 42/42，12 组既有标准及 DMA 镜像和 6 组混合配置继承同字节候选的覆盖范围。真实通信、实际负载与独立队员换手需分别留证后方能正式发布。 [交付台账](../development/project-status.md#2026-12-14-发布候选-84287c4-与集中换手)

2026-12-14 Board C 当前 RC `5a46dad` 的 Robot＋BMI088 Debug/Release 已取得板载传感器消费和静默失能实板证据，原镜像回退通过。真实通信、实际负载和独立换手仍按原判据验收。 [现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-14-board-c-rc-5a46dad-robot-bmi088-debugrelease-实板复验)

2026-12-14 当前交付候选 `5a46dad` 冻结，干净复建 Host 188/188、ARM 与逐字节 HEX 对照 30/30。DM-MC02 Robot＋BMI088 Release 已实测启动、传感器消费及静默失能并验证回退。真实对端、实际负载与独立换手仍按原判据验收。 [台账](../development/project-status.md#2026-12-14-发布候选-5a46dad-与-mc02-运行复验)

2026-12-14 发布候选更新。`release/rmec-rc-7095723` 的 `70957237b1699fcac26544ba3f0b77da997e95dc` 已从干净源码包复建，Host 188/188、ARM 30/30。两板的 ADC、板载 PWM 及 ADC→Topic→PWM 显式安全恢复已有与固件摘要对应的实板证据。真实 UART、CAN、P4 RS485、实际负载、独立换手与正式发布继续按原判据验收。以下日期化状态保留对应历史基线。 [项目台账](../development/project-status.md#2026-12-14-发布候选-7095723)

状态更新 · 2026-12-11。现场批次的 `develop` 基线为 `8b7031a4cb21639d35f0e630d540d2cc79562b25`，合并 PR #169 后 Actions `48780889748` 为 41/41。双板 L6 周期应用 Debug/Release 已通过启动、周期发布和合成输入恢复子项。RC `8335026138da018ef9d9cd88a3fb6f5accfe99e7` 的双板标准 Robot Debug/Release 已采得静默启动和任务推进证据。真实 UART/CAN/RS485 对端、实际负载下的安全闭环、独立开发者换手和正式发布仍未完成。 [现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-11-双板-l6-周期应用运行及恢复)

| 顺序 | 输入与交付 | 验收条件 |
|---|---|---|
| 1 双板应用入口 · 软件通过 | 使用现有 BSP、Core、Components、Middleware、轮式装配，独立 Robot Debug/Release 和启动符号 | 两板 Host 回归与 ARM 矩阵，校验入口、镜像名、默认静默和资源冲突，原台架及达妙监听继续构建 |
| 2 两板启动与通信 · 部分完成 | MC02 已核对普通镜像。RS485 公共字节端口、协议回调和只接收候选已编译，原 Classic CAN 路径保留 | MC02 Topic/Daemon Debug/Release 已完成启动、通知、过期和恢复实测；两板 UART/CAN 与 MC02 RS485 仍等待真实输入、对端和采样链路。Issue #18 已关闭，不再限制 MC02 候选部署 |
| 3 设备与中间件 | 复用 Motor、IMU、协议解析、消息、诊断和服务。订立各用户的所有权、时标、单位与故障状态 | 至少两板共享的实际消费者可端到端运行。针对选定设备覆盖初始化、失联、释放和恢复 |
| 4 外设剩余覆盖 | 按实际设备需求补 UART RX/TX、PWM/Timer、GPIO、ADC、I2C1 及 DMA 等。逐项校验板卡网络、时钟、IRQ 与端点 | Host 合同与双板相关 Debug/Release，加真实传输、量测或带对端的记录。历史证据按覆盖范围沿用 |
| 5 参考应用与应用扩展 | 使用现有轮式参考应用验证实际设备、通用服务和安全状态。提供应用模板与完整开发示例，供队员装配其他机器人 | 参考应用可独立运行，反馈、指令、功率、失联、零输出和恢复可关联。队员能基于公开接口完成另一种应用装配 |
| 6 交付 | 维护架构、接口索引、应用开发与板卡移植指南、测试记录、源码清单和已知限制 | 干净源码可复建，双板证据按版本追溯，团队成员可从模板完成开发与验证 |

## 五阶段与六项交付映射

五阶段路线来自原始方案，六项交付是本仓库当前的验收拆分。阶段映射交叉覆盖，不代表前一阶段已经达到发布成熟度。

| 原始阶段 | 对应六项交付 | IMPLEMENTED | SOFTWARE VERIFIED | INDEPENDENTLY REVIEWED | INTEGRATED | HARDWARE VERIFIED | RELEASED | 尚未满足的阶段退出条件 |
|---|---|---|---|---|---|---|---|---|
| Phase 1 · 工程基础 | 1、6 | PARTIAL。F407/H723 工程和工作流已建立，G431 板级接入未开始 | PASS for Board C / DM-MC02 Host 与 ARM presets | PASS。CI、构建和提交流程有实际审查 | PASS 到 `develop` | PARTIAL。Board C 有历史调试与恢复证据，当前换手验收未做 | NO | Board C 与 DM-MC02 从同一源码包完成队员换手、调试与回退演练。原阶段另要求选定 G431 板卡后完成干净构建。版本发布按既有门禁选 Tag。 |
| Phase 2 · 基础设施 | 1、2、4 | PARTIAL。System Core、两板 RTOS、UART/CAN/SPI/I2C/PWM/ADC/RS485 已实现，通用 Timer 和完整日志出口仍有余项 | PASS for registered Host/ARM profiles and dependency gates | PASS。#17 由 PR #60 收敛并合入 | PASS 到 `develop` | PARTIAL。Board C `ba2d995` CAN public-instance internal silent-loopback 16/16 功能通过；两板互连、控制器发送完成、标准 ID 过滤和 FIFO 溢出恢复另有分项实测。独立 ACK 波形、真实 Bus-Off 和恢复后首帧仍待验。MC02 `979a11d` Topic/Daemon Debug/Release 启动、通知、STALE 和恢复实测通过，现场条件见验收记录。旧试次的 DAP 异常只计入对应版本 | NO | 完成两板当前候选的真实通信、外设与故障恢复采证。 |
| Phase 3 · 核心模块 | 3、4 | PARTIAL。当前选定 Motor、算法、IMU、DBUS、裁判、Message Center 与监督服务已实现 | PASS。当前组件和调用链有 Host/ARM 回归 | PASS。主要模块及集成 PR 已审 | PASS 到 `develop`。Robot 使用遥控/裁判、Topic/Daemon、DJI CAN 与反馈监督 | PARTIAL。C620/M3508、BMI088 等有历史证据，当前全链路未完成复测 | NO | 对实际选用设备核验协议、量纲、失联、恢复和状态输出。 |
| Phase 4 · 机器人应用 | 1、5 | PARTIAL。双板轮式参考应用和外置双任务 Topic/Daemon 示例已实现。队员独立新建、配置和调试应用的换手仍待验 | PASS。`f35f453` 双板外置应用 Debug/Release 4/4，尚无独立接手人回执 | PASS。框架合并 PR 有独立审查记录；现场候选按当前 SHA 验证 | PASS 到 `develop`。双板共用框架入口和公开 Topic/Daemon API | PARTIAL。Board C 双任务 Topic/Daemon Debug/Release PASS WITH CONDITIONS；完整 Robot 输入输出和 DM-MC02 当前应用仍待验 | NO | 完成[应用框架验收](#应用框架验收)。云台、底盘、发射机构、传感器、视觉通信与功率管理公共接口继续按复用能力跟踪，具体车型业务由应用开发者验收。 |
| Phase 5 · 工程化提升 | 2–6 | PARTIAL。Host/CI、源码清单、台架、诊断和构建门禁已建设 | PASS。`f35f453` 同 SHA Actions 46/46，固定 ZIP 清洁复建 Host 210/210、标准双板 ARM 10/10、混合 6/6、外置应用 4/4 | PASS。System Core 与应用边界变更按实际 PR/head 核验 | PASS 到 `develop` | PARTIAL。Board C Topic/Daemon 参考应用 Debug/Release 为 PASS WITH CONDITIONS；UART/CAN/RS485 与完整 Robot 线侧仍待验 | NO | 完成当前 SHA 源码包归档、现场包外部备份、双板通信/外设现场批次和团队交接，达到正式发布条件后再发布。 |

### 六项交付状态

| 交付 | 当前状态 | 退出判据与后续条件 |
|---|---|---|
| 1 双板应用入口 | 软件 PASS，已集成 | 两板 Robot Debug/Release、入口、默认静默与启动门禁通过。正式实板行为仍需按 #14–#16 证据验收。 |
| 2 两板启动与通信 | 软件 PASS，实板 PARTIAL | 两板已有 [CAN 互联](../development/HARDWARE_ACCEPTANCE.md#2026-12-27-双板-can-互联)、UART 双向收发与[高速板间试次](../development/HARDWARE_ACCEPTANCE.md#2027-01-02-mc02-高速-uart-板间实测)。真实 DBUS、裁判、独立波形、CAN Bus-Off 与 P4 真实对端分别待验。 |
| 3 设备与中间件 | 软件 PASS，硬件 PARTIAL | 已接入 Robot 输入、Topic/Daemon、CAN Motor、Motor Supervision 和独立 BMI088 运行时示例。PR #69 将轮式 DJI 分组协议移至 L4，组合验证与集成状态见[项目台账](../development/project-status.md#develop-集成核验)。其余外设按真实消费者继续验证。 |
| 4 外设剩余覆盖 | 部分软件 PASS | SPI2 DMA、I2C、ADC、PWM 等有实现和专项回归。具体物理信号、DMA 线侧数据与定时资源仍分项验收。 |
| 5 轮式实机 | 软件通过，实机 NOT TESTED | 当前正式镜像仍默认静默。真实车体、执行器、输入信号和停车/恢复链尚未以同一固件版本联验。 |
| 6 交付 | 进行中 | `c2d5611` 是历史复建基线。开发候选、后续已集成差异与签收条件以[交接台账](../development/project-status.md)为准。现场验收、独立接手与正式发布分别判定。 |

## 2026-12-10 L6 通用应用状态与安全服务集成

Issue #135 从 `develop` `d3247c5b8d3628e93592ad660337ae139936704c` 起步。PR #136 已合入 `develop` `ad108094347c03f4441677c297c91cc29743b279`，合并后 Actions 48519448401 通过 41/41。通用 L6 接口提供应用状态、输出失能、恢复条件和显式重新使能，由仓库外 Topic/Daemon 双任务应用消费。

状态路径为 `INITIALIZING → READY → RUNNING → SAFE_STOP/FAULT → READY → RUNNING`。发生超时或故障时，软件立即撤销输出许可并调用应用失能回调。恢复检查通过只回到 READY，应用须在收到新鲜有效输入后显式启动。失能回调失败时进入 FAULT，活动原因显示输出动作失败，历史原因保留触发故障的来源。

Host CTest 184/184。Board C 和 DM-MC02 的外置应用 Debug/Release 构建 4/4，System Core prelink/postlink 通过，独立导出的四份 HEX 与构建产物一致。固定提交源码 ZIP 在 H 盘干净目录复建，Host 184/184、ARM 10/10、外置应用 4/4。模板复制和外置参数修改构建也已通过。实板运行 **HARDWARE VERIFICATION PENDING**，独立开发者换手 **NOT TESTED**。

## 2026-12-10 Robot Application Framework 板端消费者验证

`ba2d99593add0a4d67a05ca207e43360fedd4465` 的双任务 Topic/Daemon 外置应用已在 Board C Debug/Release 实板启动。每种配置的 16 个 GDB 样本均观察到 ONLINE/OFFLINE，tick、sample、timeout 与 recovery 计数推进；两板共享应用源码的软件 4/4 ARM 构建通过。Board C 两种配置写后完整 Sector 0 读回与候选预期匹配，之后恢复原始 S0 并再次匹配，结果 PASS WITH CONDITIONS。供电电压未记录，Debug 有一次可恢复探针计数异常。MC02 后续试次已在同一提交的 Debug/Release Topic/Daemon 候选上完成烧录、整扇区核验和运行观察，详见[MC02 现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-10-mc02-topicdaemon-debugrelease-实板试次)。该结果只验证参考应用消费者，UART/CAN/RS485 与整机功能仍独立验收。

## 2026-12-10 MC02 Robot 运行时复核

基于 `develop` `979a11d` 的 MC02 Robot Debug 实测启动，RTOS 控制任务持续推进且保持 CAN SILENT、输入 WAITING、输出 inhibit 和 arm=0。Release 构建软件通过，但 Flash 写入期间 Horco 的 DAP 通讯失效，写入 Verify 和读回均未完成。此为具体 MC02 Flash 会话异常，不改变 Issue #18 已关闭状态；该次 S0 实际内容未确认，恢复前置为恢复只读链路并重新采集。同步进行的 Host CTest 183/183 与双板 Robot ARM 构建通过。UART、CAN、RS485 真实对端仍待现场条件。

## 2026-12-09 Robot Application Framework 集成状态

[本轮台账](../development/project-status.md#2026-12-09-develop-核验)记录 `develop` 的合并提交和同 SHA Actions。#113 的框架边界与 #114 的双板 starter、仓库外应用入口及 System Core 门禁均已 **INTEGRATED**。PR #118 已将双任务 Topic/Daemon 仓库外应用示例集成到 `develop`，合并 SHA `f88a8acd0d92eaa123a9d23fd7221ace2bc463ac` 的 Actions 41/41 通过。#115 继续保存组合候选的验证资料。现行候选的双板任务调度、通信线侧、团队独立换手及正式发布分别验收。历史候选的镜像和结论按原 SHA 追溯。

## 2026-12-08 Robot Application Framework 历史盘点

本盘点绑定远端 `develop` `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71`，以及尚未集成的 PR #113 `cd5b6acaab7774ca9b86f975bfd5dcb8ba535ecf`、PR #114 `167be207186da77e8356553711f09246f344faf5`。两个 head 的 push 和 PR Actions 均成功，独立技术复审均为 **APPROVE**，团队正式批准待取得。外置双任务 Topic/Daemon 应用已通过双板 Debug/Release 软件验证，实际运行与换手仍待验。 [系统组合证据](../development/project-status.md#独立应用与系统候选)

| L6 能力 | 当前代码和实际消费者 | 状态与缺口 |
|---|---|---|
| 应用入口与生命周期 | `components/system/rmec_system.h` 的 `rmec_system_application_t` 以回调描述应用任务创建；两板 RTOS 入口向 System Core 交付应用描述符。PR #114 的 `robots/starter/application.c` 提供独立入口。 | **IMPLEMENTED**。starter 与默认 RTOS 应用配置有 Host/ARM 证据。两板 starter 实际启动仍 **HARDWARE VERIFICATION PENDING**。 |
| Robot Configuration | `robots/wheeled/assembly.c` 注入板级 CAN、UART/DBUS 端口及轮式应用参数。PR #114 允许通过 `RMEC_APPLICATION_SOURCE` 选择独立应用，并使用隔离构建目录。 | 轮式配置和双板构建已验证。模板说明如何选择公开组件、配置设备并构建；队员独立换手尚未完成。 |
| 公共组件装配 | 轮式应用使用 DBUS、裁判、DJI Motor、Motor Supervision 和控制接口。BMI088 示例是另一独立应用消费者。 | 多个软件消费者与双板构建已存在。当前版本的实物输入及设备联验仍待完成。 |
| Tasks 与周期 | Robot 与 starter 分别由应用回调创建静态 FreeRTOS 任务。starter 每 100 ms 发布并读取 Topic 消息。 | Host/ARM 和 GDB 启动参数验证已有记录。starter 板端周期观察及队员调试待验。 |
| 应用 State 与 Safety | System Core 管理平台初始化、板卡就绪、Ready、Running、Error。轮式应用独立管理使能、输入时效、电机监督和故障恢复。 | 当时已实现系统生命周期和参考应用安全逻辑。后来新增的通用接口见[本轮候选](#2026-12-10-l6-通用应用状态与安全服务候选)。 |
| Message/Event 与 Diagnostics | 轮式应用使用 Topic、Daemon、Logger、Motor Supervision；starter 消费 Topic；INFRA 诊断有独立运行时与 Host 回归。 | Topic、诊断的生产消费者已验证。独立 Event API 与 L6 组合的完整合同仍须对照原稿进一步确认。 |
| 模板与开发工作流 | PR #114 的 `robots/starter/README.md` 记录复制应用源、设置 `RMEC_APPLICATION_SOURCE`、选择板卡 preset、隔离构建和观察运行 tick。 | 模板构建、配置负例、descriptor 绑定门禁及干净源码重建有软件证据。实际板端启动、独立开发者操作回执尚未取得。 |
| 跨 MCU 与机器人复用 | starter 和轮式应用是不同消费者；同一 starter 源码为 F407/H723 分别配置构建。 | 软件复用证据已有。跨板现场运行与队员独立新建、修改应用仍待验。第二种完整车型业务不作为通用框架的验收前置条件。 |

截至 2026-12-08 历史盘点，L6 的入口、静态任务、轮式装配和 Topic 消费已 **IMPLEMENTED**，对应 Host/ARM、配置门禁和构建 **SOFTWARE VERIFIED**，PR #113/#114 的当时 head 已 **INDEPENDENTLY REVIEWED**。该盘点之后 #113、#114 已集成，#118 又增加双任务 Topic/Daemon 外置应用示例。当前参考应用、starter 与双任务示例的实物调度仍 **HARDWARE VERIFICATION PENDING**，团队独立换手待完成，尚未 **RELEASED**。实现和职责细节见[六层架构](overview.md)与[轮式参考应用](../../robots/wheeled/README.md)。

## 双板验收证据与当前候选

| 阶段 | 已有板端证据 | 当前候选状态与验收条件 |
|---|---|---|
| 调试与备份 | Board C 曾完成 S0–S2 备份，MC02 于 2026-12-08 完成 S0/S1 双读归档 | Issue #18 已关闭。每次写入按实际目标、接线、保护状态、受影响整扇区备份、恢复件与写后核验逐项检查。 |
| 正式固件 | 2026-11-28 Board C 静默启动已有记录。2026-12-10 MC02 的 `979a11d` Release 写入中断保留为历史事件 | [后续恢复](../development/HARDWARE_ACCEPTANCE.md#2027-01-01-mc02-原程序补写)已有独立证据。新镜像运行与原程序恢复分别验收。 |
| Components | 2026-11-28 的 Board C 独立设备候选覆盖 BMI088 连续 SPI 样本、板载 ADC 和 I2C3 地址 NACK 恢复 | 当前候选 **NOT TESTED**。按选用镜像记录启动、连续采样及恢复 |
| Middleware | 2026-11-28 的 Board C 验收候选完成 bxCAN 静默内环回 128/128 | 当前双板 CAN 和 MC02 P4 RS485 候选 **NOT TESTED**。隔离总线采 CAN 帧、ACK 和实际故障恢复，P4 需要真实对端与差分采样 |
| Applications | 当前轮式整车输入及执行链 **NOT TESTED** | 按交付项 5 接入真实遥控、裁判、执行器及整车配置后逐项验收 |

现场证据按[集中硬件验收](../development/HARDWARE_ACCEPTANCE.md)收集，限制及继续推进范围见[阻塞记录](../development/BLOCKERS.md)。各步骤完成后更新[能力矩阵](capability-matrix.md)、[差距分析](architecture-gap-analysis.md)和[执行日志](execution-log.md)。其他板卡在获得目标和板级原始资料后按相同流程接入。

## 应用框架验收

| 验收项 | 通过证据 |
|---|---|
| 双板框架 | 同一提交和公开 API 通过 Host 与 Board C / DM-MC02 的 ARM Debug/Release 构建。两板分别保留框架启动、外设和通信的实板记录。 |
| 可独立构建和运行的参考应用 | 用参考应用自己的入口独立配置、编译和链接，记录构建命令、固件目标和产物。从公开接口完成启动、设备配置、组件初始化和任务运行。保存实际输入、反馈、状态及输出记录，覆盖失联、失能、恢复和重新使能。 |
| 公共组件的真实消费者 | 追踪参考应用调用的设备组件、Topic/Event、Daemon、诊断和控制算法，记录初始化、数据有效期和错误恢复。用调用链与运行证据确认组件被使用。 |
| 新建应用和多机器人复用 | 队员从模板独立新建第二个应用，用该应用自己的入口独立配置、编译和链接，单独记录构建命令、固件目标和产物。两个应用通过各自的装配和任务复用同一公共 API 和组件。记录所用源码、设备配置、任务运行结果和交接回执。 |
| 多 MCU 扩展 | 以 F407 与 H723 的平台和 BSP 为已接入的两个 MCU 目标，验证同一应用源码复用。以实际板卡、构建和实板证据登记新增 MCU。G431 按原路线接入。 |

参考应用入口见[轮式示例](../../robots/wheeled/README.md)，板级扩展见[移植指南](../development/porting.md)。[应用模板](../../robots/starter/README.md)支持独立装配公共组件和登记任务。开发者独立创建、配置、构建、烧录及运行的回执仍需本人提交。
