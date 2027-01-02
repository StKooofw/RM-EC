# RM-EC 项目台账

## 2027-01-02 开发集成与现场交接

本次核对的 `develop` 基线为 [79935a2](https://github.com/StKooofw/RM-EC/commit/79935a2a33baaf4315ac330be4d6943ce4ffdeb4)，[合并 CI](https://github.com/StKooofw/RM-EC/actions/runs/53272728840) 46/46。稳定分支 `main` 仍为 `93ec76f6d7b449d34475d98623d6636725d0ed80`。版本依据见 [PR 依赖与验证](pr-dependencies.md#2027-01-02-双板输入与外置应用)。

| 路线与层次 | 已交付给开发者 | 仍需验收 |
|---|---|---|
| 1 工程基础 · L1–L3 | 双板预设、独立源码复建和 CI | 新 MCU 按板级资料接入，未将 G431 计作双板结果 |
| 2 基础设施 · L1–L3 | #385–#388 补齐异步 UART 中断源约束、高速 FIFO 尾部、提交检查和调度开销修复 | [#14–#16 现场缺口](BLOCKERS.md)按总线分别跟踪，#17 保留正式发布与对应 CI 条件。#398 修复故障处理，仍需实际 CAN 故障与 P4 对端 |
| 3 公共模块 · L4–L5、横向服务 | #391 修复晚到 GAP 的重复拒收。#392 将[逆运动学](../modules/chassis_example.md)从底盘中提取为独立算法 | [MC02 高速板间输入](HARDWARE_ACCEPTANCE.md#a10bbbe-正式-robot-高速输入)已验证两档 CRC 隔离及重获有效帧。[115200 正式应用](HARDWARE_ACCEPTANCE.md#a10bbbe-正式-robot-115200-输入)两档均通过双窗在线与超时采样，跨时钟比对未达标。[线路帧错误](HARDWARE_ACCEPTANCE.md#a10bbbe-真实帧错误与新流恢复)在单次 BREAK 后能隔离并恢复。[RA-03g](HARDWARE_ACCEPTANCE.md#a10bbbe-高速接收与溢出恢复) 处理余量、真实裁判、DBUS 和独立线侧计量待验 |
| 4 应用框架 · L6 | #389 允许外置应用单独选择反馈监督，#390 补齐 P4 轮询接收链接。#392 的树外任务与底盘共用算法。#393 缩短 RX 临界区，#394 统一双板 UART 输入和事件时基，#395 让同一发送示例在两板复用轮询控制台，#396 让任务独立上报并恢复故障。#398 校正外置 UART 示例跨批次和换行的 10 ms 停发期限。#399 让六个示例使用[双板公共端口](../modules/interface.md#外置应用接口索引)，保留原实例 | 独立接手人从模板完成配置、装配、任务、构建和实板运行并签收。现场执行者的试验不可替代 |
| 5 工程交付 · 全层 | `a10bbbe` 干净复建 Host 228/228、ARM 16/16。另建 MC02 921600 两档。双板常规与高速共六份 Robot HEX 和现场候选一致 | 开发侧构建与独立接手人签收分开。完成现场和交接验收、审查主线差异后再推进 main、标签与 Release |

[候选分支](https://github.com/StKooofw/RM-EC/tree/release/rmec-rc-22d2f3f)从 `b8c759d` 快进至 `a10bbbe`，新增 #390–#394，[候选 CI](https://github.com/StKooofw/RM-EC/actions/runs/53245993226) 46/46。`RM-EC-a10bbbe.zip` SHA-256 为 `47910e6cdc774296799033b1f2bd623ddeeb4cfcbd4ade976c1fcc547f60a7fd`。`RM-EC-RC-a10bbbe-handoff.zip` SHA-256 为 `5476040a7ed983740761bea17fe1f13bfe3728c2029c4fbf465513b5cba0607a`。该包内两份未修改的 CAN 内环回和反馈监督示例已分别从树外构建双板 Debug/Release，合计 8/8。待接手人另建个人应用并提交回执。

上一开发候选 `RM-EC-b8c759d.zip` SHA-256 为 `0f4f25c29de03ddec4ffc87de096fe80dc0a6cd19e42132c3e8c3b78cf4f7430`。独立换手包 `RM-EC-RC-b8c759d-handoff.zip` SHA-256 为 `00ce63dfb3de0593f263ee1518b687d41331a6fb03eeca354a104394d6c0d3ac`。历史包保留，后续版本的结果分别登记。

## 2027-01-01 开发候选与现场状态

候选分支 [release/rmec-rc-22d2f3f](https://github.com/StKooofw/RM-EC/tree/release/rmec-rc-22d2f3f)。下表绑定已复建的 `ed3af524a0300ba3c2be0059634df2ab574a4b38`，后续提交须按各自 SHA 关联证据。该快照与当时的 develop 同步。[相对 main 的差异](https://github.com/StKooofw/RM-EC/compare/93ec76f6d7b449d34475d98623d6636725d0ed80...ed3af524a0300ba3c2be0059634df2ab574a4b38)尚未发布。

| 阶段 | 已确认 | 下一项与责任 |
|---|---|---|
| 1 工程基础 · L1–L3 | 干净源码复建 Host 226/226，ARM 16/16 | 平台维护人保留扩展接口，新 MCU 随选板验证 |
| 2 基础设施 · L1–L3 | #375、#376、#381 保护 CAN、P4 与异步 UART 的实例所有权。[#383](https://github.com/StKooofw/RM-EC/pull/383) 补齐轮询 UART 引脚检查与失败清理 | [原程序恢复](HARDWARE_ACCEPTANCE.md#2027-01-01-mc02-原程序补写)已核验，#17 保留发布及对应 CI 条件 |
| 3 公共模块 · L4–L5 与横向服务 | #378 BMI088 任务栈独占、#380 Topic 存储隔离已集成。[诊断记录双板收发](HARDWARE_ACCEPTANCE.md#2027-01-01-双板-uart-诊断收发)已实测 | 通信和设备负责人按[分项缺口](BLOCKERS.md)补真实对端、波形和负载 |
| 4 应用框架 · L6 | #377 示例任务统计、#379 失能保护、#382 裁判输入提交检查已集成 | 本候选完整 Robot 双板运行 NOT TESTED。独立接手人可先创建、配置、装配和构建，另交本人运行记录 |
| 5 交付 · 全层 | [develop](https://github.com/StKooofw/RM-EC/actions/runs/53139741266) 与 [RC](https://github.com/StKooofw/RM-EC/actions/runs/53140518331) 各 46/46 | 版本负责人核对独立签收、硬件证据和发布范围后再推进 main、标签与 Release |

`RM-EC-ed3af52.zip` SHA-256 为 `0fd71c83f21b0d5998d5f5615ddbc92b5b3e72bab72e0b119c9832e294a03e28`。独立换手包 `RM-EC-RC-ed3af52-handoff.zip` SHA-256 为 `e9a393c27228203ab062864bd0f74bc21bfea8e9bdce9a21c3eececc427c29fd`。候选可交给未参与实现的开发者，独立创建、构建和实板运行回执尚未收到。

上一候选 [e419ddb](https://github.com/StKooofw/RM-EC/commit/e419ddbba4bdf9bf05b112b6d83a780eb7ab01af) 保留历史检索。`RM-EC-e419ddb.zip` SHA-256 为 `963d67131ffb642cb7d26fe4e6a952287c4e39808ee6520a68a8df9add6e0992`。独立换手包 `RM-EC-RC-e419ddb-handoff.zip` SHA-256 为 `95e92158e70e92941e12fcfdaa6a9f845021e88066f63069cab1d6c151774439`。

## 2026-12-30 交付核对（历史）

当日开发交付候选为 `release/rmec-rc-22d2f3f`，提交 `ce7f19ac23392dc3476e2dba75151a7212016e7a`。`develop` 同步到该提交，合并后 CI 46/46。相对旧候选 `725b85e2ab31f85ddfcaa4ed475f8fdfaf7ea15e`，已纳入 #322、#323、#326、#327 和 #328 的交付收敛修订。当日源码包 `assembly-ce7f19.zip` SHA-256 `0e4397bf955196ffc01846d5f4c9aff4334033ec8359b677934da27494a8dce5`。

[相对 main 的差异](https://github.com/StKooofw/RM-EC/compare/93ec76f6d7b449d34475d98623d6636725d0ed80...ce7f19ac23392dc3476e2dba75151a7212016e7a) 仍未进入 `main`。旧候选 `71be557` 和 `725b85e` 仅作为历史证据保留。正式发布前仍需独立接手回执、#14/#15/#16 真实对端验收和发布审查，main、正式标签及 GitHub Release 尚未推进。

[反向 UART 恢复](HARDWARE_ACCEPTANCE.md#2026-12-30-反向-uart-恢复) 为下表基线实测。#14 缺真实帧源及独立吞吐波形，#15 缺总线故障、重连首帧及独立抓取，#16 缺真实 P4 对端与方向时序。分项通过不关闭整项。

当日 `develop` 已包含 #313–#328。发布比较以 `ce7f19ac23392dc3476e2dba75151a7212016e7a` 为准，历史候选不再作为当前状态入口。此比较不授权直接同步 main。

| 阶段与工作流 | 已核实的范围 | 责任和下一项 |
|---|---|---|
| 1 工程基础 · L1–L3 | 同一源码包 F407/H723 Debug、Release 构建通过 | 平台维护人保留 G431 与其他 MCU 接口，选板后另行验证启动和移植 |
| 2 基础设施 · L1–L3 | #17 启动所有权与隔离软件验收通过；#318 拒绝重复认领 UART；#322 栈区间门禁已集成 | #319 已集成，PWM 故障占用实板待验。#17 待 main 发布及 CI。通用 Timer、日志与 DMA/Cache 按实际配置验收 |
| 3 核心模块 · L4–L5 | [反向 UART 恢复](HARDWARE_ACCEPTANCE.md#2026-12-30-反向-uart-恢复)分项已验。两板协议、反馈监督、输入过期及诊断已有指定配置的软件证据 | 通信负责人按 #14–#16 补真实设备、持续吞吐与独立时序；组件负责人核验传感器、负载和失联恢复 |
| 4 应用 · L6 | #313–#317 的静态任务组、运行快照、Topic、ADC 监督和 P4 接收示例，#323 的 CAN 内环回换手任务已集成 | 独立接手人使用 `RM-EC-22d2f3f-handoff.zip` 创建、配置、装配、构建和调试应用，保留双板回执。轮式示例不限定具体车型 |
| 5 工程化 · 全层 | [合并 CI](https://github.com/StKooofw/RM-EC/actions/runs/52599526270) 46/46。源码包 569 项，Host 210/210，标准与混合 ARM 16/16，外置应用双板 Debug/Release 4/4 | 版本负责人在 `release/rmec-rc-22d2f3f`（当日 `ce7f19a`） 上核对独立回执和现场证据，验收后再按发布分支流程合入 main 并标记版本 |

软件验证限本表所列版本。[MC02 原程序恢复](HARDWARE_ACCEPTANCE.md#2026-12-29-mc02-robot-release-原程序恢复与持续运行)已结案。Horco 历史异常的物理来源未知，#18 已关闭。下方历史记录仅供追溯，旧待办由本节和后续逐项记录取代。

当时的 [MC02 恢复结果](HARDWARE_ACCEPTANCE.md#2026-12-29-mc02-robot-release-原程序恢复与持续运行)取代 12 月 29 日的中断快照，原 Robot Release 静默运行 32/32。#313–#315 已合入 `e4b1331179ef58e9d9a6aa5b9c3e9e1ae9b8fdc0`，支持静态任务组和单、双任务统计。[合并 CI](https://github.com/StKooofw/RM-EC/actions/runs/52546733710) 46/46，#314 和 #315 的代码已在合入后独立复核。新增统计的板端验收、#14–#16 剩余线侧条件和独立换手仍待完成。

## 开发交付候选与最终现场验收

开发交付候选按确定的源码版本、公共接口、软件回归、独立复审、集成和复建证据交接。基线 `521dffe` 已集成 #310 日志出口、#312 默认模板任务登记、#311 BMI088 恢复间隔修复。接手人统一安排独立换手和最终现场验收。#14 UART、#15 CAN、#16 RS485 保持开放，沿用各版本已有分项证据，其余现场项目仍待验。现场时间不限制独立软件开发，候选交接不代表实板通过或正式发布。

## 2026-12-29 交接快照（截至 `86ad10aa861b21213b5ef523c565de330771f9c9`）

[#308](https://github.com/StKooofw/RM-EC/pull/308) 已合入。双板参考应用拒收跨超时拼接的遥控帧，静默期间清除过期残帧。软件与独立技术复审通过，真实 DBUS 对端仍待验。见[执行记录](../architecture/execution-log.md)。

本节保留中断当时的判断。五阶段路线和六层架构不变。按交付条件分配工作，恢复设备与查明探针异常原因分别跟踪。

| 工作与责任人 | 已确认范围 | 未完成条件与交接决定 |
| --- | --- | --- |
| MC02 恢复 · 现场总控 | 重启后观察到核心故障，最后确认已暂停。两次完整读回不一致，变更条件后仅部分读取一致，随后失联。受控记录编号 `reboot-incident-f4c1756`、`rate50-incident-f4c1756` | 原程序恢复未完成，失联后实时状态未知。暂停该板操作，保留备份。由现场负责人明确接管，确认有可区分读回差异的新条件后再决定恢复。#18 保持关闭。 |
| 探针调查 · 离线调查负责人 | 12 月 26 日独立调查确认历史重复响应，物理来源未知 | 不将本次差异归因于同一原因。没有新增可区分原因的证据时，不重复原实验，不占用现场设备。 |
| UART #14 · 串口负责人 | 历史双向互连和后续单向恢复已有证据。[#307](https://github.com/StKooofw/RM-EC/pull/307) 已合入，[合并检查](https://github.com/StKooofw/RM-EC/actions/runs/52504627284) 通过 | 新修复实板、反向恢复、真实 DBUS 和裁判输入、MC02 高速持续吞吐与错误统计待验。 |
| CAN #15 · 总线负责人 | 两板互连、标准 ID 过滤、控制器 FIFO 溢出恢复已有分项记录 | 保留实际总线异常、Bus-Off 恢复时间与恢复后通信验收。控制器统计不能替代独立波形。 |
| RS485 #16 · 串口负责人 | 已有方向控制软件验证 | 真实对端应答、方向波形、最短周转、断开及中止后恢复待验。 |
| System Core #17 · 发布负责人 | [软件架构验收已通过](https://github.com/StKooofw/RM-EC/issues/17#issuecomment-7322053695)，#60 合入提交 `08f9563` 已在 `develop`，尚未进入 `main` | 发布后核对 `main` 包含该成果及对应提交的 CI，再处理关闭。双板行为另验，旧评论中的 #18 限制已失效。 |
| 框架与交付 · 项目总控、独立接手人 | 双板外置应用、板载 ADC 启动故障已有对应版本的实测记录 | 独立接手人的创建、构建及板端回执分别验收。候选版本差异及发布条件由总控核对，尚未正式发布。 |

12 月 29 日恢复中断后，现场恢复与长期探针调查共用了同一条工作队列，重复投入挤占了独立交付项。后续按上述责任分开交接，复测前先说明哪项结论可能因此改变。

### 独立换手的版本边界

接手人此前确认能打开的是 `155e211` 包。当时的换手候选为 [94f4451](https://github.com/StKooofw/RM-EC/tree/94f4451581c0e24775f84a70dd6dc883ab2477c2)，尚无该版本的独立回执。总控的参考构建不能填入接手人的首构时间、修改记录或板端结果。

[候选到本次快照的差异](https://github.com/StKooofw/RM-EC/compare/94f4451581c0e24775f84a70dd6dc883ab2477c2...86ad10aa861b21213b5ef523c565de330771f9c9)中，换手使用的 `robots/starter/can_motor_loopback.c` 未变，公共 CAN 组件及两板驱动均有变化。保留旧版流程反馈，应用运行结果只归属实际构建版本。正式候选锁定后，由总控核对变更影响，再安排受影响项的验收。

## 历史进展

2026-12-29 · #252 已关闭。该分支基于旧快照且与当前 develop 存在大范围反向差异，不进入 Target。保留其提交作为历史审计材料。

2026-12-29 · #304 合入 `5519cdd`，更正 MC02 恢复失败时序。实际擦除已执行，首块写入及重新锁定失败，失败后 Flash 内容保持 UNKNOWN，运行态 NOT TESTED。

2026-12-29 · #303 合入 `ca2672d`，[CI 46/46](https://github.com/StKooofw/RM-EC/actions/runs/52489757795)。MC02 异步 UART 在 IRQ 与 drain 入口检查本组 kernel mux，偏离时进入硬件 GAP。Host 208/208，四套 MC02 Robot Debug/Release 构建通过，实板待测。

2026-12-29 · MC02 恢复前双读一致。S0 擦除命令返回，首块写入及重新锁定报错。当前内容 UNKNOWN，勿复位，重连后重新双读。

2026-12-29 · #302 已合入 a26a55a，[CI 46/46](https://github.com/StKooofw/RM-EC/actions/runs/52486900086)。#14 MC02 运行中 UART 时钟源偏离检查完成软件验证，板端待原程序恢复后再测。

2026-12-29 · #301 合入 6827913，[CI 46/46](https://github.com/StKooofw/RM-EC/actions/runs/52482742092)。Board C 已补测 49/50 tick 反馈准入边界并恢复，MC02 仍需先恢复通信及原程序。

2026-12-29 · #300 合入 61a9df7，[CI 46/46](https://github.com/StKooofw/RM-EC/actions/runs/52477702471)。#274 已补齐 Board C 双配置内环回，MC02 待恢复原程序后再测。

2026-12-29 · #299 合入 37b4d24，[CI 46/46](https://github.com/StKooofw/RM-EC/actions/runs/52473413432)。#15 Board C CAN1 静默失钟与启动回滚双配置通过并恢复。MC02 反向 UART 首块写入中断后 CMD_INFO 失败，先核对 S0 和恢复，暂不运行 FDCAN 候选。

2026-12-29 · #298 经独立技术复审合入 63956a5，合入 CI 46/46。#299 的 54c1c8d 已通过 Board C 延迟采样与超时失能验证。MC02 先核对反向 UART 写入中断现场并恢复，再进行同条件试次。外部波形和独立换手待集中进行。

2026-12-29 · #15 [#297](https://github.com/StKooofw/RM-EC/pull/297) 已合入 ed17751，合入 CI 46/46。双板 CAN 实例启动失败回滚按本次资源获取情况处理，见[执行日志](../architecture/execution-log.md)。实板启动故障注入待验。

2026-12-29 · #15 [#296](https://github.com/StKooofw/RM-EC/pull/296) 经独立技术复审后合入 02f35c9，cab9478 的 push 和 PR 各 46/46。后续 1706f32 修复启动失败遗留 TX，独立技术复审通过。失钟需 MCU 复位，启动错误可重新初始化。两项均不证明旧帧已取消。

2026-12-29 · #14 [115200 恢复试次](HARDWARE_ACCEPTANCE.md#2026-12-29-uart-115200-恢复试次)已取得 C 板到 MC02 的 Debug 板间 CRC 和溢出恢复证据。反向发送端写入中断，优先核对 MC02 S0，保留独立波形与真实协议对端验收。

2026-12-29 · L6 sensor_guard 在 ADC 启动失败时进入 FAULT，输出保持失能。Host 验证暂停发布且监控延迟 150 ms 时仍丢弃使能、释放 PWM。双板 Debug/Release 正常及预占试次已在 #294 完成板内验证，外部波形待测。#292 经独立复审后合入 `c58e57d`，合入 CI 46/46。

2026-12-29 · #16 MC02 P4 同步和异步接收在 PD4 异常为高时拒绝交付字节。Host 已验证纯接收、回显、待发请求故障终止和隔离恢复。实际方向电平与对端应答待测。#14 [#290](https://github.com/StKooofw/RM-EC/pull/290) 和 [#291](https://github.com/StKooofw/RM-EC/pull/291) 经独立技术复审，分别合入 `82fb70a` 和 `5a77197`。两项组合 Host 204/204，实板留待集中验收。

2026-12-29 · #14 双板参考应用补齐串口读取与发布之间的接收服务检查。基线 `f069459`（#289，合入 CI [成功](https://github.com/StKooofw/RM-EC/actions/runs/52336194622)）的三种 Host 配置均复现，修复后 204/204。实板需按新 Robot 镜像复测，集中验收的 RA03g 只走读取路径。

2026-12-28 · #14 双板 L6 串口接收示例修复读取预算不足。Host 使用与 BSP 一致的 511 槽队列，按 115200 8N1 注入 5760 字节，另测末轮延迟 10 ms 共 5875 字节。双板物理连续流待验。#287、#288 已分别在 `d02a8f6`、`f379d0f` 独立技术复审，合入 `19f121a`、`272a8e7` 的 CI 各 46/46。换手基线 `94f4451` 不含 #286–#288。

2026-12-28 · #16 P4 同步发送增加 DE 释放判据。Host 已覆盖 TC 先到、PD4 延迟回低、持续高和重新启动。真实周转和对端应答待采集。#15 的 [#286](https://github.com/StKooofw/RM-EC/pull/286) 在 `8d422dc` 经独立技术复审，Host 204/204、双板 CAN 台架、外置内环回、Robot 共 12 个镜像通过，push 与 PR CI 各 46/46，合入 `5630df7` 同树。

2026-12-28 · #15 双板 CAN 实例补齐 APB 门控丢失后的 TX 隔离、所有权保留和显式恢复。Host 替身已复现并修复，实板故障注入待验。#285 合入后独立技术复审通过，时间顺序见[执行记录](../architecture/execution-log.md)。换手候选 `release/rmec-rc-94f4451` 含 #285，不含本次 CAN 修改。独立换手和 UART 持续吞吐波形待集中安排。

2026-12-27 · #17 正在验证 Board C 注入诊断任务首次派发时的 TIM7 连续性。[执行记录](../architecture/execution-log.md)覆盖 #281–#284。当前换手包固定于 `release/rmec-rc-07c9e45`，不包含之后的诊断停滞、P4 极性和 TIM7 修复。独立换手和新固件实测待集中安排。

2026-12-27 · [双板 UART 115200 分方向实测](HARDWARE_ACCEPTANCE.md#2026-12-27-双板-uart-互连) Debug/Release 4/4。两板原程序已恢复。#277、#278、#279 均独立技术复审并合入，合入 CI 各 42/42。#14 仍为 PARTIAL。

2026-12-27 · #15 [普通模式标准 ID 过滤](HARDWARE_ACCEPTANCE.md#2026-12-27-双板-can-标准-id-过滤)双板 4/4，#275 已合入。保留独立监听及故障注入验收。#274 换手包仍绑定 `0affd5f`，其 MC02 镜像不含 #275，不作为后续版本的运行证据。

2026-12-27 · [#274](https://github.com/StKooofw/RM-EC/pull/274) 已合入 `0affd5f7cf0e335ecfd71ff2864a2cc5e7a9041b`，候选换手改用同提交的 `release/rmec-rc-0affd5f`。原 155e211 包保留供对照。独立创建应用、烧录和运行待集中验收。#15 [MC02 超长 DLC](../architecture/ra04-can-bench-validation.md#mc02-classic-can-接收边界)需保留原始 DLC 的对端。

2026-12-27 · #270 [双板 FIFO](HARDWARE_ACCEPTANCE.md#2026-12-27-双板-can-fifo) 控制器级恢复通过，#15 仍 PARTIAL。#269 互联记录和 #271 SDK 缓存与固定提交下载修复已合入。换手包确认可打开，独立操作待集中安排。

2026-12-27 · [#268 双板 CAN 互联](HARDWARE_ACCEPTANCE.md#2026-12-27-双板-can-互联)合入 `4bb69ed`。#15 已有真实双向收发与恢复证据，仍缺独立波形及故障注入。两板已恢复原程序。

2026-12-26 · #16 [P4 接收启动顺序](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-p4-接收启动顺序)在异步 Flash 实测中消除了无对端时观察到的 RXNE，24 项终态重启通过。V1 双配置 Flash 另完成 24 次启停及互斥检查，真实对端仍待测。

2026-12-26 · 阶段 5 [MC02 P4 发送终态 Flash 验证](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-p4-发送终态-flash-验证)完成 24 个场景和重启。#16 对端和方向波形待测。

2026-12-26 · 阶段 5 [标准 Robot 静默 Flash 故障恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-robot-静默-flash-故障恢复)覆盖双板 Debug/Release，双串口 12 个注入场景、CAN 12 次初始化恢复。#14、#15 线侧验收仍缺对端。

2026-12-26 · 阶段 4 L6 [公共电机服务与 CAN 内环回](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-电机内环回从-flash-启动)在 9845c07 双板 Flash Debug/Release 完成 12 轮反馈及超时失能。#15 真实对端独立验收。

2026-12-26 · 阶段 4 L6 双任务外置应用已完成[双板 Debug/Release Flash 启动](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-topic-与-daemon-从-flash-启动)，34 次完整超时恢复，原镜像已恢复。独立换手仍待本人操作。

2026-12-26 · L6 sensor_guard [ADC 转换失败保护](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-adc-转换失败保护)（15bef68）双板 Debug/Release Flash 实测通过，12 次恢复均须重新使能，4 次 PWM 故障锁定。原镜像均已恢复，外部波形与负载待测。

2026-12-26，[MC02 DMA 失钟恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-mc02-dma-失钟恢复)完成 Flash Debug/Release 双配置及原程序恢复。

2026-12-26，[BMI088 失钟恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-bmi088-失钟恢复)已覆盖双板 SRAM 和正式 Flash，各 12/12。两板均恢复原程序。

2026-12-26，[运行中 PWM 失效](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-运行中-pwm-失效)已通过双板四套实测，独立开发者换手另验。

2026-12-26，[PWM 输出路径失效](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-pwm-输出路径失效)保护已完成双板基线与 Debug/Release 实测，24/24 通过，原程序均已恢复。Board C 首次采集错帧独立保留。

2026-12-26，#13、#15 的[双板电机示例内环回](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-双板电机示例内环回)已覆盖四套 SRAM 载荷，真实总线和独立换手仍待验收。

2026-12-26，#16 的[P4 异步发送终态与重启](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-p4-异步发送终态与重启)已覆盖超时、取消、停止和重新提交。线侧交付与方向时序待实测。

2026-12-26，#16 的[P4 发送失效保护](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-p4-发送失效保护)已在 MC02 Debug/Release 实测。对端、周转波形及异常线侧验收仍开放。

2026-12-26，#15 的[Robot CAN 自动恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-robot-can-自动恢复)已实测。真实 CAN 节点尚未接入。

2026-12-26，#14 在 #256 后完成[Robot 双串口自动恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-robot-双串口自动恢复)实板验证。DBUS 与裁判对端缺失，线侧验收仍开放。

2026-12-26，#14 已补齐[无中断的端口失效检测](HARDWARE_ACCEPTANCE.md#2026-12-26-无中断时读取接收队列)。调用 drain 才检查，真实对端与时延另验。

2026-12-26，#14 [接收中断使能丢失](HARDWARE_ACCEPTANCE.md#2026-12-26-异步-uart-接收中断丢失)已有双板 IRQ 入口保护及停止重启实测。真实 DBUS 与裁判对端仍待接入。

2026-12-26，#251 首轮只读取请求低字节。[全字补测](HARDWARE_ACCEPTANCE.md#2026-12-26-静默模式清除使能请求)覆盖双板 Debug/Release。正常模式及真实负载另验。

2026-12-26，#248 合入 0952059，[双板 Topic 运行恢复](HARDWARE_ACCEPTANCE.md#2026-12-26-双板-topic-运行恢复)通过。#250 组合已实测 SDK 目录联接与应用私有头隔离。独立换手待参与者交回自建应用。

2026-12-26，[fcfa670 双板 Robot](HARDWARE_ACCEPTANCE.md#2026-12-26-双板-robot-静默启动)已完成 SRAM 静默启动和原程序恢复，执行器隔离。#14–#16 仍缺真实对端。独立换手人员已确认未参与实现，待提交外置应用、首构建时间、原始日志与恢复回执。开发快照演练与最终 RC 换手分开验收。

2026-12-26，#243 合入 0654948，MC02 恢复后 S0 全部 16 段匹配。#14 异步 [RE 丢失](HARDWARE_ACCEPTANCE.md#2026-12-26-异步-uart-接收器失效)已通过独立技术复核。#244 已合入 28aa611，CI 42/42。MC02 补测已通过，DBUS 和裁判对端均缺。

2026-12-25，#242 已合入 2aacc52。同步 UART 失效时由调用方停止当前事务，按[接口约定](../modules/uart.md)释放后再初始化，已接受前缀不能当作对端确认。

2026-12-25，#241 已合入 a4821e3，CI 42/42。MC02 [公共输入固定帧](HARDWARE_ACCEPTANCE.md#2026-12-25-公共输入与电机反馈)已实测。换手可选 can_motor_loopback.c，自行构建并核对失能和释放，独立人员实操待验。

2026-12-25，候选 36a5353 已通过 42/42。后续 9b127f3 修复[短暂停请求](HARDWARE_ACCEPTANCE.md#2026-12-25-adc-短暂停与使能)，交接应用应使用新版 sensor_guard.c。双板已补测短暂停请求与 CAN 未入控制器的票据撤销。#14–#16 的真实对端与独立队员换手仍待验。

2026-12-25，#15 [意外 INIT](HARDWARE_ACCEPTANCE.md#2026-12-25-can-意外进入初始化模式)已完成双板静默验证。下一项为隔离台架上的线侧 ACK 与 Bus-Off 恢复。

## 2026-12-25 CAN 交接

[双板实测](HARDWARE_ACCEPTANCE.md#2026-12-25-can1-内部环回与发送确认)基线 74be4b2。新 Robot 的迟到确认修复 96f9b36 需使用配套 ELF，在隔离总线核对确认超时、逐组安全帧及重新使能。#15 保持开放。

## 2026-12-25 L6 示例交接

[Topic 到期失能](HARDWARE_ACCEPTANCE.md#2026-12-25-topic-到期失能)已在 9a0ca19 实测。冻结候选 f0e458f 未含此修复，后续交接采用修复后的版本。#14–#16 线侧验收独立推进。

## 2026-12-24 P4 异步故障恢复

#16 在 5027052 暴露的接收器失效由 a2a2988 修复。原通信包的四项 P4 镜像仅保留对照，现场应换用含此修复的版本。UART、CAN 载荷不受此变更影响。详见[故障实测](HARDWARE_ACCEPTANCE.md#2026-12-24-p4-接收器丢失与双板-uart-故障注入)。

## 2026-12-24 发布候选 5027052

`release/rmec-rc-5027052` 固定 `502705223d19ba8561c8a6be35c522a566e951fe`。#234 独立复核通过。[主线 CI](https://github.com/StKooofw/RM-EC/actions/runs/51580203957) 首次下载 HAL 失败，原提交补跑后共 41/41。源码包 Host 195/195、ARM 16/16，另核两板 PI 与倾角外置应用 Release。相对 6fc0eb2 仅六个组合构建的 HEX 改变，均与分支对应载荷一致。使用 rmec_tilt_t 必须重新编译。

交接目录 `out/rc-5027052/`。源码、L6 独立换手及通信现场包如下。通信包按 TRIALS.csv 使用，11 项已逐字节比对 HEX 并核对扇区。Board C UART 诊断镜像涉及 S0、S1，禁止换用标准 Robot。#14–#16、外部负载、仪器波形、真人换手未完成，不发布。

- `RM-EC-develop-5027052.zip` SHA-256 `ab64fbd027380b4f335e22f641b07efc07840890ae082693adabbcb2831c8a3e`
- `RM-EC-L6-5027052.zip` SHA-256 `03e1f39fa551ca3666f91417305e77f1b94ae3998509584b78da8fdbf641a29a`
- `RM-EC-wire-5027052.zip` SHA-256 `8c465b7bede4fb05d0048c768db0c81eee2b4e16b1abb3a22deb2bb0ff33336e`

## 2026-12-24 发布候选 6fc0eb2

`release/rmec-rc-6fc0eb2` 固定 `6fc0eb206678e9a3a8d5245e9009bac11bef62c2`，含 #232 PID 降额修复。[develop 41/41](https://github.com/StKooofw/RM-EC/actions/runs/51534188291)。源码 ZIP SHA-256 `1858416e9af65b360ad1cdd2bfff13bd25f9392642b12046d7bae7bfa8e6408a`，干净目录 Host 195/195、ARM 16/16。相对 dc38525，四套标准 Robot、两套 CAN 台架和六套 Robot + BMI088 构建的 HEX 改变，带符号 Release 与对应普通版相同。

四套标准 Robot、两套外置 PI 及四套 20 ms 应用逐字节匹配此前实测镜像。组合应用四套及 Board C 静默台架[本轮实测](HARDWARE_ACCEPTANCE.md#2026-12-24-pid-降额与组合应用)并恢复。交接包 `out/rc-6fc0eb2/RM-EC-L6-6fc0eb2.zip` SHA-256 `0eaf142340d0927f25d0a1fbb6d24427caaa04fe98c3e15a36ee3878c897cdbd`。真人换手、#14–#16 对端、外部负载及波形待验，未发布。

## 2026-12-24 发布候选 dc38525

`release/rmec-rc-dc38525` 固定 `dc38525b911a81cafbfd8ffadeef2487c257d947`，包含 #224、#226–#230。[develop 构建 41/41](https://github.com/StKooofw/RM-EC/actions/runs/51530128823)。`main` 保持 `93ec76f6d7b449d34475d98623d6636725d0ed80`。没有正式 Tag 或 Release。

精确源码 ZIP SHA-256 `5be5651856051b35c2e49c63d3cd510bc99e333b107240f1f94620e3922009a6`，干净目录 Host 195/195，标准及组合 ARM 16/16。16 套 HEX 与 `fc9fc11` 逐字节一致，既有实测仍按原试次范围引用。另复建 23 套受影响配置和实测应用。20 ms 外置应用四套、开启缓存的 DMA 两套、双接收口一套均匹配实测 HEX。SPI 四套匹配 #224 构建，原板测只覆盖 Release。多组件 `adc;gpio;pwm;spi` 四套与旧 RC 有差异，不能套用 `adc;pwm` 组合的实测结论。

外置目录 `out/rc-dc38525/` 的 `payload-comparison.json` 列出每项对照来源。交接包 `RM-EC-L6-dc38525.zip` SHA-256 `ca1e07de58bafb1a1ded7396735a93ab8be940823871b156424cb494dfe7dcac`。真人换手、真实通信、外部负载和方向波形仍待验。

## 2026-12-24 L6 模拟换手

独立环境搭建，主控完成双板板载安全闭环实测。真人操作回执和通信对端独立待验。[实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-24-双板外置应用-20-ms)

## 2026-12-24 MC02 SPI2 DMA

#228 的不停机快照已集成。`a55bc1a` 开启缓存后两配置均获得有效样本，Debug 等时判据 14/16。原 Robot 已恢复。[原始结果与限制](../development/HARDWARE_ACCEPTANCE.md#2026-12-24-mc02-dma-开启缓存)

## 2026-12-15 MC02 DMA 不停机采样

`6d82e83` 的独立 DMA 示例按请求保存一次发布。Debug 和 Release 各 16/16 组不停机快照一致，均恢复原镜像。普通双板 BMI088 Debug HEX 与 `0423315` 前的 `db0337be` 基线相同。 [现场记录](HARDWARE_ACCEPTANCE.md#2026-12-15-mc02-dma-不停机快照)

## 2026-12-15 外置应用启动安全

`249b29f` 双板首样本丢弃提前使能请求。Host 复现后修复，ARM Debug/Release 4/4，板载负载 Release 实测及回退通过。MC02 DMA 暂停快照 4/4，非停机仍 PARTIAL。 [现场记录](HARDWARE_ACCEPTANCE.md#2026-12-15-首个-adc-样本与提前使能)

## 2026-12-15 MC02 DMA 复测与探针绑定

`fc9fc11` DMA Release 的整 S0 写后核验通过。连续读取仍有错帧，回退前 `CMD_INFO` 失败，重连后已通过原镜像恢复、完整读回和 16/16 组静默运行检查。双 Horco 同时连接时，整扇区操作要求明确绑定目标板的 USB 序列号。 [现场记录](HARDWARE_ACCEPTANCE.md#2026-12-15-mc02-dma-release-复测)

## 2026-12-15 PR #224 双板 SPI 资源所有权

PR #224 的 `852720b1a15c38947560e96bb26d65d2c2d3cc0e` 已合入 `develop`，实际合并提交 `860e70228ec36cab40ef15794db4df833d75e69f`，合并 Actions 41/41。修复让 MC02 外置 SPI 应用先取得公共 SPI 总线，再执行片选准备，片选准备失败时立即释放总线，并在释放失败时保留 `FAULTED` 状态。Host CTest 为 195/195，Board C/DM-MC02 RTOS Debug/Release 四套 ARM 构建通过。

两板 Release 外置 SPI ID 应用已完成 Horco 实板验收。Board C 与 DM-MC02 均写前双读、候选 Verify、32/32 次 `0x0f` ID 读取、RTOS 运行检查和原镜像恢复通过。合并后完成了对 `852720b` 的独立技术复核，结论 APPROVE，GitHub 正式 Review 记录为空。该工作包状态为 **IMPLEMENTED · SOFTWARE VERIFIED · INDEPENDENTLY REVIEWED · INTEGRATED · HARDWARE VERIFIED**。动态 BMI088 采样、真实外部对端、负载安全和正式发布仍未由本工作包覆盖。现场汇总位于 H 盘 `out/starter-spi-claim/field/spi-id-20261215/SPI-ID-FIELD-RESULT.json`，SHA-256 `89dea51b2bd3e301e3594ca85ceea8fe9b0ef3ff210cde05851ea3d4bfa0aeb1`。 [PR #224](https://github.com/StKooofw/RM-EC/pull/224) · [集中验收](HARDWARE_ACCEPTANCE.md#2026-12-15-pr-224-双板-spi-资源所有权实板验收)

## 2026-12-14 当前 RC 的板载安全链

`fc9fc11329503ddb2bec8193944a7d5e332b73c8` 的两板外置 ADC→Topic→PWM Release 各通过七项实板安全状态和输出检查。两板原镜像已恢复并运行。当前集中交付包已包含本次两份同字节候选，按 `field-sensor-guard/FIELD-RESULT.json` 关联新增证据。真实外部负载、通信对端、ADC 标定、RGB 波形和独立队员换手继续待现场。 [实板记录](HARDWARE_ACCEPTANCE.md#2026-12-14-rc-fc9fc11-adc-topic-pwm-安全链)

## 2026-12-14 发布候选 fc9fc11 与集中验收

`release/rmec-rc-fc9fc11` 固定 `fc9fc11329503ddb2bec8193944a7d5e332b73c8`，包含 #210 启动顺序、#212 输出隔离、#214–#215 PWM 停用、#217 和 #219 双板 ADC 异常恢复。`main` 为 `93ec76f6d7b449d34475d98623d6636725d0ed80`。`84287c4` 仍作为前一候选保留。 [同 SHA develop CI 41/41](https://github.com/StKooofw/RM-EC/actions/runs/49300452127)

精确源码 ZIP SHA-256 `5ebe94c0d9b197bc6aa848c4c5df1e4566f12209e88f5b9541821c468fa45d5b`。空目录复建 Host 194/194、标准及组合 ARM 16/16，另有专项与外置应用 ARM 50/50。同批两板 Robot＋BMI088 Debug/Release 四份固件已实测启动、传感器消费和受控静默失能，原镜像全部恢复。 [实板记录](HARDWARE_ACCEPTANCE.md#2026-12-14-rc-fc9fc11-双板-robot-与-bmi088)

现场与换手 ZIP `out/rc-fc9fc11/RM-EC-RC-fc9fc11-field-handoff.zip`，SHA-256 `e4baf7f1ac53e1f33094d45278ca84413986337ead4b9c4c38da2e4240c4a2dc`。包内固件 ZIP 有 66 个配置，另有 #14–#16 的 11 个通信试次及配对 ELF。按 `START-HERE.md` 开始。真实通信、ADC 标定、RGB 波形、外部负载安全和独立队员实板换手仍待验。正式 Release 与 Tag 尚未创建。

## DM-MC02 ADC 超时后的停止确认

PR #219 合入 `develop` `cc2e5b9ff9a292ab8d02f4f0925c735d02ad09d6`。ADC1 转换超时后确认硬件停止再允许新请求。Host 194/194，MC02 外置 Debug/Release 2/2，两份镜像均通过正常采样、独立整 S0 读回及原镜像恢复。Debug 另验证受控超时后新转换。真实输入精度、对端、负载、独立队员换手和正式发布仍按集中验收。 [实板记录](HARDWARE_ACCEPTANCE.md#dm-mc02-adc-超时后的停止确认)

## Board C ADC 转换超时隔离与恢复

PR #217 修复 Board C 的转换超时路径，合入 `develop` `3b0d6713ef2af9939a4c33d30dbcf36552817d54`。Host 192/192，相关 ARM 3/3。外置采样 Debug/Release 在 Board C 通过三通道运行和恢复原镜像，Debug 另验证 ADC3 受控超时后的恢复与 ADC1 持续采样。实际输入标定、真实对端、外部负载和独立换手仍按集中验收执行。 [实板记录](HARDWARE_ACCEPTANCE.md#board-c-adc-转换超时隔离与恢复)

## 双板 PWM 停用再次确认

PR #215 已合入 `develop` `1f02dc934cccea4783b5fe6e2681bd53d6b240a7`。Host 191/191，两板标准 Robot Debug/Release 4/4 与既有候选 HEX 相同。两板外置 ADC→PWM Release 均通过 7/7 个板端检查点和原镜像回退。实际负载及线侧验证继续待现场。 [实板记录](HARDWARE_ACCEPTANCE.md#双板-pwm-停用再次确认)

## 双板 L6 输出隔离与输入恢复

PR #212 增加隔离确认接口，并允许 `recover()` 在输入不可用时重新尝试隔离。功能合并提交 `2f0f3f633e578260b4346d28a3699e34a66ed19a`。Host 191/191、双板外置应用 Debug/Release 4/4。两板替身回调与板载 ADC→PWM 试次分别为 5/5、7/7，原镜像均已恢复。实际负载、对端通信、独立换手及正式发布仍待现场。 [实板记录](HARDWARE_ACCEPTANCE.md#双板-l6-输出隔离与输入恢复)

## 2026-12-14 双板启动次序与通信候选调整

PR #210 令两板 Bootstrap 先于最高优先级外置应用运行，完成 Core 启动后恢复原优先级。功能合并于 `194887316d611f235d53160da4f1c9eb9d95d703`，Host 191/191、双板 Robot Debug/Release 4/4、PR 和 Push CI 各 41/41。两板外置 Debug 实际首次进入、持续调度和原镜像回退通过。当前 #14、#15 的七个 RTOS 候选已重新冻结并保留配对符号；四份 #16 裸机 P4 HEX 与既有现场包字节一致。真实对端、负载安全、独立队员换手及正式发布仍待现场。 [实板记录](HARDWARE_ACCEPTANCE.md#2026-12-14-双板最高优先级应用启动顺序) · [合并 CI](https://github.com/StKooofw/RM-EC/actions/runs/49272721325)

## 2026-12-14 双板关键故障留存

PR #207 在公共诊断中加入独立的首次 FATAL、最近 FATAL 和最近 ERROR 内存记录，参考应用已接入。`develop` 合并提交 `b10099d362d37846781f42e391a0729c6e6d38b9`，Host 191/191，双板 Robot Debug/Release 4/4，合并 CI 41/41。两板四份镜像完成静默运行和回退，Debug 完成板端软件注入读取。外置日志接收、#14–#16 真实线侧、负载安全和独立队员换手仍待现场。 [实板记录](HARDWARE_ACCEPTANCE.md#2026-12-14-双板关键故障保留) · [合并 CI](https://github.com/StKooofw/RM-EC/actions/runs/49264526164)

## 2026-12-14 双板参考应用启动诊断

PR #205 已合入 `develop` `efbca2e524e7aa613115afd3c74a16e70d6583cd`，轮式参考应用记录 CAN 启动重试、恢复与终止清理。Host 191/191，两板 ARM Debug/Release 4/4，合并 CI 41/41。Board C Debug 和 DM-MC02 Release 正常静默启动通过，Board C 另通过板端软件注入下的 FATAL 导出和 CAN 资源释放。真实通信与实物故障仍按 #14–#16 验收。 [实板记录](HARDWARE_ACCEPTANCE.md#2026-12-14-双板参考应用启动诊断) · [合并 CI](https://github.com/StKooofw/RM-EC/actions/runs/49258883321)

## 2026-12-14 双板外置 CAN Release 与 P4 隔离修复

`develop` `4b994752426a7a491e4d93f3bebdee254a9794d5` 合入 #203，覆盖外置 P4 RX 硬件错误后的隔离和资源释放。Host 190/190，合并 CI 41/41。修订后 P4 RX Release 和双板外置 CAN Release 取得正常启停、写后对账和原镜像回退证据。现有 `84287c4` RC 之后的生产代码差异限于外置 UART RX 和 P4 RX 两个示例。#14–#16 的实际对端场景、实际负载安全恢复和独立队员换手仍待采证。 [实板记录](HARDWARE_ACCEPTANCE.md#2026-12-14-双板外置-can-release-与-p4-隔离修复) · [合并 CI](https://github.com/StKooofw/RM-EC/actions/runs/49252730604)

## 2026-12-14 双板外置 UART RX 与 DM-MC02 P4 RS485 实板

PR #201 修复外置 UART RX 在初始化硬件故障或停止失败后遗漏的释放步骤，已合入 `develop` `80f781fb42e89c228fbfaae1d031ed2c16c4a485`。Host 189/189，双板外置应用 ARM Debug/Release 4/4，合并 CI 41/41。四份 UART RX 镜像和 DM-MC02 P4 RS485 RX-only Release 均完成烧录、实板启停和回退。真实对端和异常恢复由 #14–#16 单独验收，独立队员换手及正式发布仍待现场。 [实板记录](HARDWARE_ACCEPTANCE.md#2026-12-14-双板外置-uart-rx-与-dm-mc02-p4-rs485-启停) · [合并 CI](https://github.com/StKooofw/RM-EC/actions/runs/49248648970)

## 2026-12-14 发布候选 84287c4 与集中换手

`release/rmec-rc-84287c4` 固定 `84287c44e6b65f7645e25893fba9612b1ab9e1de`，包含 #194 Topic/Daemon 过期失能、#195 外置 GPIO、#196 独立 SPI 与 #197 ADC 过期使能修复。保留 `release/rmec-rc-5a46dad` 作为上一候选。`main` 仍为 `93ec76f6d7b449d34475d98623d6636725d0ed80`。

源码 ZIP SHA-256 `fcb2861af390d5a8bf53e389b26636d338c0730f35badd6375ebb6436c46e783`，配套固件 ZIP `2e0be69497b055895a62f0470d25aa3cc27731da3e1bd4625bea7a375ef8d035`。H 盘干净复建 Host 188/188、ARM 42/42。18 套原配置与上一候选 HEX 相同，24 套仓库外应用与各自原构建逐字节一致，含 8 套直接匹配 #194–#197 板端试次的 Release 镜像。固件 ZIP 的 173 项全部通过包内核验。ClangCL DMA 1/1 见[同 SHA develop CI 41/41](https://github.com/StKooofw/RM-EC/actions/runs/49164706140)。

团队换手从 `out/rc-rebuild-84287c4/DEVELOPER-HANDOFF.md` 开始。本机将示例周期改为 20 ms 后通过双板 Debug/Release 4/4，换手队员仍需独立提交运行及回退回执。真实 DBUS／裁判输入、活动 CAN 对端、P4 RS485、实际负载与正式发布继续按原门禁执行。 [集中验收](HARDWARE_ACCEPTANCE.md) · [换手回执](team_workflow.md#换手回执)

同批 MC02 的 #15 台架 Debug HEX 与集中验收镜像完全相同，实测 16/16 控制器内部环回与静默恢复。原镜像已恢复，线侧 ACK、活动对端和 Bus-Off 恢复继续待验。 [MC02 实板记录](HARDWARE_ACCEPTANCE.md#2026-12-14-dm-mc02-rc-84287c4-can-控制器静默内环回)

同一 RC 的 MC02 外置 BMI088 应用通过板载持续采样，18 组非停机观察中 10 组新鲜、稳定，原镜像已恢复。姿态标定和故障恢复按各自试次验收。 [外置应用实板记录](HARDWARE_ACCEPTANCE.md#2026-12-14-dm-mc02-rc-84287c4-外置-bmi088-复验)

## 2026-12-14 发布候选 5a46dad 与 MC02 运行复验

`release/rmec-rc-5a46dad` 固定 `5a46dad544eb0301681f8e62a43d09e1158c5430`。相对 `7095723` 只有路线与台账差异。精确源码包在 H 盘干净目录复建 Host 188/188、ARM 30/30，30 个 HEX 与实测或已核验基准逐字节一致。[同 SHA develop Actions 41/41](https://github.com/StKooofw/RM-EC/actions/runs/49145784277)，含 ClangCL DMA 1/1。源码 ZIP SHA-256 `06e078ad766a0463712ff249163b3bae26fdc6a163eefd5cffe6090b0f26917c`，配套固件 ZIP `e0aeaeb6f94b4f40510af5e1e7dfd3f1e16def0642f69f41034417b123590c8a`，产物和换手入口在 `out/rc-rebuild-5a46dad/`。

MC02 Robot＋BMI088 Release 完成本轮 Verify、整 S0 双读、12/12 组板端运行与原镜像回退。Debug 保留逐字节相同的实板证据。#14 UART 缺真实 DBUS、裁判源与采集，#15 CAN 缺活动对端及线侧采样，#16 P4 RS485 缺对端及方向和差分采样。真实负载安全闭环和独立队员实板换手仍待回执。`main` 仍为 `93ec76f6d7b449d34475d98623d6636725d0ed80`，现阶段未正式发布。 [现场证据](HARDWARE_ACCEPTANCE.md#2026-12-14-dm-mc02-rc-5a46dad-robot-bmi088-release-与回退)

Board C 补齐 `5a46dad` 的 Robot＋BMI088 Debug/Release 实板证据。双镜像各 12/12 组静默运行，候选和恢复均通过 Verify 与整 S0–S2 对账。 [Board C 实板记录](HARDWARE_ACCEPTANCE.md#2026-12-14-board-c-rc-5a46dad-robot-bmi088-debugrelease-实板复验)

MC02 `5a46dad` 的 INFRA Release 已通过真实 IWDG 复位、RCC 复位原因记录及诊断任务恢复，完成原镜像回退。外部 UART 日志和负载安全闭环仍待验。 [MC02 实板记录](HARDWARE_ACCEPTANCE.md#2026-12-14-dm-mc02-rc-5a46dad-独立看门狗复位与诊断恢复)

Board C INFRA Release 已通过 RC `5a46dad` 的任务超预算与稳定恢复、TIM7 ISR 诊断积压及 IWDG 复位与恢复实测。写后及回退均通过完整 S0 核验。 [实板记录](HARDWARE_ACCEPTANCE.md#2026-12-14-board-c-rc-5a46dad-诊断负载isr-积压与看门狗复位)

同批 DM-MC02 INFRA Release 已验证超预算、撤负载和 TIM23 ISR 积压后的恢复。驻板镜像恢复后 16/16 组运行通过。 [实板记录](HARDWARE_ACCEPTANCE.md#2026-12-14-dm-mc02-rc-5a46dad-诊断负载与-isr-积压)

## 2026-12-14 发布候选 7095723

`release/rmec-rc-7095723` 固定 `70957237b1699fcac26544ba3f0b77da997e95dc`，包含 #184–#188 的板载 I2C、外置 PWM、ADC 和 Topic 失能恢复成果。[同 SHA develop CI 41/41](https://github.com/StKooofw/RM-EC/actions/runs/49143418948)。干净源码包复建 Host 188/188、ClangCL DMA 1/1、ARM 30/30。18 套原 RC 配置全部与 `79a0895` 相同，12 套外置程序与经核验的对应版本逐字节一致。源码 ZIP SHA-256 `2e61100ff4991c6fade4c8643a7b9f05c8e4712c567f292cc8ff358eb9d2fc22`，配套固件 ZIP `4662007db27aa0cb1a183d38ec19d8a29c6951572792767ddb8744f278761790`。

双板 PWM 与 ADC→Topic→PWM 的板载失能、安全恢复和显式重新使能均有匹配 HEX 的 Flash 证据。#14–#16 保留独立通信批次和原镜像清单，11 个试次的归档与固件已对账。新候选源码、固件、复建日志和换手步骤见 `out/rc-rebuild-7095723/`。未参与实现的队员换手、真实通信、实际负载和发布仍待验。`main` 为 `93ec76f6d7b449d34475d98623d6636725d0ed80`。 [双板证据](HARDWARE_ACCEPTANCE.md) · [换手条件](team_workflow.md#换手回执)

## 2026-12-13 SPI2 修复、UART 补测与当前 RC

#181 已合入 `develop` 的 `79a0895f991fd313cfe1d4dcd9c9ee5285f0eddf`，独立技术复核通过，[合并 CI 41/41](https://github.com/StKooofw/RM-EC/actions/runs/49128418792)。同 SHA 的 `release/rmec-rc-79a0895` [CI 41/41](https://github.com/StKooofw/RM-EC/actions/runs/49129109217)。精确源码包 SHA-256 `347dd7d800243fd93562e252000c406ffb789387f2f26c68e7b5fddf00efcaeb`，干净目录复建 Host 187/187、DMA 1/1、ARM 18/18。四份标准 Robot HEX 和其余八份对应产物沿用上一候选相同字节，变化集中于六份 DM-MC02 BMI088 配置。

修复版 MC02 SPI2 DMA Debug/Release 与 RC Robot BMI088 Debug/Release 已完成 Flash 启动与采样。#182 的 USART1 RX 启停 Flash 补测合入 `38d9840424fbbff57a158fe415fd82f68fee1ea7`，[合并 CI 41/41](https://github.com/StKooofw/RM-EC/actions/runs/49129316759)。真实 UART/CAN/RS485 对端、实际负载安全恢复、未参与实现的队员独立换手和正式发布仍待验。 [集中验收](HARDWARE_ACCEPTANCE.md#2026-12-13-dm-mc02-修复版-spi2-dma-debug-与-rc-robot-bmi088-debugrelease)

## 2026-12-13 外置通信应用交付状态

现场基线为 `develop` `b390b6502a196a5497a8ec94560044910084fcb6`，#173–#175 已集成外置 CAN、UART RX 及 MC02 P4 RS485。合并后 CI [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48809943261)。同提交从干净源码包复建 Host 187/187、标准 ARM 10/10，四份标准 Robot HEX 与 RC `8335026` 相同。DM-MC02 的 FDCAN1 静默及 P4 RS485 RX-only 启停已实测；USART1 RX 候选在写入时失联，原镜像完整恢复并正常运行。#14–#16 的真实对端、独立队员换手和正式发布仍待验。 [集中验收](HARDWARE_ACCEPTANCE.md#dm-mc02-外置应用通信资源启停与回退)

## 2026-12-11 双板 L6 实板验收状态

本批 `develop` 基线为 PR #169 合并提交 `8b7031a4cb21639d35f0e630d540d2cc79562b25`，CI [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48780889748)。`main` 为 `93ec76f6d7b449d34475d98623d6636725d0ed80`，RC 为 `8335026138da018ef9d9cd88a3fb6f5accfe99e7`。双板 L6 周期示例 Debug/Release 的启动、周期发布及合成输入恢复硬件子项 **PASS WITH CONDITIONS**。双板标准 Robot Debug/Release 的静默启动已验证。Board C 早先误写 S2、DM-MC02 首次回退时调试链路中断均已按完整读回证据恢复原镜像。Board C 外置 L6 BMI088 Release 已收到板载传感器新鲜样本。真实 UART/CAN/RS485、实际负载下安全行为和独立人员换手仍待验。 [集中验收](HARDWARE_ACCEPTANCE.md#2026-12-11-双板-l6-周期应用运行及恢复)

## 2026-12-11 当前交付基线

远端 `develop` 已推进到 `ec539c9c96725b172ddd4e7c2cee2cbce124db7a`，合并 PR #163 后的 develop Actions `48752564924` 为 41/41。PR #163 修复外置应用 Horco 附加配置中的固定 OpenOCD 日志路径，未改变固件。当前发布分支 `release/rmec-rc-8335026` 仍为固件候选 `8335026138da018ef9d9cd88a3fb6f5accfe99e7`，`main` 仍为 `93ec76f6d7b449d34475d98623d6636725d0ed80`。精确源码包 `H:\rm27\worktrees\RM-EC\out\rebuild-source-0301ab3\RM-EC-develop-0301ab3.zip` 绑定前一交付基线 `0301ab3`，ZIP SHA-256 为 `BD54FD181DC6888CA06DD7B8199154497C57C0FA810CC2CDCC1D451E6CC70350`。当前固件仍沿用 RC `8335026` 的 Host 185/185、ARM 和 HEX 证据，`ec539c9` 的本地源码包需在下一次 H 盘归档中重新生成。实板 UART/CAN/RS485、完整 Robot Release 运行态、开发者换手和正式发布仍待验。

## 当前集成与集中验收

本批基线为 `develop` `0f3aadd2ab5016a469d1a528eece8af417aa16cc`，发布分支 `main` 为 `93ec76f6d7b449d34475d98623d6636725d0ed80`。#152–#155 已集成双板外置 BMI088、Release 类型调试 ELF、Task Registry 观测和 Windows FreeRTOS 长路径修复。#156 新增 Board C/DM-MC02 外置应用的 VS Code/Horco 调试入口，#158 校正 Horco COM 归属，#159 记录 Board C S0/S1 只读预检。以上提交均通过对应 CI，硬件功能仍按现场批次区分。

2026-12-11 Horco 只读身份核验确认 `8147221232`/COM11 为 Board C STM32F407、`0340448332`/COM5 为 DM-MC02 STM32H723。DPIDR 分别为 `0x2BA01477` 和 `0x6BA02477`。本轮没有 Flash 或运行态操作，功能验收仍按现场批次保持 `HARDWARE VERIFICATION PENDING`。

同日 Board C S0/S1 各完成两次 Horco 只读整扇区读取，四份退出码为 0，逐字节一致。S0 SHA-256 为 `cff1d96b102cba48a6b2b31412eb8e2817f981d7485fce158f2ecca3f68fc239`，S1 SHA-256 为 `e982c7a52921af9e87bc7676e43b4c6cc9869ffe787fa35c8c325390ec2aa4fb`。针对 RC `8335026` 的 Board C Robot Debug 候选已离线生成候选和恢复整扇区文件，尚未写入或运行验证。

驻板 MC02 Robot Release `979a11dbfd4776182532ef697893c1106048e01f` 的 Flash Verify 和完整 S0 对账通过，非停机静默运行独立取得 10/10 样本。停核试次为 1/10，HID 重复响应的物理来源待定位。Issue #18 已关闭。双板 INFRA 线侧、#14–#16 真实通信和新版 L6 实板及独立人员换手进入后续集中验收。相关镜像、原始数据要求与回执索引存于工作目录 `out/field-acceptance-batch/`。 [现场验收](HARDWARE_ACCEPTANCE.md)

`f11b6c408357d6f59d7dca6472b78ecde0679632` 的源码包 SHA-256 为 `2a16eecb02b6b6102e7d7b355ebc4799ccbfa8fa8b4950c1de110b6d0d9ea001`。从 H 盘干净目录完成 Host 185/185。固件矩阵沿用 `8335026` 的标准 ARM 10/10、Robot＋BMI088 6/6 和 16 份 HEX 对账，VS Code 调试入口只改开发工作流。集中验收通信包已绑定 RC `8335026`，实板和换手仍 **HARDWARE VERIFICATION PENDING**。

## 2026-12-10 develop `ff268f5` 精确源码包独立复建

当前远端 `develop` `ff268f527799ede79ef214f540b9319da2c0d3b6` 的源码包 `RM-EC-develop-ff268f5.zip` SHA-256 为 `b2ea487e78667856aa9117818545fe575bd0228683d4f3d620dfc9d775427abe`，包含 533 个源码文件及 manifest，共 534 项。H 盘空目录复建通过 Host CTest 184/184、标准双板 ARM 10/10、Robot/BMI088 Debug/Release 与 Release 符号配置 6/6；16 个 ELF/MAP/HEX 通过 System Core 门禁和 ELF 重导 HEX 对账，构建警告为 0。证据目录 `H:\rm27\worktrees\RM-EC\out\rebuild-source-ff268f5\`，构建日志 SHA-256 `2ac5b0a8833f06578191b78aeab1444a2f42cf530a0835f1c10505ff87a517ea`，复建摘要 SHA-256 `a35b7cd9bf64cf7cd4ca71ee7e227764c6f0fbb4272523e3daa31bf338ec014c`。该交付达到 **SOFTWARE VERIFIED**，尚未 **RELEASED** 或 **HARDWARE VERIFIED**。

## 2026-12-10 远端 develop 源码包独立复建

远端 `develop` `4ceeee4da261bfd8d25e2fbe2c8da770f5fcefb1` 已生成精确绑定的源码包 `RM-EC-develop-4ceeee4.zip`，SHA-256 `24aa315938f355a23fff8d0490f77b6f1515d91452679940822846716cda06c3`。包含 533 个源码文件及 manifest，共 534 项。H 盘空目录复建通过 Host CTest 184/184、标准双板 ARM 10/10、Robot/BMI088 Debug/Release 与 Release 符号配置 6/6；16 个 ELF/MAP/HEX 通过 System Core prelink/postlink 门禁与 ELF 重导 HEX 对账，构建警告为 0。复建日志、摘要和空目录位于 `H:\rm27\worktrees\RM-EC\out\rebuild-source-4ceeee4\`。该交付达到 **SOFTWARE VERIFIED**，尚未 **RELEASED**。

## 当前执行范围

项目所有者确认其开发工作已完成审阅。今后项目所有者或其 Codex 工作流交付的 PR 通过代码、CI、依赖及适用验收检查即可推进合并。涉及其他队员交付的改动按非作者评审流程处理。下文较早快照中的团队审阅状态以当时要求为准。 [现行协作规范](../../CONTRIBUTING.md#提交与-pr)

## 2026-12-10 远端状态与交付队列历史快照

本次实时核验的仓库为 `StKooofw/RM-EC`。远端 `main` 为 `93ec76f6d7b449d34475d98623d6636725d0ed80`，远端 `develop` 为 `c2d56111d972ca4684504f4859f93ba795564100`，`develop` 包含 `main`。`develop` 同 SHA Actions 运行 `48529056269` 成功，41/41。Issue #13–#17 保持 OPEN，Issue #18 为 CLOSED。当前唯一开放 PR 是 #134。

PR #134 的远端 head 为 `a804adb966c803a9f8364d552e124ba5c07a3099`，base 仍锁在旧 `develop` `d3247c5b8d3628e93592ad660337ae139936704c`，PR 为草稿且 GitHub 报告 `DIRTY`。该 head 的 Actions `48538276192` 成功，41/41。分支需要先与当前 `develop` 核对并解决差异，不能把旧 base 的 PR 状态当成已可集成。

PR #136 已将 L6 通用应用状态与安全服务集成至 `develop`，状态为 **IMPLEMENTED / SOFTWARE VERIFIED / INTEGRATED**。实板消费者验收和独立开发者换手仍 **NOT TESTED**。2026-12-10 MC02 Horco 数据线更换后的只读采样为五个独立会话 50/50 轮成功，CPU 与任务计数推进、故障寄存器为零；此前同流程已复现 DAP 错帧，因此物理重复报告来源仍 **UNKNOWN**，不视为根因修复。Board C Topic/Daemon 现场记录为 `PASS WITH CONDITIONS`，MC02 Topic/Daemon Debug/Release 现场记录为 `PASS WITH CONDITIONS`。真实 UART、CAN 和 MC02 RS485 对端测试均为 **HARDWARE VERIFICATION PENDING**。MC02 Flash 操作不受长期 Issue #18 阻塞，但每次操作仍按目标、供电、隔离、备份、恢复件和写后核验流程逐次确认。

固定源码包 `RM-EC-develop-c2d5611.zip` 已绑定远端 `develop` SHA `c2d56111d972ca4684504f4859f93ba795564100`，ZIP SHA-256 `cf13f9a1c2c06a99d91b89ddb9aa4c8c6bf69db3a117e6bfd37a8d9ea7c9b23`。归档含 533 个源码文件和 manifest 共 534 项，manifest SHA-256 `2b740e59fe90d5a770a3bd778973c81615d1bd98e442dfbe9cca042b4f19c684`。H 盘独立空目录复建 Host CTest 184/184，标准双板 ARM 10/10，System Core prelink/postlink 和 ELF/MAP/HEX 独立对账通过。产物哈希索引及复建摘要位于 `out/team/rebuild-c2d5611/`，完整构建目录在 `H:\rm27\outputs\rmec-source-rebuild-c2d5611-msvc`。源码包复建为 **SOFTWARE VERIFIED**，未进行现场换手、未发布。下一项为处理 PR #134 与当前 develop 的基线漂移，先审查合并树和三点差异，再同步 base 并重跑其同 SHA 检查。

## 2026-12-10 L6 安全服务集成快照（develop `a235b9b`）

该历史快照记录 PR #136 的 L6 应用状态与安全服务合并到 `ad108094347c03f4441677c297c91cc29743b279`，以及 PR #137 台账提交 `a235b9b43f9205bce1cfbfe173289801b1f608bf`。PR #136 的 push/PR Actions 各 41/41，合并后 Actions 48519448401 41/41。Host CTest 184/184、双板外置应用 Debug/Release 4/4、System Core prelink/postlink 和独立 HEX 导出对账通过。固定源码包 `RM-EC-develop-a235b9.zip` SHA-256 `0f03eba4226232748cd19a6194598ad9cf9672ef8028ac3e65637a3fe1992b13`，提交绑定通过。现场包 r4 SHA-256 `22f13ce7ec1ec0f223e663026dc4b3fdd029d323db791452b1cbb31d5ad07753`，源码与日志位于 H 盘。

L6 安全服务已 **IMPLEMENTED / SOFTWARE VERIFIED / INTEGRATED**。实板观察和独立开发者换手仍 **NOT TESTED**。已备妥 UART、CAN、MC02 RS485 软件候选包。下一项按 #14/#15/#16 现场窗口继续推进，真实对端验收保持 **HARDWARE VERIFICATION PENDING**。MC02 当前 Release 的 CMSIS-DAP 错帧来源仍 **UNKNOWN**，本调查未触及 Flash。Issue #18 **CLOSED**.

本段记录的是原线缆复测时第 3 轮出现 `expected 2, got 54` 的历史状态。后续更换数据线并固定绑定 MC02 Horco 序列号后，五个独立会话共 50/50 轮只读采样通过，CPU 与任务计数持续推进，Flash 未写入。由于先前错帧仍可复现，故障物理来源仍为 **UNKNOWN**。PR #134 当前 head、base 与 Actions 见本节顶部实时状态。 [PR #134](https://github.com/StKooofw/RM-EC/pull/134)

RM-EC 长期目标保持 **ACTIVE**。Issue #18 已于 2026-12-10 关闭，Horco 单工具路径不再受额外独立探针条件约束。DM-MC02 常规固件写入按项目流程逐次核对目标、供电、隔离、候选覆盖扇区、备份、恢复件和写后验证。#14–#16 的真实对端项目按各自现场条件标记 **HARDWARE VERIFICATION PENDING**，不标记为整个工作流或项目停工。

MC02 最新 Robot Debug/Release 试次的具体状态见下方 2026-12-10 现场追加记录。Release 写入异常只影响该次 Flash 内容核验和恢复，不改变长期目标状态。

本台账中早于 2026-12-10 的状态表和执行段落保留为历史快照，其中 Issue #18 的 OPEN/BLOCKED 只适用于标注日期。当前 Issue 与实板状态以本节和最新的 2026-12-10 记录为准。

## 2026-12-10 `develop` 核验

PR #132 合并后远端 `develop`=`b3c22781064ddb1e34dc15503880fbcde52605e7`，同 SHA Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48432880380) 成功；`main`=`93ec76f6d7b449d34475d98623d6636725d0ed80`，`develop` 包含 `main`。Issue #13–#17 OPEN，#18 CLOSED。当前 PR 状态以 GitHub 实时页面为准。

| 交付 | 合并 SHA / Actions | 验证范围 |
|---|---|---|
| [#68 Board C 独立 RGB](https://github.com/StKooofw/RM-EC/pull/68) | `a0de94444f8db9d3c351f69d35dc96ab2a13f899` · [39/39](https://github.com/StKooofw/RM-EC/actions/runs/48143255879) | Host 182/182、工程 Python 83/83，独立 RGB 与 Sensor Debug/Release 4/4。RGB HEX 与既有寄存器和回退证据一致。示波器波形仍待采证。 |
| [#70 双板达妙只收监督](https://github.com/StKooofw/RM-EC/pull/70) | `2d360dd19fd98d371acb6bc2faec68b0dc9eb592` · [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48144642588) | Host 183/183、双板 listener Debug/Release 4/4。四份 ELF/MAP/HEX 已对账。真实达妙对端和恢复待验。 |
| [#118 双任务 Topic/Daemon 应用示例](https://github.com/StKooofw/RM-EC/pull/118) | `f88a8acd0d92eaa123a9d23fd7221ace2bc463ac` · [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48254789935) | 双任务仓库外应用构建、源码清单和开发说明已集成。PR head `d254626c2e09b07c2fdbe1bb04b0fdd0a02cc496` 的 PR Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48254286326)。双板 Debug/Release 4/4，HEX 与现场候选逐字节一致。硬件调度实测 **NOT TESTED**。 |
| `develop` 固定提交源码包复建 | `4ed1fa9ac9894456896ee5e0d8f532c8be68a81d` · [Actions 41/41](https://github.com/StKooofw/RM-EC/actions/runs/48256698895) | 529 文件源码包摘要和提交绑定通过。空目录 Host CTest 183/183，双板 ARM 10/10；30 个 ELF/MAP/HEX 均生成并记录 SHA-256。ZIP SHA-256 `97e19a482c685dc307a51efb149af947118f7c942f2c116574e14b60555edf91`。H 盘本地归档 `out/team/rebuild-4ed1fa9/` 含源码包、CTest 原始日志、产物哈希表和复建摘要。实板 **NOT TESTED**，未发布。 |
| PR #121 双板 Flash 扇区预检 | `b75f302e578141f30024f9fa987a8e4367f363ef` · [Actions 41/41](https://github.com/StKooofw/RM-EC/actions/runs/48318588300) | 新增双板离线完整扇区候选/恢复镜像生成工具；工程测试 87/87，Board C/DM-MC02 历史扇区输入回放 4/4。仅验证离线数据处理，不放行当前写入，也不改变 Issue #18。 |
| PR #122 双板 Topic/Daemon 现场包记录 | `713a5253d83a687afa98f6c6633946bcc05b3445` · [Actions 41/41](https://github.com/StKooofw/RM-EC/actions/runs/48322514125) | 登记四份候选镜像、Sector 0 写前双读/恢复步骤、观测判据和回执。现场包 67 个归档成员，66 个文件 SHA 索引验证通过，ZIP SHA-256 `33ff1d64d18a1628e2ed4ec84ea4293c777253e0a73069e9063b006876532ebf`。本轮硬件未执行，Board C NOT TESTED，MC02 当前试次准入 BLOCKED。 |
| PR #123 Topic/Daemon 现场包 r2 修订 | `84ee578a274d1f001ebbeb6056d0789b1b9fd8e6` · [Actions 41/41](https://github.com/StKooofw/RM-EC/actions/runs/48331154706) | 现场包 r2 SHA-256 `aad0b3a42d885fbe9454e647d06ea342a13da33e58036fd7d3c6bb832836a48e`，67 个成员、66 个分项哈希通过。更新当前 develop 基线和 MC02 准入说明，固件 HEX 未改变。 |
| `develop` 固定源码包与 r5 现场候选 | `4ca7d1b544d7295d0deff9aa1fc443d64d767b52` · [Actions 41/41](https://github.com/StKooofw/RM-EC/actions/runs/48353742109) | 源码 ZIP SHA-256 `b4608a49dd0ba57602e4d5725fdd666acaac8f96e107e4aacafc5e2313fc150d`，530 项提交绑定通过；Host CTest 183/183、标准 ARM 10/10，外置 Topic/Daemon ARM 4/4。r5 现场包 SHA-256 `3b98036d299517e16d5ecaec7d297f7be03eb55026965b7aa9bcff9ffca9106f`，51 项清单与 52 个 ZIP 成员已逐项复核，解包步骤已修正。Board C NOT TESTED，MC02 BLOCKED，Team Drive 上传未完成。|
| PR #127 r5 现场说明路径纠偏 | `e528724e870afb0ba7725442c4c767b4dc7c929b` · [Actions 41/41](https://github.com/StKooofw/RM-EC/actions/runs/48370129812) | PR head `38ad2502f52ea05c678c56f7d5a70f892641d30d` 的 push/PR Actions 各 41/41。仅修正文档和现场包解包路径。merge commit `e528724e870afb0ba7725442c4c767b4dc7c929b` 保留提交祖先关系。现场包仍绑定固件源码 `4ca7d1b`，Board C NOT TESTED，MC02 写入仍 BLOCKED。|
| PR #128 依赖台账更新 | `1649330043076593fcd5a064af408c840c7fee07` · [Actions 41/41](https://github.com/StKooofw/RM-EC/actions/runs/48374752962) | PR head `7f62a029a59fd9126f6fac2acf3f3882d0f1f75b` 的 push/PR Actions 各 41/41。登记当时开放 PR 的准确 base/head、CI 和依赖关系。|
| PR #3 RA-02 Horco 门禁说明 | `bfa4518ab01c6c107933ff26187e3054a9a519c5` · [Actions 41/41](https://github.com/StKooofw/RM-EC/actions/runs/48376436973) | PR head `0bc95f2682d4cd786fb5f2128c573cd05dcf5726` 的 push/PR Actions 各 41/41。保留 11 月历史离线证据，明确 12 月 4 日 Horco 单工具决定覆盖旧独立探针前置要求。Issue #18 仍 OPEN，逐次写入仍按当次准入。|
| 重复开放 PR #5/#6/#12 清理 | 同批 `develop` Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48376436973) | #5/#6 head 已是 develop 祖先并通过 #7 集成。#12 完整提交 patch-id 与 develop 中的启动修复提交相同，且六个 PR 文件均存在于 develop。三个 PR 已关闭，未删除远端分支。|
| PR #129 PR #115 过期候选清理记录 | `bacbd7ee2ae1ee96aa9f3938a31a3025b73df1f8` · [Actions 41/41](https://github.com/StKooofw/RM-EC/actions/runs/48379219870) | 比较 `dbb5efc5` 与当前 `develop` 后确认其 starter/发布清单和 System Core 检查已过时。#115 作为草稿关闭但保留远端分支和历史 Actions 证据。未更改固件或硬件状态。|
| PR #130 PR #115 过期候选状态记录 | `ba2d99593add0a4d67a05ca207e43360fedd4465` · [Actions 41/41](https://github.com/StKooofw/RM-EC/actions/runs/48384403385) | PR head `a1bd37b475ceb77bb98656f57e8754c2d7f67887` 的 push/PR Actions 各 41/41，merge commit 保留祖先关系。#115 已关闭，历史分支保留。|
| PR #131 文档与阶段台账 | `979a11dbfd4776182532ef697893c1106048e01f` · [Actions 41/41](https://github.com/StKooofw/RM-EC/actions/runs/48410733832) | PR head `878d8184a923b54a95aab3c946a3a85f06318e90` 的 push/PR Actions 各 41/41，merge commit `979a11dbfd4776182532ef697893c1106048e01f`。更新阶段、能力和 Board C Topic/Daemon 试次状态。|
| PR #132 Issue #18 关闭与 MC02 Topic/Daemon 试次记录 | `b3c22781064ddb1e34dc15503880fbcde52605e7` · [Actions 41/41](https://github.com/StKooofw/RM-EC/actions/runs/48432880380) | Head `8ab610fc91b7f5606eb54539f919e8bd56353eb9` 的 push/PR Actions 各 41/41。|
| 当前固定源码包独立复建 | `ba2d99593add0a4d67a05ca207e43360fedd4465` · [Actions 41/41](https://github.com/StKooofw/RM-EC/actions/runs/48384403385) | 源码 ZIP SHA-256 `aed47ab8bbd9adf5184bfb12ce0380fca23fb1d8172d4611cfac017e1cac49a0`，530 项提交绑定通过；H 盘清洁复建 Host CTest 183/183、标准 ARM 10/10，外置 Topic/Daemon 应用 ARM 4/4，ELF/MAP/HEX 与独立 ELF 重导核对一致。|
| Board C Topic/Daemon 现场批次 r2 | `ba2d99593add0a4d67a05ca207e43360fedd4465` · 现场 ZIP SHA-256 `aa2c640494afe525edfb533128d33e7ae007077563d2a5ad84b88973641c9989` | Board C Debug/Release 两次实板运行、Sector 0 写后读回和原镜像恢复完成，均 **PASS WITH CONDITIONS**。供电电压未记录，Debug GDB 观察期间有一次可恢复 CMSIS-DAP 计数异常。该记录生成时 MC02 两项尚未执行；后续同日试次结果见下方最新现场记录。|
| Board C CAN internal loopback 子测试 | `ba2d99593add0a4d67a05ca207e43360fedd4465` · `BOARD-C-CAN-INTERNAL-ba2d995-r1.zip` SHA-256 `355d21d3fd35e1902208e399603863c32c9bb4d739beb26f7ef44064b810be0a` | bxCAN internal silent-loopback 16/16，API status 恢复、TX/RX error 与 Bus-Off 为零；post-write S0/S1 全扇区一致。Restore 工具 Verify 返回 0；restore 后 full readback BLOCKED 于 Horco DAP transfer error。Issue #15 物理总线仍 NOT TESTED。|
| DM-MC02 Topic/Daemon Debug/Release 实板试次 | `979a11dbfd4776182532ef697893c1106048e01f` | Horco `0340448332`、FW 2.1.0、250 kHz。两种镜像只写 S0，HEX Verify 与独立整扇区读回均匹配。两消费者均观测到 11 → STALE → 29，错误计数 0，完成标志 1。试次结果 PASS WITH CONDITIONS，供电数值沿用 2026-12-08 的 3.29 V 现场记录，未在本轮重测。原始证据位于 `out/team/mc02-topic-develop-979a11db-20261210/`。|
| DM-MC02 Robot Debug/Release 实板试次 | `979a11dbfd4776182532ef697893c1106048e01f` | Debug Sector 0 Verify 和独立完整读回通过。复位运行时 CAN RUNNING/SILENT、Robot task 383 周期、arm=0、输入 inhibit。Release 写入期间 Horco DAP IDR 错误，工具 Verify 未执行；事后只读和 USB 重新枚举恢复仍失败，实际 Sector 0 内容 UNKNOWN。恢复工作包 BLOCKED 于当前 CMSIS-DAP 通讯，未进行再次写入。完整构建和原始日志见硬件验收记录。|
| MC02 Robot 现场包 r1 | 固定源码 `979a11dbfd4776182532ef697893c1106048e01f` · ZIP SHA-256 `73efd8fb4b936a3d5390d6d8fd5a96beebf2ddcc6735231c71436db40cea18ab` | 包含 Robot Debug/Release ELF/MAP/HEX、双读、候选扇区预检、Debug Verify/读回/运行采样、Release 失败日志及 35 项哈希清单。解包后清单复算通过。Debug 子测试 PASS WITH CONDITIONS；Release 当前 S0 UNKNOWN，恢复读取工作包 BLOCKED 于 Horco DAP。|
| PR #131 当前源码包与 Board C Topic/Daemon 记录 | `979a11dbfd4776182532ef697893c1106048e01f` · [Actions 41/41](https://github.com/StKooofw/RM-EC/actions/runs/48410733832) | PR head `878d8184a923b54a95aab3c946a3a85f06318e90` 的 push/PR Actions 各 41/41，merge commit `979a11dbfd4776182532ef697893c1106048e01f` 保留祖先。固定 `ba2d995` 源码包和 Board C Topic/Daemon 现场状态已记录。|

`2d360dd19fd98d371acb6bc2faec68b0dc9eb592` 的固定提交源码包 `RM-EC-develop-2d360dd.zip`（528 项，SHA-256 `af2bf518c9b32acbd8eb93d3b347f71c5e9fe3d49037d40b67bc41d4ea1a2ae1`）由空目录按锁定依赖复建。Host **183/183**，双板标准 ARM **10/10**、混合 Robot/BMI088 ARM **6/6**，16 份 HEX 均与各自 ELF 重导一致。相同提交另完成 starter 和独立外置应用双板 Debug/Release **8/8**，四套外置 ELF 的 GDB 证据命令合成检查 **4/4**。包、回执、SHA 和板端判定见[现场验收](HARDWARE_ACCEPTANCE.md#双板应用框架现场包--2d360dd)。

`2d360dd` 的八套 starter/外置应用现场 HEX 另由该固定源码包复建逐字节复现，原始日志和 `clean-field-rebuild.json` 已双盘存档。该复建证明 `2d360dd` 的镜像；`01a1978` 只增加验收记录。基于 `01a1978` 打包了 [Topic/INFRA 双板 Debug/Release 现场试次](HARDWARE_ACCEPTANCE.md#双板-topic-与-infra-诊断现场包--01a1978)，将无需外部对端的 Topic 试次与需 UART 接收链路的 INFRA 试次分别登记。

剩余 PR 的目标分支、重复补丁和证据用途见[当前依赖表](pr-dependencies.md#2026-12-09-集成核验)。`main` 保持发布基线；Issue #13–#18 均开放。#18 的 Horco 准入仅适用于当次 DM-MC02 破坏性 Flash 操作。

## `develop` 集成核验

PR #125 的实际合并提交为 `003c171cd9e218909fbf3ea99f421bb6456ebebc`，目标 Actions 48336515945 同 SHA 41/41 成功。#118 双任务 Topic/Daemon 示例、#121 双板离线 Flash 扇区镜像预检、#122–#125 项目记录与现场包修订均已进入 `develop`，未进入 `main`。源码包和 r3 现场包复建证据已归档到 H 盘 RM-EC `out/team/`。现场 ZIP 尚未上传共享 Team Drive。Issue #13/#17 继续开放，MC02 写入仍按 Issue #18 逐次准入。

- #92 合入 `7dbef644a0adcb1976cff1f634e32513e21fb670`，合并 Actions 33/33。Board C I2C 地址 NACK 后恢复有既有 Debug/Release 镜像的实板证据。强制 RCC 复位和仲裁丢失仍为 Host 证据。 [PR #92](https://github.com/StKooofw/RM-EC/pull/92) · [Actions](https://github.com/StKooofw/RM-EC/actions/runs/48089661259)
- #112 合入 `8786826ad93a66386ac2961d998c6acd3ab43684`，合并 Actions 33/33。增加诊断输出、计数饱和及时间戳回绕回归。 [PR #112](https://github.com/StKooofw/RM-EC/pull/112) · [Actions](https://github.com/StKooofw/RM-EC/actions/runs/48090093639)
- #69 的 `eef61a82673244203a583e897e5400669794a9db` 已获独立技术复审 APPROVE。与当前 `develop` 的冲突集中在路线图和历史台账，采用现行记录并保留 [PR #69](https://github.com/StKooofw/RM-EC/pull/69) 的审查记录。#73 → #74 → #104 继续按祖先顺序处理。此候选现场验收待执行。

## 2026-12-08 集成批次

| 集成内容 | `develop` 合并提交 | 合并后 Actions |
|---|---|---|
| #69 DJI 分组适配 | `70c41a56b6e7c501c242e35fd0c04cf84797928f` | [33/33](https://github.com/StKooofw/RM-EC/actions/runs/48091318621) |
| #73 Robot CAN 启动恢复与任务创建回滚 | `26a41217e02eb095fdeb458e96f3b82a1b1a1ed7` | [33/33](https://github.com/StKooofw/RM-EC/actions/runs/48092520014) |
| #74 Robot CAN 运行恢复 | `2916fcee3518a00b3a45dddd431877bde57708e1` | [33/33](https://github.com/StKooofw/RM-EC/actions/runs/48093642912) |
| #104 Robot 周期超时后撤销输出并重新核验输入 | `d66deb79edc7d560b69f075e4456239a607982a8` | [33/33](https://github.com/StKooofw/RM-EC/actions/runs/48094760372) |
| #78 BMI088 启动与 SPI 所有权 | `31ffb6defdc07df81743973e824df829f1c04881` | [33/33，第二次运行](https://github.com/StKooofw/RM-EC/actions/runs/48095253524/attempts/2) |
| #79 BMI088 先确认释放，再恢复采样 | `fe8ee82d45c1095799441d2a5be05653cd20f87d` | [33/33](https://github.com/StKooofw/RM-EC/actions/runs/48096914393) |
| #80 由应用回调装配 Robot 和 BMI088 | `6e1b87e48002dd3f69294a5feec7fa159a704e94` | [33/33](https://github.com/StKooofw/RM-EC/actions/runs/48098301915) |
| #81 Robot 消费 IMU 样本 | `db7371cd1109c1c599e36e178a796334e6204022` | [35/35](https://github.com/StKooofw/RM-EC/actions/runs/48099558429) |
| #83 四个 Robot/BMI088 隔离配置 | `49168f3046f71c1c2a9b82b4c5c220ae3118b1d0` | [35/35](https://github.com/StKooofw/RM-EC/actions/runs/48101188949) |
| #72 双板混合源码包配方 | `6ae2b04b049494ec75bb10dccf8d428eeb3067d2` | [35/35](https://github.com/StKooofw/RM-EC/actions/runs/48102426510) |
| #84 固定 Git 提交源码包与产物核对 | `46c84c37a37faf7f78757062db3b037cd29b247a` | [35/35](https://github.com/StKooofw/RM-EC/actions/runs/48103692183) |
| #101 底盘 DBUS 共享校验 | `955a5a0d70d561dad69d2ce8203531364b82d79d` | [37/37](https://github.com/StKooofw/RM-EC/actions/runs/48105097650) |
| #102 双板底盘八种隔离配置 | `dfac57c99f85e934288ae51d5af1d5dc9d1c57eb` | [37/37](https://github.com/StKooofw/RM-EC/actions/runs/48106764611) |
| #109 BMI088 绑定预检 | `b00b5d6e60cf2e871bdd88e9acd5a182c24561d8` | [37/37](https://github.com/StKooofw/RM-EC/actions/runs/48108619283) |

`46c84c37a37faf7f78757062db3b037cd29b247a` 的固定提交源码包从空目录复建通过。包内 510 个文件，SHA-256 `c3e3fdc174f80d9a0dd6589afd7ba55f314da0cbb8b129169a1563eb17bddcf0`。Host 180/180，双板标准 ARM 10/10，混合 Robot/BMI088 ARM 6/6。16 份 HEX 与各自 ELF 独立重导一致，双板混合 Release 添加调试类型后 HEX 摘要保持一致。原始日志 `develop-release-46c84c3/rebuild.log` 存于仓库外证据目录。当前现场验收和队员独立换手继续待验。

上述 Robot 与 BMI088 候选的线侧或整机实测仍待验。#83 提供 #72 的混合镜像配方所需配置。#84 的固定提交源码包已执行独立空目录复建。

## 2026-12-03 至 2026-12-06 历史实板窗口

PR #86 保存 Board C `303b77cd0dc39e06d48248d49c7dcbfedb43d6ec` 静默 Debug/Release 烧录、运行、三扇区读回和回退，以及 DM-MC02 历史普通 RTOS 的非破坏性运行证据。当前 UART、CAN、RS485 线侧、Robot 闭环和候选 IMU 仍待实板验证。现行 MC02 Flash 准入见 [Issue #18](https://github.com/StKooofw/RM-EC/issues/18)。 [原始批次索引](HARDWARE_ACCEPTANCE.md#2026-12-04-双板运行与-flash-复核) · [PR #86](https://github.com/StKooofw/RM-EC/pull/86)

## Board C 专项历史证据

PR #88 保存 Board C 三轮重复内环回、静默 Robot/BMI088 启动和 RGB PWM 台架预检记录。CAN 线侧 ACK、外部流量、Bus-Off 和恢复继续按 #15 采证。RGB 示波器验收及当前正式镜像整机实测仍待执行。 [实板归档](HARDWARE_ACCEPTANCE.md#2026-12-04-board-c-can-组合候选重复内环回) · [PR #88](https://github.com/StKooofw/RM-EC/pull/88)

## 2026-12-08 路线校正与 L6 审计

### 独立应用与系统候选

新增仓库外应用软件验证。PR #114 的 `167be207186da77e8356553711f09246f344faf5` 接受外部应用源码，通过 Ninja 实际链接输入核对应用对象，并用编译依赖检查运行时头文件边界。仓库外的双任务 Topic/Daemon 示例通过两板 Debug/Release，Host 155/155、工程 Python 35/35。Board C Release 的外部头文件负对照在链接前被拒绝。该 head 已获独立技术 **APPROVE**，push 和 PR Actions 各 33/33。 [PR #114](https://github.com/StKooofw/RM-EC/pull/114) · [PR Actions](https://github.com/StKooofw/RM-EC/actions/runs/48070379707)

草稿 PR #115 的 `dbb5efc5d2299df4b50a3fb357dc3bd84542c77b` 以 `af9a1a8865502213d2166c4a90016b3801db9ad3` 为系统验证基线，组合上述修订。Host 183/183、工程 Python 83/83、两板内外应用 Debug/Release 8/8，push 和 PR Actions 各 41/41，独立技术复审 **APPROVE**。两项 PR 的团队正式审批与目标分支集成仍待完成。此前 49 项开放 PR 是送审前快照，新增 #115 后重查为 50 项。 [PR #115](https://github.com/StKooofw/RM-EC/pull/115) · [PR Actions](https://github.com/StKooofw/RM-EC/actions/runs/48070849927)

`RM-EC-starter-field-dbb5efc.zip` 固定系统候选 `dbb5efc5d2299df4b50a3fb357dc3bd84542c77b`。63 项文件经摘要核对，两个盘上的副本逐字节一致，SHA-256 `edf9a1b910633546fe595fe68a2c20130eef9bdddca55b7c6385c38b93492318`。包内含精确源码、外置应用、八份配对固件、现场步骤和回执。空目录复建通过 Host 183/183 和双板两种应用 Debug/Release 8/8，八份 HEX 与检出构建及 ELF 重导一致。按包内 `START-HERE.md` 和 `RECEIPT.md` 记录双板任务、写后读回、回退和队员换手。板端调度、超时和恢复待验。 [PR #115](https://github.com/StKooofw/RM-EC/pull/115) · [团队换手](team_workflow.md#换手回执)

同一候选另从空目录运行原生源码包 `verify --rebuild`，由包内脚本重新获取固定版本的 Board C 参考、DM-MC02 SDK 和 FreeRTOS。发布复建耗时 362.7 秒，Host 183/183、ARM 标准 10/10 和混合 Robot/BMI088 6/6。随后复建八份应用镜像，HEX 与现场包清单一致。原始日志与摘要收录于双盘归档 `RM-EC-cold-rebuild-dbb5efc-evidence.zip`，SHA-256 `c5f652346e4779e65e05d413f94180f9023790428c270e9ef30558d80e09a6cb`。 [复建记录 PR #115](https://github.com/StKooofw/RM-EC/pull/115)

外置应用的 GDB 采样补充包 `RM-EC-external-application-sampling-dbb5efc.zip` 已在两板 Debug/Release 的四份归档 ELF 上通过合成样本验证。脚本读取状态、样本时间戳、接收次数、超时、恢复计数及原始字节。双盘包 SHA-256 `a39ad421cb9355ac2591176213fbe1ba28efe18bd17f4f911abb123db22c629b`。实际双板调度和队员独立换手待验。

| 工作状态 | 本轮处理 |
|---|---|
| 可继续开发 | 框架与 #72/#84 发布链离线预演 `975d207962040db27d0c57db33fc7c4ed68c3f52` 通过 Host 155/155、标准 ARM 10/10、两种应用 ARM 8/8。混合 BMI088 配方从包含 #83 的系统候选另行验证。 |
| 等待审阅 | 涉及其他队员交付的 PR 按现行评审要求跟踪。#71、#113、#114、#115 属项目所有者工作流，已有审阅记录，按当前 head 核对适用检查及集成目标。 |
| 等待合并 | #84 保持基于 #72 的草稿。#72 进入 `develop` 后复核 #84 的差集和 CI，再调整目标分支。 |
| 技术与现场阻塞 | #108 的 push Actions 启动失败且无作业，GitHub 拒绝重跑，同 SHA PR Actions 31/31 成功。#14–#16 的线侧验收按各自对端与采样条件执行。#18 单独约束 MC02 破坏性 Flash 操作。 |

### 对照基线

远端 `main`=`93ec76f6d7b449d34475d98623d6636725d0ed80`，`develop`=`ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71`，develop 比 main 多 255 个提交。本次 REST 快照列出 49 个开放 PR，依赖、stacked base、Actions 和正式 GitHub review 查询状态见[PR 依赖表](pr-dependencies.md#2026-12-08-远端核验历史快照)。PR #108 的 push workflow `47901009601` 为 `startup_failure`，其 PR workflow `47900938428` success；#77 首次 Review 查询失败，重查返回 0 条。已查询的开放 PR 未见正式 APPROVED 或 CHANGES_REQUESTED。PR #71 承载本次台账更新，因此其 head 随提交推进；在提交本快照前的 head `ef39337c613a30ae8657a37650da8aed27fbb2fb` 的 push/PR Actions 成功。合并前必须重新核对该 PR 最新 head、Actions 和 review。

L6 代码盘点及 `IMPLEMENTED`、`SOFTWARE VERIFIED`、`INDEPENDENTLY REVIEWED`、`INTEGRATED`、`HARDWARE VERIFIED`、`RELEASED` 状态见[路线图的 L6 验收盘点](../architecture/roadmap.md#2026-12-08-robot-application-framework-历史盘点)。当前公开源码已有 System Core 应用描述符、双板独立 starter、轮式装配和 Topic/Daemon/Logger/Motor Supervision 的实际消费者；其软件证据分属不同 SHA，PR #113/#114 尚未进入 develop，板端启动与队员换手待验。轮式 Robot 是参考应用，具体车型业务由机器人应用开发者实现。

## 2026-12-08 系统验证与交接（UTC+08:00）

轮式应用超预算恢复 [PR #111](https://github.com/StKooofw/RM-EC/pull/111) 的 `f3e43e8fc3e17b3123a62936a2e5a01c2fa4e2d4` 已独立复审并进入系统验证提交 `569a1de8e8659df1c87167096ba29caf9a359743`。当轮超预算后失效 DBUS、裁判状态与功率数据，下一轮按既有截止时标丢弃积压。旧实现复现四项失败，修复后超预算专项 8/8、Host 183/183、双板 ARM 6/6，六份 HEX 与 ELF 重导一致。当前候选实板待验，正式 `develop` 合入待依赖收敛和团队非作者审阅。 [组合 Actions 37/37](https://github.com/StKooofw/RM-EC/actions/runs/47989604366)

轮式装配 [PR #110](https://github.com/StKooofw/RM-EC/pull/110) 的 `d7256e3b8909fe7000ac049cc70de04504aef90c` 已通过独立技术复审，合入系统验证分支 `3f5bc67a80b5e224e988ee51726436d4506526d9`。两板各自绑定 CAN、时基和 UART，共享轮式装配负责选择整机参数和输出模式。本机 Host 183/183、工程 Python 80/80、ARM 6/6，涵盖双板 Robot Debug/Release 与 MC02 921600。六份 HEX 均匹配各自 ELF 重导。候选双板实测待验，正式 `develop` 合入依赖上述系统基线相关改动与团队非作者审阅。 [组合 Actions 37/37](https://github.com/StKooofw/RM-EC/actions/runs/47981688933)

轮式装配启动现场包 r2 已通过独立复核。包固定 #110 源码，带六套候选、三份同载荷 Release 调试配对和启动失败采证流程。GDB 模拟器 24/24，双板实际启动待验。 [现场包索引](HARDWARE_ACCEPTANCE.md#现场包补充件)

现行离线交接包 `RM-EC-team-handoff-bf87d69.zip` 固定系统提交 `bf87d69e5589dbc743627ce60c1d6260b8831a1c`，SHA-256 `1af11931fbef57eed060d5293c850c2541fd3e57b00b105ab221efbb2090ed13`。本机从空目录复建用时 465.23 秒，Host 183/183、ARM 38/38，全部 HEX 匹配原参考值。双盘副本、114 个产物摘要及四项完整性负控均通过独立技术复核。包内 `TEAM-RECEIPT.md` 供未参与实现的队员记录首次构建、完整复建、独立修改、诊断与恢复。当前待取得队员实际回执与双板实测。 [交接 PR #84](https://github.com/StKooofw/RM-EC/pull/84) · [系统 Actions 37/37](https://github.com/StKooofw/RM-EC/actions/runs/47970661884)

2026-12-08 MC02 S0/S1 只读归档工作包 **PASS**。现场报告 SWD VTref 对 GND 为 3.29 V，执行器已物理断开。四份整扇区读回匹配可信归档，两盘证据包经完整性核验。该时点候选烧录与运行 **NOT TESTED**。Issue #18 随后于 2026-12-10 关闭，之后的候选试次见最新现场记录。 [归档记录](HARDWARE_ACCEPTANCE.md#2026-12-08-mc02-s0-和-s1-只读归档)

系统验证提交 `0a0f2ebc3367d8406fdcc113e4bde2e073dca64a` 已纳入复审通过的 Robot/BMI088 现场索引。组合 Actions 37/37。正式 `develop` 为 `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71`，`main` 为 `93ec76f6d7b449d34475d98623d6636725d0ed80`。 [现场索引 PR #71](https://github.com/StKooofw/RM-EC/pull/71) · [组合 Actions](https://github.com/StKooofw/RM-EC/actions/runs/47963609991)

离线交接包 `RM-EC-team-handoff-0a0f2eb.zip` 固定上述系统提交，SHA-256 `c0392a547e0b1c8ca1f34b0ab33997502effb62ca1d98c4059340b3cb91d6348`。双盘副本逐字节一致。本机从空目录离线复建通过 Host 183/183 和 ARM 38/38，38 份 HEX 与参考摘要一致，回执固定 114 个产物摘要。新增两板独立 BMI088 Release 与 DM-MC02 BMI088 DMA Debug/Release，六份 Robot/BMI088 HEX 与 `03a013c` 现场包一致。团队独立接手回执、双板当前实测和正式发布待完成。MC02 写入按 #18 准入。 [交接 PR #84](https://github.com/StKooofw/RM-EC/pull/84) · [团队换手流程](team_workflow.md#换手回执)

## 2026-12-06 系统验证与交付入口（UTC+08:00）

系统验证候选 `3c669d11b184b92ddfc2bda786dee68e10855c1a` 的 Actions **37/37**。`develop` 为 `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71`，`main` 为 `93ec76f6d7b449d34475d98623d6636725d0ed80`。#69 → #73 → #74、#78 → #79 → #80 → #81、#72 → #84 及 #101 → #102 按各自依赖和团队审阅门禁推进。 [组合 Actions](https://github.com/StKooofw/RM-EC/actions/runs/47681009836)

| 当前增量 | 已核验的交付 |
| --- | --- |
| #109 `96096b2e7f994f4ecbde71f9c2f615cddbad7598` | BMI088 在申请 SPI 前验证绑定，独立复审通过。分支 Host 161/161、组合 Host 183/183，独立 BMI088/DMA 与组合 Robot/BMI088 各六套构建通过。系统 `03a013c` Actions 37/37。依赖 #79，实板待验。 [PR #109](https://github.com/StKooofw/RM-EC/pull/109) |
| #108 `062ba98225d97d94630daa52997e9eb9ab358e9c` | V3 按 ELF 选定源码和配置，完整清单可同时保留相同 HEX 的标准及调试构建。独立复审通过，PR Actions 31/31，push 工作流启动失败且无作业，系统 `bc09f4b` Actions 37/37。依赖 #82。 [PR #108](https://github.com/StKooofw/RM-EC/pull/108) |
| #107 `7c4ad29289f4c54b3abab9c71212e13c45c65fa8` | BMI088 首次传输错误后的 100 ms 进展期限同样适用于再次传输失败，当次错误码保留。独立复审通过。分支 Host 162/162、组合 183/183，独立 BMI088/DMA 六套及 Robot/BMI088 六套构建通过。系统 `f0ea280` Actions 37/37。依赖 #79，实板待验。 [PR #107](https://github.com/StKooofw/RM-EC/pull/107) |
| #106 `8ae3d261663def48bf518fb1ab4d60613c85e4d4` | 双组 Robot 线侧离线对账核对两组零帧 ACK 早于重新使能、撤权窗无新非零尝试。独立复审通过。工程 Python 分支 53/53、组合 78/78，系统 `8d26d16` Actions 37/37。依赖 #87，实板待验。 [PR #106](https://github.com/StKooofw/RM-EC/pull/106) |
| #105 `abeef09d7b6cf8b949d85e89212c05302194bff3` | 两板主动双组 Robot Debug/Release 四项使用隔离运行时，并纳入 CI。分支 Host 155/155，组合 Host 182/182，双板主动 ARM 各 4/4，独立复审通过。系统 `a4cd471` Actions 37/37。新镜像与旧包分开登记。实板待验。 [PR #105](https://github.com/StKooofw/RM-EC/pull/105) |
| #104 `debc12eca510315b3b28602318bff8903d90a7e9` | 周期尾段超预算时，当轮撤销 Robot 使能、请求取消待发非零票据，并重新核验输入与反馈。独立复审通过，分支 Host 170/170，组合 Host 182/182、双板 Robot Debug/Release 4/4。系统候选 `437489a` Actions 37/37。合入 `develop` 依赖 #74 和团队审阅。实板待验。 [PR #104](https://github.com/StKooofw/RM-EC/pull/104) |
| #103 `b761ef26c4f55ab6f6da81011e2aee21f8d67fb3` | INFRA 在恢复前输出限频期间更新的最终故障汇总。Host 155/155，双板 INFRA Debug/Release 4/4，独立复审通过。已进入系统候选 `679f302`，Actions 37/37。现场包及串口采证要求见[现场索引](HARDWARE_ACCEPTANCE.md#现场包补充件)。实板待验。 [PR #103](https://github.com/StKooofw/RM-EC/pull/103) |
| #102 `3bc8fdd48591706d4f59cf7e1956e8498d075faf` | 两板默认静默和显式启用主动模式的 Debug/Release 共八套台架通过 System Core 隔离门禁。独立技术复审通过，组合台架 ARM 8/8。已进入系统验证分支。目标分支合入依赖 #101 和团队审阅。 [PR #102](https://github.com/StKooofw/RM-EC/pull/102) |
| #101 `4d000d727982d10d334df93fb7e3ef834220fecc` | 双板底盘台架和正式轮式 Robot 共用 DBUS 解码器。两板 Debug/Release 台架已纳入 CI，独立技术复审通过。已进入系统验证分支，`develop` 待团队审阅。 [PR #101](https://github.com/StKooofw/RM-EC/pull/101) |
| #74 `2098968aacf9282b007cb28dc1a48c09a7b96665` | Bus-Off 后首次重启超时的 Host 回归。分支 169/169，组合 `4069b21` 181/181。 [PR #74](https://github.com/StKooofw/RM-EC/pull/74) |
| #93 `432464ce5e91c23e7be1a87ead7428118780f78d` | P4 原始转储覆盖对账，专项 14/14。 [PR #93](https://github.com/StKooofw/RM-EC/pull/93) |
| #87 `2a9d64fc99a6f265c33d207969fa719c08c73599` | CAN ACK 收帧时序对账，专项 13/13。 [PR #87](https://github.com/StKooofw/RM-EC/pull/87) |
| #85 `0fb60292d209afae17dcca75346b3ed8bef217bd` | 双板 UART Debug/Release 共 6 套采证构建。新增队列峰值、错误原因、消费暂停和重启统计。解包后 Python 17/17，GDB 用三份 Release ELF 的实际类型验证两种快照格式。 [PR #85](https://github.com/StKooofw/RM-EC/pull/85) |
| #86 `7a588019ad23b559aea59bae2e2aa3a3287fc94c` | 两板现存镜像十次整扇区只读和运行观察完成，已独立复审。结果覆盖当次现存镜像。 [PR #86](https://github.com/StKooofw/RM-EC/pull/86) |

离线交接包 `RM-EC-team-handoff-fba6c58.zip` 固定源码 `fba6c58aeb4c6f06a79c6a58bd3ee56dd54a82cf`，SHA-256 `8ba03763464d9f6b4b09b323fdfc9eb59125954033ef59ae3e6a2a21b127ae2f`。本机空目录离线复建通过 Host 182/182、ARM 34/34，34 份 HEX 匹配参考值，102 个产物匹配回执。新增双板 INFRA 四套、主动双组 Robot 四套和主动 Release 调试配对两套。六份主动及配对 HEX 与 `a4cd471` 现场包一致。团队独立接手回执待取得。 [交接 PR #84](https://github.com/StKooofw/RM-EC/pull/84) · [候选 Actions 37/37](https://github.com/StKooofw/RM-EC/actions/runs/47879429199) · [团队换手流程](team_workflow.md#换手回执)

上一离线交接包 `RM-EC-team-handoff-3c669d1.zip` 固定源码 `3c669d11b184b92ddfc2bda786dee68e10855c1a`，SHA-256 `fb24ef0757361898c6b7af69997536f33030d4c07cd86c485aa7b0267721f801`。本机空目录复建通过 Host 181/181、ARM 24/24，覆盖八套双板底盘 Debug/Release 配置。24 份 HEX 匹配参考值，72 个构建产物匹配回执，包经独立技术复核。复建使用 D 盘新目录、CMake 3.31.6-msvc6 和 Ninja 1.13.2。队员独立接手回执待取得。 [交接记录](https://github.com/StKooofw/RM-EC/pull/84) · [团队换手流程](team_workflow.md#换手回执)

前一版 `RM-EC-team-handoff-c58da2d.zip` 按原源码与 20 套 ARM 的回执保留。主动台架使用 `3c669d1` 的 r2 现场包，包含两板 Release 配对调试 ELF。单笔在途取消的控制器终态待现场采证。 [现场包索引](HARDWARE_ACCEPTANCE.md#现场包补充件)

首轮集中回执已固定 Board C 三套及 DM-MC02 五套现场候选，共用六份已核对的原现场归档。接手者可直接使用预填镜像清单、单试次回执和 MC02 供电记录表。现场数据尚待取得。 [集中回执](HARDWARE_ACCEPTANCE.md#首轮集中回执)

UART、CAN、P4 补充件与实测条件见[现场索引](HARDWARE_ACCEPTANCE.md#现场包补充件)。实测为 **HARDWARE VERIFICATION PENDING**。MC02 新镜像写入待实测供电、测点和执行器隔离记录。 [Issue #18](https://github.com/StKooofw/RM-EC/issues/18)

## 2026-12-05 系统验证与交付快照（UTC+08:00）

系统验证分支 `codex/reviewed-system-reconciliation` 为 `6b239a8ea339f02dde40daf92cb3f41821845648`，包含 Robot 创建回滚、BMI088 观察窗核对、故障码更新和链路日志导出。组合 Actions 35/35，工程 Python 67/67。`develop` 为 `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71`，`main` 为 `93ec76f6d7b449d34475d98623d6636725d0ed80`。系统验证分支的证据属于候选阶段。 [组合 Actions](https://github.com/StKooofw/RM-EC/actions/runs/47399913610)

| 合入主线的入口 | 核对的 PR 及依赖 |
| --- | --- |
| 轮式 CAN 恢复 | #69 `eef61a82673244203a583e897e5400669794a9db` 进入 `develop` 后，#73 `12117b5c154c3a7b16592ac76c6b0cd47d11d8df` 及 #74（现行 head 见上表）按顺序核对 base、差集、CI 和团队审阅。 [#69](https://github.com/StKooofw/RM-EC/pull/69) · [#73](https://github.com/StKooofw/RM-EC/pull/73) · [#74](https://github.com/StKooofw/RM-EC/pull/74) |
| BMI088 与混合构建 | #78 `18113c0edc68f8e8ad7821af6dbdcbcf78ca787b` 后接 #79、#80、#81。#82 的采证工具与 #83 的构建门禁均依赖 #81。 [#78](https://github.com/StKooofw/RM-EC/pull/78) · [#82](https://github.com/StKooofw/RM-EC/pull/82) · [#83](https://github.com/StKooofw/RM-EC/pull/83) |
| 源码复建 | #72 `4187ceee879c52dbbea0a25c68a05ecef3d40611` 是 #84 的基线。启用双板 Robot＋BMI088 复建选项另需 #83 的隔离配置。 [#72](https://github.com/StKooofw/RM-EC/pull/72) · [#84](https://github.com/StKooofw/RM-EC/pull/84) |

主线合入待团队非作者审阅。团队交接包 `RM-EC-team-handoff-6b239a8.zip` 固定 `6b239a8ea339f02dde40daf92cb3f41821845648`，ZIP SHA-256 `5ffce78a668f5d5024aa5e254bedb8ebb7074d9a1c96a4c8ff19b4a83a666b87`。两次本机空目录离线复建均为 Host 180/180、ARM 16/16，两轮的 16 份 HEX 逐字节一致。团队独立接手待队员提交复建回执、JUnit 和日志。 [交接记录](https://github.com/StKooofw/RM-EC/pull/84)

UART/CAN/P4、Robot 故障恢复及 Robot＋BMI088 三份现场包绑定 `6b239a8`。双板外部通信、实际停机及姿态精度均为 **HARDWARE VERIFICATION PENDING**。MC02 首次新镜像写入仍待记录实测电压、测点和执行器隔离。完整车型工作包还需实际车型物料、连接、机构与负载参数，以确定云台、发射机构、视觉通信和功率管理的验收对象。 [现场入口](HARDWARE_ACCEPTANCE.md#可用现场包) · [车型工作包](../architecture/implementation-plan.md#交付与起点) · [Issue #18](https://github.com/StKooofw/RM-EC/issues/18)

## 2026-12-03 Issue #15 物理 ACK 单帧软件证据工具

从 `develop` `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71` 单独开发 CAN command 3 唯一试次序号和物理 ACK 后处理对账。此工作包只增强验收工具，不修改 CAN 公共组件或板级驱动。Host CTest 与双板 Debug 镜像完成回归，工程 Python 审计与原有静默 CAN 审计各自记录。Board C、DM-MC02 真实 ACK 槽和 peer RX 尚 **NOT TESTED**，按 [现场验收卡](../architecture/ra04-can-bench-validation.md#命令-3-单帧发送ack-槽和对端接收对账)准备物理采证。Issue #18 MC02 Flash 写入继续 **BLOCKED**。

## 2026-12-02 远端状态历史快照

以下为当时的 GitHub 远端核验记录。当前交付查阅[系统验证与交付入口](#2026-12-06-系统验证与交付入口utc0800)，阶段映射查阅[实施路线](../architecture/roadmap.md#五阶段与六项交付映射)，现行 MC02 Flash 准入查阅 [Issue #18](https://github.com/StKooofw/RM-EC/issues/18)。

| 对象 | 远端状态 | 验收状态 |
|---|---|---|
| `develop` | `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71` | PR #67 合并提交。[合并 Actions 29/29](https://github.com/StKooofw/RM-EC/actions/runs/46741828815) |
| `main` | `93ec76f6d7b449d34475d98623d6636725d0ed80` | 发布分支未推进。该 SHA 的最近 Actions [9/9](https://github.com/StKooofw/RM-EC/actions/runs/46260443299) 通过。 |
| PR #60 / Issue #17 | PR #60 已独立复审 APPROVE，合入 `develop` 的 `08f95631f59f723bf907ef20c90ca60fadc518c9`。[Issue #17](https://github.com/StKooofw/RM-EC/issues/17) 现为 **OPEN**，待 `main` 发布核验。 | System Core 软件验收及 `develop` 集成已通过。板端新验证仍按硬件 Issue 单独追踪。 |
| PR #3 / Issue #18 | PR #3 仍 OPEN，base 为 `develop`、head `965255fd1853d9d69ba136159526e4f98423a31c`。此前对 `dc47030` 的试合并在双板验收指南发生冲突。#18 **OPEN**。 | MC02 独立探针与新镜像写入均 **BLOCKED**。 |
| PR #5、#6 | 两个草稿 PR 仍 OPEN，分别基于 `codex/ra-04-shared-contract`。 | 实现 head 已经由 #7 集成至 `develop`，不应重复合并。对应线侧 CAN、RS485 仍 NOT TESTED。 |
| PR #12 | 仍 OPEN 且与旧 UART 功能分支冲突。 | 等价 Board C 启动修复已随 PR #4 合并，不应再次集成。 |
| Issue #13 / PR #64、#68–#70 | #13 **OPEN**。PR #64 已合并。PR #68/#69/#70 当前均 OPEN、base `develop`=`ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71`、GitHub 可合并。三者同 SHA push/PR Actions 均 success，head 分别为 `9058658e92b32e70f0b4e046d0060071905b2aaa`、`eef61a82673244203a583e897e5400669794a9db`、`004072610ef1f1d3060771a6ff23292e86710cd1`。 | Middleware、DJI adapter 和 DM-listener 候选均未因 PR open 状态视为集成。实板 **NOT TESTED**。详见 [PR #64](https://github.com/StKooofw/RM-EC/pull/64)、[#68](https://github.com/StKooofw/RM-EC/pull/68)、[#69](https://github.com/StKooofw/RM-EC/pull/69)、[#70](https://github.com/StKooofw/RM-EC/pull/70)。 |
| Issue #14、#15、#16 | 均 **OPEN**。 | 当前 develop `ec2c37f` 的七份 UART/CAN/RS485 Debug 候选已离线构建并登记 ELF/MAP/HEX SHA。Board C UART/CAN 为 **HARDWARE VERIFICATION PENDING**，等待外部对端与供电/隔离现场核验。MC02 UART/CAN/RS485 候选只做离线准备，Flash 写入受 #18 阻断。全部线侧实测 **NOT TESTED**。测试步骤与批次见 [集中硬件验收](HARDWARE_ACCEPTANCE.md)。 |
| PR #71 / 现场验收包 | PR #71 OPEN，base `develop`=`ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71`。独立复审最初 REQUEST CHANGES，随后对修订 head `3f428a23336ba3e76fe75aaefb07205843c48841` 复审 APPROVE；该 SHA 的 push 和 PR Actions 均 29/29。 | 工作包规定开发与现场验收分离，并将七份当前基线候选的哈希和测试批次写入集中验收。PR 未合并。 [PR #71](https://github.com/StKooofw/RM-EC/pull/71) |
| 干净源码包 | `b02fd4f` 源码包由总控独立空目录复建。 | Host 151/151，ARM 10/10，10 份 HEX 与各自 ELF 重导出一致。见下方 #63 集成记录。 |

2026-12-02 远端复核：`develop`=`ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71`，其 push Actions 29/29；`main`=`93ec76f6d7b449d34475d98623d6636725d0ed80`，最近同 SHA Actions 9/9。PR #68/#69/#70 均指向该 develop 基线且未合并。PR #71 的四项独立复审意见已修复并获 APPROVE，结论绑定于 head `3f428a23336ba3e76fe75aaefb07205843c48841`。当前现场候选、批次和外置证据标识见[集中硬件验收](HARDWARE_ACCEPTANCE.md)及 `2026-12-02-hardware-batch/current-develop-candidates/` 下的 SHA-256 清单。Board C 线侧仍 **HARDWARE VERIFICATION PENDING**，MC02 写入仍 **BLOCKED**。

2026-12-02 03:37:30（UTC+08:00），PowerShell `Get-PnpDevice -PresentOnly` 被动枚举到两个 Horco USB 复合设备，串口 COM5 与 COM11 均为 **OK**。本次仅采集主机 PnP 状态，未开启 OpenOCD 或 SWD 会话。板卡映射、目标供电和执行器隔离均为 **NOT VERIFIED**。#18 的 DM-MC02 独立探针访问路径为 **NOT TESTED**，Flash 写入为 **BLOCKED**。外置证据 `2026-12-02-system-convergence/current-pnp-enumeration.json` 的 SHA-256 为 `0eba528b388f3d9bf0352a2b5bbc96ed44493e8baf3c244f21b7922c198605e7`。

### #13 通用诊断输出验证

#64 已将双板 Topic 和 INFRA 的通用服务接入 `rmec_middleware`。仓库内 `rmec_middleware_dji` 的直接消费者是 Host 旧服务测试和独立 ARM 验证，Board C CAN capture/drop 仍使用旧服务源码。旧 C 接口保留。

PR #66 首轮独立审查的历史结论为 **REQUEST CHANGES**，P2 指出队列尚有积压时可能提前恢复。修订 `16e855fefec38c210429ebcd8ea2243e8f15073e` 修复后获独立复审 **APPROVE**，并合入 `develop` 的 `2d6ebf94898d92a7de7d58ff24061ae8c92515dc`。[合并 Actions 27/27](https://github.com/StKooofw/RM-EC/actions/runs/46735953544)

双板 INFRA 诊断任务每周期最多消费两条 ISR 事件。任务确认积压清空且最后故障已静默满 100 ms 后才确认恢复。行缓冲拒收故障记录时持续重试，故障记录成功入队后才提交恢复行。恢复行等待期间，新事件保留在固定容量队列，队列满时计数丢弃。Host 覆盖满队列积压、拒收重试、毫秒回绕、恢复顺序和下一故障。实板 **NOT TESTED**，#18 Flash **BLOCKED**。

### 2026-12-03 轮式 Robot CAN 恢复

[#73](https://github.com/StKooofw/RM-EC/pull/73) 的启动恢复候选为 `13f2b7673d400f3518d5fab5762cfd4a6f06ef31`，依赖 #69。运行期恢复由 `codex/robot-can-runtime-recovery` 承接 Issue #13 与 #15，以 #73 精确 head 为基线。轮式任务改用两板 CAN 实例，先隔离并取回旧终态，再重启同一实例。主动模式要求恢复代次各组安全帧的控制器终态和 ACK、可信的新反馈、有效输入及新的显式使能。静默模式只恢复接收。候选送独立审查，依 #69、#73 和团队合并门禁推进。两板线侧 **HARDWARE VERIFICATION PENDING**，#18 Flash **BLOCKED**。[现场判据](HARDWARE_ACCEPTANCE.md#robot-can-运行期恢复)

### #62 与 #63 集成记录

#62 将交付条件和证据日期修订合入 `develop` 的 `33cd6c651d9dfaa1acaf6d17c020b2d988d6fe4a`，合并 [Actions 27/27](https://github.com/StKooofw/RM-EC/actions/runs/46720492729)。#63 经独立复审批准，合入 `b02fd4fc86b085a1ba01f6319df3839c27bd4465`，合并 [Actions 27/27](https://github.com/StKooofw/RM-EC/actions/runs/46720838179)。正式 Robot 由 Motor Supervision 判定反馈时效，并显式使用 L4 DJI 编码。

总控对 `b02fd4f` 源码包独立空目录复建，Host 151/151、ARM 10/10，10 份 HEX 与各自 ELF 重导出一致。源码包 SHA-256 为 `6dc4f394b7de74c3bf1cc36116c7b01c862175572581727132cbe2eaad53e5b0`，产物索引为外置 `2026-12-02-system-convergence/sha256-b02fd4f.csv`。实板 **NOT TESTED**，#18 Flash **BLOCKED**。

Board C 和 DM-MC02 的软件开发可以继续。MC02 Flash 准入、通信实板证据和正式版本发布分别维护，不用 Host/ARM/CI 结果代替硬件验收。

2026-11-29，北京时间。总控维护。项目目标为单仓库、多 MCU、多机器人，当前优先 Board C、DM-MC02，后续支持 G431。以[原始方案](../architecture/original-proposal.txt)、[六层职责](../architecture/overview.md)及[路线图](../architecture/roadmap.md)为准。L2 System Core 与 L5 Control & Algorithm 各有独立职责。消息、诊断和安全为横切能力。首版 A 是历史里程碑。

## 2026-11-29 执行与交接历史快照

软件基线处于双板启动与通信整合阶段。已有正式入口及编译证据。实板结果、原始证据和先决条件见[集中硬件验收](HARDWARE_ACCEPTANCE.md)及[阻塞记录](BLOCKERS.md)。在通信分支独立复审和实物准备期间，按[研发工作包](../architecture/implementation-plan.md)推进可独立回归的设备链路，保持 Components、Middleware 和车型联验依赖。

| 工作流 | 已启动的范围与续接条件 |
| --- | --- |
| UART / #14 | `feature/ra03-uart-review` 的启动和运行期恢复通过独立技术复审。`feature/uart-bench-validation` 已跟进 #4，复验正式镜像、同步 V1 和 RX 工装。 |
| CAN / #15 | `feature/can-bench-validation` 的恢复取证修订已推送。检查同一次 Bus-Off 恢复代次、有效首帧和真实 ACK 取证入口。 |
| RS485 / #16 | `feature/rs485-bench-validation` 的半帧超时和终态票据修订已通过独立复审。真实对端与精确 TC 同步采样均待验。 |
| 架构与工程 / #13、#17、#18 | SPI2 DMA/BMI088 的补丁和专项 CI 已交付，双板 Topic 工装独立交付。Motor Service 双配置和诊断故障留存分别在 #22、#23 交付并通过独立复审。I2C 组合读恢复 #25、ADC12 启动超时恢复 #26 与 Board C RGB PWM #27 均已交付并通过独立复审。Motor Supervision 的设计 #28 通过独立复审。首个实现 #29 同 SHA CI 通过，独立对话复审 **PASS**，实板 **NOT TESTED**。现阶段保留 Robot 和旧 DJI 服务。包含监督首包的本地源码候选已通过空目录复建。#17 双板 RTOS 实施前置核查已完成，#19 设计增量已通过独立复审。各分支已补齐组合候选所需的源码清单。完整候选已从空目录复建通过，待团队审查与归集。#17 生产接入 **HOLD**，等待实际镜像登记完整性验证和已审的共同基线。#18 写入 **BLOCKED**。 |

### 本轮远端交付

| PR 和远端 head | 同 SHA 验证及后续 |
| --- | --- |
| [#4 UART](https://github.com/StKooofw/RM-EC/pull/4) `a7868be15445f6dd005ab31dd7bd6ad750f66db3` | 调度 tick 驱动重试，业务时间戳保留原时源。Host 102/102、ARM 7/7、[原功能 CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46276629261)。功能已审，当前远端发布清单增量 `bba661eea44aa6f323978b8acbb22388fee5850a` 独立复审通过，ZIP 与 checkout 各 102/102，[最新 CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46365498454)。 |
| [#7 总线归集](https://github.com/StKooofw/RM-EC/pull/7) `ae03310ffc8369bf7db4ce108de28723956820c9` | 保留 #4/#5/#6 的祖先关系和 #12 的等价补丁。实际树 `b8690dabd1715bfe602bead3f945432b0637dc03`。Host 107/107、ARM 5/5、ELF/MAP/HEX、[PR CI 10/10](https://github.com/StKooofw/RM-EC/actions/runs/46277580119)，组合归集独立复审通过。 |
| [#9 UART 工装](https://github.com/StKooofw/RM-EC/pull/9) `d339e7dd0f815cc102178a1695e146e688c71e76` | #4 为祖先。Host 102/102，正式 Robot 和 V1 ARM 11/11，RX 工装 3/3。[同 SHA CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46278281660)，独立增量复审通过。 |
| [#10 CAN 工装](https://github.com/StKooofw/RM-EC/pull/10) `19f32076589565fd333fc5358f829bb500515756` | 仅在恢复成功且代次匹配时登记有效首帧。重复 `BUSY` 修订通过独立复审。[PR CI 10/10](https://github.com/StKooofw/RM-EC/actions/runs/46279068121)。 |
| [#11 RS485 工装](https://github.com/StKooofw/RM-EC/pull/11) `004925a4b1bd24b05ae6bc5658e94319c49691ad` | 终态票据保留各自起止时标。Host 105/105、MC02 ARM 8/8、[PR CI 10/10](https://github.com/StKooofw/RM-EC/actions/runs/46276052513)，独立增量复审通过。 |
| [#20 SPI2/BMI088](https://github.com/StKooofw/RM-EC/pull/20) `6343eb06d625a199714b156ba3b21fc56cef895e` | MC02 SPI2 DMA 异常复位后恢复配置，BMI088 保留上一份完整样本。ARM 6/6，根 Host 89/89，DMA CTest 已在 [PR CI](https://github.com/StKooofw/RM-EC/actions/runs/46277740381/job/141392710763) 实际运行 1/1，专项 CI 修订通过独立复审。 |
| [#21 Topic 工装](https://github.com/StKooofw/RM-EC/pull/21) `8be1c27e259d68e7a4a091941eb9c2e209256852` | 两板共用双订阅者、过期和恢复工装，默认关闭。Host 89/89、双板 ARM 4/4、[PR CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46277420764)。对 #7 组合无冲突，双板 Topic Debug 实际构建通过，工装和构建接入独立复审通过。 |
| [#22 Motor Service](https://github.com/StKooofw/RM-EC/pull/22) `db058b12f0dff088d159a416c4132e9ef7562cf6` | 双配置、两组帧和失联隔离通过 Host 正负向。移除测试 `stdio` 依赖后，双板 `middleware/verify` Debug/Release 4/4 链接通过。独立复审通过，[PR CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46279521773)。 |
| [#23 故障证据留存](https://github.com/StKooofw/RM-EC/pull/23) `fec91b1d3014ea606e91897d2bd3fba3d96365ec` | Host 验证 ISR 队列饱和时任务故障记录仍可读，包含输出拒收、恢复顺序、FIFO 与丢弃计数饱和。独立复审通过，[PR CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46279687792)。 |
| [#24 ARM Middleware 门禁](https://github.com/StKooofw/RM-EC/pull/24) `93c3db077447bd92e72714e7ecbb6003ad4a48ae` | 双板 Robot Release 作业实际链接独立验证目标的 Debug/Release 4/4。旧 #22 快照触发链接失败，当前门禁通过独立复审。[PR CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46280512544) |
| [#25 H723 I2C](https://github.com/StKooofw/RM-EC/pull/25) `f03ba112a17242c67f2ff611fd6a11d82715e4c9` | 正式组合读中途超时、需重建、重试及 I2C2 隔离通过正负向。Host 91/91、ARM 6/6，裸机与 RTOS 新用例均在 [PR CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46280699090) 实际运行。独立复审通过。 |
| [#26 ADC 启动恢复](https://github.com/StKooofw/RM-EC/pull/26) `81c88504062331561715219bad411d4ba9bd5e0d` | ADCAL、ADRDY 超时后仅清理本次获取的 ADC12 组资源；Host 94/94、双板 ARM 4/4、[PR CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46281432867)，独立复审通过。 |
| [#27 Board C RGB PWM](https://github.com/StKooofw/RM-EC/pull/27) `84092225d7d4c6b16bcb4cbd4777f17c049027b8` | TIM5 RGB 三路静态绑定，PSC/ARR 共享、通道独立、UART 所有权保护。Host 90/90、ARM 4/4、[PR CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46282672970)，独立复审通过；波形 NOT TESTED。 |
| [#28 Motor Supervision 设计](https://github.com/StKooofw/RM-EC/pull/28) `a6446aa739854b3b5d2a9b5a826a761705865468` | 明确 L6 所有权、无协议依赖的独立链接目标、旧样本拒绝及断流恢复边界。双架构 C11 声明检查、15 个文档链接和 [PR CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46294216399) 通过。独立设计复审通过，PR 开放。 |
| [#29 Motor Supervision 首包](https://github.com/StKooofw/RM-EC/pull/29) `97ca1d0c530d4a4b117b266714e8362e7ee40f96` | 独立监督模块和两条实际 Host 消费夹具已完成软件验证。达妙故障周期撤销旧请求、PWM 重使能后等待新命令均通过负向对照。分支 Host 93/93、双板独立链接 Debug/Release 4/4、[PR CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46296337669) 与 [push CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46296332670) 通过。独立对话复审 **PASS**。GitHub Review 未提交，PR 以 #28 为基线且开放、未合并。实板 **NOT TESTED**。 |
| [#3 离线安全说明](https://github.com/StKooofw/RM-EC/pull/3) `965255fd1853d9d69ba136159526e4f98423a31c` | 双板验收指南在包内保留 #18 只读与写入门禁、Board C Sector 1 保全。独立增量复审通过，[CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46297514411)。 |
| [#19 启动边界](https://github.com/StKooofw/RM-EC/pull/19) `d1be4404fb78bcf0d2f7a3717ede08838a7f40dc` | 设计增量通过独立复审，[CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46297959362)。基于 `64700005` 的实际 ARM 对象六种组合复验通过，链接夹具 8 拒绝、6 允许，Host 123/123。明确 TIM7 与 UART 双路独立恢复。生产接入 **HOLD**，待门禁证据及共同基线获审。 |
| [#30 源码包 Host 门禁](https://github.com/StKooofw/RM-EC/pull/30) `999f2d1bff4d09a170bb272edfb1a975631d29c9` | 从 ZIP 解包运行 Host 并对账测试名称，独立复审通过，[CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46362699759)。完整组合通过 123 项，缺九项的包虽通过自身测试，仍被清单对账拒绝。 |

总控在独立临时树 `50db198a9925f49478b1b97b2bc2008e5b6b2220` 组合 #7、#9 当时验证提交 `900a62c`、#10、#11、#20 和 #21。主机全量 111/111，另有 DMA 专项 1/1。已构建双板 Robot Debug/Release、MC02 921600、双板 CAN 台架、MC02 RS485 RX-only/Echo、双板 Topic 和 MC02 SPI DMA 共 12 个 ARM 产物，校验 ELF/MAP/HEX 和 HEX 装载范围。后续临时树 `42889effcc6bfd6e50a2327ff5a311ade5fe4db6` 加入 #9 最终证据文档、#10 重复恢复修订及 #22 Host 用例，复跑 Host 111/111、双板 CAN 工装 Debug/Release 4/4。最新临时树 `360629f315ce87e2c4ecfbaccee88a492ce211ba` 加入 #22 ARM 修订和 #23，Host 111/111。纳入至 #27 和最新 PR #8 台账的全 PR 本地合成树 `0b254ea09dae742e9934086725b875b37d8e10dd` 无冲突。与已测树 `f92a937aa102c1d9ae8401e869d23f3768f8e972` 的差异仅为两份台账文档。该精确最新树 Host 119/119、ClangCL DMA 1/1；同代码树验证了 18 个 Board C/MC02 ELF/MAP/HEX 和四个 middleware/verify ARM 镜像，68 条 artifact hash 复读一致、构建警告为 0。监督首包精确合成树 `64700005ced110951940f0c8290bc1964a66336d` 无冲突，Host 123/123、双板独立链接 4/4。各结果属于本地离线候选回归。上述候选的硬件状态均为 **NOT TESTED**，MC02 写入仍 **BLOCKED**。

源码包修订对应本地树 `0b254ea09dae742e9934086725b875b37d8e10dd`。旧包通过内容哈希校验，但在空目录配置 `host-debug` 时缺少两板 UART CMake 子目录。新清单覆盖当前组合的构建和测试输入。内部对照曾补入两份 RA-02 文档。当前候选采用 #3 的离线门禁说明，受控附录分别保管。更新验收指南及台账后，编译输入仍与已复建包逐字节一致，包内门禁链接已验。追加监督首包的本地源码候选基于 `64700005ced110951940f0c8290bc1964a66336d`。打包与摘要核验通过，空目录 Host 123/123、10 个发布 ARM 预设 10/10，包内独立链接双板 Debug/Release 4/4。源码清单引用尚未合入同一远端基线的文件，当前证据状态为本地已验证。

#30 已在组合树 `56ffe674adf46f37adfdaca1b1ed601ec264e824` 重放 Host 作业，源码包和检出目录各通过 123 项，名称逐一相符。#17 仓库外门禁原型复验了接口中转、导入库及配置条件。CMake 4.2.3 双板 Debug/Release 夹具允许 14 项、拒绝 14 项，4 项不支持的路径返回元数据错误，另有 32 项损坏或缺失元数据对照。CMake 3.21.4 的实际元数据为 2.3，原型明确返回不支持。共享归档曾遮蔽依赖归属。增加只消费运行时和 Core 的隔离链接描述后，第二次复验 36 个 ARM ELF，允许 14、拒绝 18、元数据错误 4，另 36 项元数据负向对照。四种配置下删除运行时共享归档边均返回元数据错误。随后在组合树 `05207c1054aff2b6c682c1d4d396f95825dbbf70` 进行仓库外启动试接，Host 125/125，扩展 ARM 23/23。CMake 4.2.3 的独立门禁复验覆盖两板 Debug/Release、16 个场景和 56 个 ELF。保留实际镜像链接输入，仅同时删除两个消费上下文生成记录和运行时到中转目标的类型边，旧原型在四组均误放行（退出 `0`），显式登记该镜像的原型均报告元数据错误（退出 `2`）。两板无 L6 的普通 RTOS 对照均退出 `0`。从必查清单漏登记同一镜像后，组合缺失再次在四组误放行。

#17 首批目标与诊断保留试验（外置证据 `system-core-diagnostics-scope`）复用了组合树 `05207c1054aff2b6c682c1d4d396f95825dbbf70` 上的启动试接。CMake 3.21.4 下，两板 Robot、CAN bench 和普通 RTOS 的 Debug/Release 共 12/12 通过预链接门禁并生成 ELF。两板 BMI088、MC02 FPU 与 UART 共 4/4 保留编译宏、任务创建和启动顺序，加载二进制与各自基准逐字节一致。强制套用原隔离钩子的四项对照均能链接，但全部丢失诊断宏、创建引用及 ELF 定义，验收均拒绝。H7 启动 Host 回归 8/8。上述矩阵覆盖已验证的规范参数。另在 CMake 3.21.4 用 `dmmc02-rtos-debug` 分别传入 `-DRMEC_INFRA_BENCH=ON` 和 `-DRMEC_INFRA_BENCH=2`，两项均成功构建。`migration-scope.cmake` 的字符串白名单与 CMake 的布尔求值不同。`ON` 走 `legacy-unlisted`，ELF 保留 `rmec_infra_create_task`。`2` 被 CMake 判为真，却误入 `isolated`，ELF 缺失该任务创建符号。非规范真值的防漏放仍待验证（外置证据 `system-core-scope-bool`）。

#17 扩展配置枚举及生效分类（外置证据 `system-core-rtos-enumeration`、`system-core-option-classification`）在 CMake 3.21.4 下核对 313 项，185 项成功构建，128 项由 CMake 拒绝，最终审计失败 0 项。旧检查将 Thumb relocation 的线性地址顺序视为执行顺序，误报 9 个 Board C Release 项。改用实际编译参数预处理活动分支，并用反汇编核对调用存在及成功路径可达，九项独立重建及全量重审均通过。按请求实际生效或禁用的配置为 163 项。另有 20 个成功构建项的请求未生效，其中 3 项被目标或分支优先级遮蔽，17 项缺少父功能。两板同时选择 Robot 与 CAN bench 时只装配 Robot，MC02 921600 单独启用时仍为普通 RTOS，M3508/CAN 子选项需要对应父功能。另有 2 项显式关闭 CPU profiling 被 Infra 约束覆盖。宏、创建符号和 ELF 仅作构建证据，静默无效项及实板行为不计功能验收。

#17 Release 多选扩展（外置证据 `release-multi-option`）从 Debug 构建成功且所请求特征均有生效证据的配置中选取 91 项。首次构建和审计通过 90 项。`037-f407-release-multi` 因 Windows 构建目录过深，GCC 无法创建 HAL 对象的 `.obj.d` 依赖文件，同参数改用短路径后通过完整构建和 ELF 审计。最终 91/91，CMake 拒绝和审计失败均为 0。此批结果覆盖选定的 Release 多选配置，完整 Release 组合空间仍待覆盖。313 项枚举中的 20 项静默无效仍单列，宏、创建符号及 ELF 结果仅属构建证据，实板功能 **NOT TESTED**。 随后将原 313 个候选请求全部显式设为 Release 重跑（外置证据 `system-core-release-enumeration/report.json`），覆盖范围大于上述 91 项。CMake 拒绝 128 项，185 项成功生成 ELF，审计失败 0 项。成功构建项中的 20 项仍存在静默无效请求，其中 3 项被优先级遮蔽，17 项缺少父功能，均排除在功能验收之外。此次核验限原候选集合的 Release 配置、构建和产物，运行功能待验。

#17 启动拆分与 RS485 V1 薄转接另作组合重放（外置证据 `system-core-rs485-replay`），基线 `92850165d6426116879cf268fb54d8d6dcab9aa2`，Host 126/126、ARM 8/8。ARM 覆盖两板 Robot 和 MC02 RS485 V1 RX-only、Echo 的 Debug/Release。两组均为仓库外试验，补丁尚未合入生产。生产接入 **HOLD**，其余诊断组合和本轮独立复审待完成。须从实际构建独立核验必查镜像的登记完整性，并在获审共同基线上复核消费上下文。实板 **NOT TESTED**，#18 Flash **BLOCKED**。

将已独立复审的清单增量归集为本地树 `05207c1054aff2b6c682c1d4d396f95825dbbf70`。加法冲突仅涉及发布清单。组合内 467 项输入与远端各分支清单并集一致，零缺项、零额外项。ZIP 与检出目录各通过 Host 123/123，名称逐一相符，空目录复建 Host 123/123、发布 ARM 预设 10/10。正式分支归集仍受团队审查约束。

## GitHub Issue 分发与依赖

[Issue #13](https://github.com/StKooofw/RM-EC/issues/13) 是总控维护的总体路线入口。当前 `main`、`develop` 均以已核验的 `93ec76f6d7b449d34475d98623d6636725d0ed80` 为基线。[主线 Actions](https://github.com/StKooofw/RM-EC/actions/runs/46260443299)

| Issue | 负责人及执行对话 ID | 分支与现有 PR | 首批范围、依赖和状态 |
| --- | --- | --- | --- |
| [#13 平台路线](https://github.com/StKooofw/RM-EC/issues/13) | 总控 `01a22337-2248-7c62-aa10-df1783d7bb69` | `feature/collaboration-governance`，[PR #8](https://github.com/StKooofw/RM-EC/pull/8) 更新台账 | 跟踪 #14–#18、总体六层职责和后续 MCU/机器人扩展。保持开放。 |
| [#14 UART](https://github.com/StKooofw/RM-EC/issues/14) | UART 工作流 `01a22686-7407-7d32-862a-c4d9719b05d2` | `feature/uart-bench-validation`，[PR #9](https://github.com/StKooofw/RM-EC/pull/9) 复用诊断与 V1 复验。软件依赖 [#4](https://github.com/StKooofw/RM-EC/pull/4) 和 [#12](https://github.com/StKooofw/RM-EC/pull/12) | 已发往执行对话。核对实物、测试矩阵、Board C 先行窗口；MC02 921600 新镜像依赖 #18。双板线侧验收 NOT TESTED。 |
| [#15 CAN](https://github.com/StKooofw/RM-EC/issues/15) | CAN 工作流 `01a22689-8c77-7742-99a5-a795ac090686` | `feature/can-bench-validation`，[PR #10](https://github.com/StKooofw/RM-EC/pull/10)，实现 [#5](https://github.com/StKooofw/RM-EC/pull/5) 随 [#7](https://github.com/StKooofw/RM-EC/pull/7) 统一集成 | 已发往执行对话。离线核对端接、独立对端、ACK、过滤、溢出及 Bus-Off 恢复判据。Board C 等总控交接。MC02 实测受 #18 约束。线侧 NOT TESTED。 |
| [#16 RS485](https://github.com/StKooofw/RM-EC/issues/16) | RS485 工作流 `01a22689-c339-79c0-bb94-71cf81bd3f5c` | `feature/rs485-bench-validation`，[PR #11](https://github.com/StKooofw/RM-EC/pull/11)，实现 [#6](https://github.com/StKooofw/RM-EC/pull/6) 随 [#7](https://github.com/StKooofw/RM-EC/pull/7) 统一集成 | 已发往执行对话。离线准备 P4 对端、端接和差分采样。DE/RE、TC、周转、真实应答及故障恢复验收依赖 #18 和实物链路，NOT TESTED。 |
| [#17 System Core](https://github.com/StKooofw/RM-EC/issues/17) | 架构与工程工作流 `01a22347-f7ba-7d11-bb17-a4e3c6d641dc` | `feature/system-core-boundary-design`，[PR #19](https://github.com/StKooofw/RM-EC/pull/19) 以 `develop` 为 base，核对 [#4](https://github.com/StKooofw/RM-EC/pull/4)、[#12](https://github.com/StKooofw/RM-EC/pull/12)、[#7](https://github.com/StKooofw/RM-EC/pull/7) 已交付的差集 | 设计修订已通过独立复审。生产安全门禁及实施等候设计 PR 合并和总控确认组合起点。 |
| [#18 MC02 安全准入](https://github.com/StKooofw/RM-EC/issues/18) | 架构与工程工作流 `01a22347-f7ba-7d11-bb17-a4e3c6d641dc` | `codex/ra-02-flash-offline`，[PR #3](https://github.com/StKooofw/RM-EC/pull/3) 保存历史取证 | 现行 Horco 单工具路径已完成 S0/S1 各两次整扇区只读对照。写入 **BLOCKED**，待实测电压、测点及执行器隔离。每次写入另行核对备份、恢复预期及写后整扇区读回。 |

优先审 #12 并处理 #4 的启动阻塞，同时开展 #17 设计和 #18 只读准备。UART、CAN、RS485 离线准备可并行，实板窗口按板卡和探针串行分配。#4 入 `develop` 后承接 #7 和 #9。#7 入目标分支后再复核 #10、#11 的差异和目标。保留原始五阶段路线和六层职责。

Issue #13–#18 的创建来源 ChatGPT 对话 ID 均待补充。项目所有者已授权新建独立审查对话 `01a2274b-520e-79b1-bce6-520581b8a52d`，已返回首轮独立审查，五项结论和返工见 [PR 依赖表](pr-dependencies.md#独立审查与合并顺序)。总控依实际 PR head 核对执行者签出的分支、完整 diff、CI 和证据，独立审查发现问题后退回原执行工作流，按新 SHA 复审。发布到 main 后验证对应 Actions 和验收证据，再关闭已满足条件的具体 Issue。现有 PR 以 `Refs` 关联，保留 Issue 供最终验收。

首批执行交付的远端 SHA 已核对。四项 PR 仍开放，已交同一独立审查队列。

| Issue / PR | 远端 SHA | 结果 |
| --- | --- | --- |
| #14 / [#9](https://github.com/StKooofw/RM-EC/pull/9) | `7ab98ccfb8f910a960dd2a841793e1c0dd5172f3` | 双板 UART 对账判据经独立复审，现场缺对端及采样链路。[CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46265770249) |
| #15 / [#10](https://github.com/StKooofw/RM-EC/pull/10) | `6074c6b0a597e080c02224b15016222cd653f664` | CAN 端接和线侧判据离线复核完成，实板待验。[CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46262875271) |
| #16 / [#11](https://github.com/StKooofw/RM-EC/pull/11) | `1503cd499a7f395713b252502fc2646ff4e51256` | RS485 工装的断流残帧修订已推送，独立复审通过。差分采样与真实对端待确认。[CI](https://github.com/StKooofw/RM-EC/actions/runs/46265910177) |
| #17 / [#19](https://github.com/StKooofw/RM-EC/pull/19) | `c270f1501f993cc506847917578720c963364746` | System Core 设计已独立复审，实施待定。[CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46265772450) |

## 工作包状态与依赖

| 工作包 | 当前状态及验收 | 独立审阅入口和下一项 |
| --- | --- | --- |
| RA-00 接管 | 已建立接管基线及路线。历史认知校准提供本机只读审计报告，无独立 Git 变更。 | 架构与工程跟踪六层依赖、双板证据和发布门禁。 |
| RA-01 工程门禁 | 已合并并验证。`main` 为 `93ec76f6d7b449d34475d98623d6636725d0ed80`，保留 `cefcbe1` 为第二父提交，完整树与修复 head 一致。本地 main 已快进，远端同 SHA Actions 9/9。 | [PR #1](https://github.com/StKooofw/RM-EC/pull/1) · [主线 CI](https://github.com/StKooofw/RM-EC/actions/runs/46260443299)。项目所有者批准本次非作者审阅例外。 |
| RA-02 MC02 | 离线报告通过独立技术审查，GitHub 非作者 Review 待办。新镜像写入 **BLOCKED**。Board C 使用原 ST-LINK；MC02 经 Horco 只读的 Sector 0 与归档一致。独立有线身份、供电和接线待现场确认。 | [PR #3](https://github.com/StKooofw/RM-EC/pull/3) · [独立探针附录](https://github.com/StKooofw/RM-EC/blob/f900229b65a995851b1d40431f4eac456299187c/docs/development/ra02-independent-probe-readiness.md)。架构与工程管门禁，与 UART 串行预约台架。 |
| RA-03 双板 UART | 已推送并归集设计、公共 RX、两板适配、System Core、Robot 消费和台架诊断。`a0fee6d` 软件集成 Host 100/100、ARM 11/11、CI 9/9，确认 V1 诊断构建、强向量和冲突拒绝。Board C 两扇区复核各两次一致；双板真实 DBUS、裁判、连续 RX、错误恢复、MC02 921600 吞吐 **NOT TESTED**。缺少已确认的对端与采样链路，MC02 还受 RA-02 门禁。 | [PR #4](https://github.com/StKooofw/RM-EC/pull/4) · [台架记录](https://github.com/StKooofw/RM-EC/blob/d5366636a981506c353f9aed9a6f3f25b9634914/docs/development/ra03g-uart-hardware.md)。UART 工作流承接双板及 V1 回归。Board C Bootstrap 首次让出 CPU 时的 TIM7 争用已在 Host 复现。修复 [PR #12](https://github.com/StKooofw/RM-EC/pull/12) 通过独立技术审查，GitHub 非作者 Review 待办。#4 已实现运行期终止故障恢复和两路初次启动重试，HAL 冻结时的重试修复已推送并通过独立技术复审。 |
| RA-04a/c CAN | 设计和实现均已推送。双板实际 Classic 后端通过专项 Host/ARM。实板 ACK、线速/过滤、过载及 bus-off 恢复 **NOT TESTED**。业务使用现有 V1。 | [PR #5](https://github.com/StKooofw/RM-EC/pull/5)。CAN 工作流负责两板、保留邮箱/过滤/完成与 ACK、错误恢复的独立语义。 |
| RA-04b/d RS485 | 设计和实现均已推送。MC02 P4/USART2 实际后端通过专项 Host/ARM。真实 DE/RE、TC 到 A/B 释放、周转、部分发送中止、错误恢复和实际响应 **NOT TESTED**，上板受 RA-02 门禁。 | [PR #6](https://github.com/StKooofw/RM-EC/pull/6)。RS485 工作流承接 P4 与对端验收。 |
| RA-04 主控组合 | 冻结、设计和两个实现已归集。`76d0554` 软件集成 Host 105/105、ARM 11/11、CI 10/10；依赖 #4、#5 增量及非作者审查后进入 `develop`。 | [PR #7](https://github.com/StKooofw/RM-EC/pull/7)、依赖 [PR #4](https://github.com/StKooofw/RM-EC/pull/4) 和两个专项审查。共享资源、生命周期、异步所有权、ISR 与恢复依 [冻结记录](https://github.com/StKooofw/RM-EC/blob/bb52238eb13ce37431548afe45b84869cf0d4640/docs/architecture/ra04-shared-contract.md)。 |
| 协作整改 | 逐工作树核验、重复对话归口、补建 GitHub 审阅入口与 CI。 | [关联事项 #2](https://github.com/StKooofw/RM-EC/issues/2)记录本轮审阅入口，[制度](collaboration.md)与[任务模板](work-package-template.md)随[整改 PR #8](https://github.com/StKooofw/RM-EC/pull/8)评审。 |

## 历史分支与交付快照

以 GitHub `StKooofw/RM-EC` 的 `git ls-remote --heads`、PR 和 Actions API 核查。下表完整 SHA 同时是盘点时的本地与远端 SHA，所有列出的分支均已推送。现有工作树的分支、跟踪文件与未跟踪改动均已核查；17 个初始工作树无待提交文件。主工作区的原始资料和在用工作流的 Flash 备份留在本机忽略目录。部分归档专项的忽略文件没有随托管检出恢复。关联 PR 标为「覆盖」时表示历史子包由汇总 PR 承接。PR #1 已合并并验证。本表中的历史专项提交用于复现，当前 PR 审查与合入顺序见 [PR 依赖表](pr-dependencies.md)。

| 工作包或基线 | 分支 | 本地 = 远端 SHA | PR | 同 SHA Actions |
| --- | --- | --- | --- | --- |
| 合并前主线快照 | `main` | [`dec3f19a43d989d71e7ebb23f793b2b6a5302774`](https://github.com/StKooofw/RM-EC/commit/dec3f19a43d989d71e7ebb23f793b2b6a5302774) | — | [失败](https://github.com/StKooofw/RM-EC/actions/runs/46166471010) |
| RA-01 | `codex/ra-01-ci` | [`cefcbe1591c8e105a637ba6cc5e9867c05721812`](https://github.com/StKooofw/RM-EC/commit/cefcbe1591c8e105a637ba6cc5e9867c05721812) | [1](https://github.com/StKooofw/RM-EC/pull/1) | [通过](https://github.com/StKooofw/RM-EC/actions/runs/46173440388) |
| RA-02 | `codex/ra-02-flash-offline` | [`f900229b65a995851b1d40431f4eac456299187c`](https://github.com/StKooofw/RM-EC/commit/f900229b65a995851b1d40431f4eac456299187c) | [3](https://github.com/StKooofw/RM-EC/pull/3) | [通过](https://github.com/StKooofw/RM-EC/actions/runs/46249671875) |
| RA-03a 设计 | `codex/ra-03a-uart-design` | [`24e56dd50986912d8f0869dc129e1ca08a23be15`](https://github.com/StKooofw/RM-EC/commit/24e56dd50986912d8f0869dc129e1ca08a23be15) | [4 覆盖](https://github.com/StKooofw/RM-EC/pull/4) | [通过](https://github.com/StKooofw/RM-EC/actions/runs/46189935748) |
| RA-03b 合同 | `codex/ra-03b-uart-contract` | [`d064ff2ad0fbb68eabc5a42689f46ab4314ff6a1`](https://github.com/StKooofw/RM-EC/commit/d064ff2ad0fbb68eabc5a42689f46ab4314ff6a1) | [4 覆盖](https://github.com/StKooofw/RM-EC/pull/4) | [通过](https://github.com/StKooofw/RM-EC/actions/runs/46189012574) |
| RA-03c System Core | `codex/ra-03c-system-core` | [`7a3c131b8baa659fdd6d9ed859dc60b6c49ec772`](https://github.com/StKooofw/RM-EC/commit/7a3c131b8baa659fdd6d9ed859dc60b6c49ec772) | [4 覆盖](https://github.com/StKooofw/RM-EC/pull/4) | [通过](https://github.com/StKooofw/RM-EC/actions/runs/46190220036) |
| RA-03d Board C | `codex/ra-03d-board-c-uart` | [`4a470a08d4d909d797ea0702e365e4d9608c25b5`](https://github.com/StKooofw/RM-EC/commit/4a470a08d4d909d797ea0702e365e4d9608c25b5) | [4 覆盖](https://github.com/StKooofw/RM-EC/pull/4) | [通过](https://github.com/StKooofw/RM-EC/actions/runs/46190693226) |
| RA-03e MC02 | `codex/ra-03e-dmmc02-uart` | [`8fb9bcd90325b9e31c05480c8117006c2de57f19`](https://github.com/StKooofw/RM-EC/commit/8fb9bcd90325b9e31c05480c8117006c2de57f19) | [4 覆盖](https://github.com/StKooofw/RM-EC/pull/4) | [通过](https://github.com/StKooofw/RM-EC/actions/runs/46236665967) |
| RA-03f Robot RX | `codex/ra-03f-robot-uart-rx` | [`e23a320caaefcc588297a7f5b5e18816df28085d`](https://github.com/StKooofw/RM-EC/commit/e23a320caaefcc588297a7f5b5e18816df28085d) | [4 覆盖](https://github.com/StKooofw/RM-EC/pull/4) | [通过](https://github.com/StKooofw/RM-EC/actions/runs/46243562253) |
| RA-03g 台架准备 | `codex/ra-03g-uart-hardware` | [`d5366636a981506c353f9aed9a6f3f25b9634914`](https://github.com/StKooofw/RM-EC/commit/d5366636a981506c353f9aed9a6f3f25b9634914) | [4 覆盖](https://github.com/StKooofw/RM-EC/pull/4) | [通过](https://github.com/StKooofw/RM-EC/actions/runs/46245861462) |
| RA-03 软件组合 | `codex/ra-03-uart-integration` | [`a0fee6d2b65613a1043d4ea4face1986827d6dde`](https://github.com/StKooofw/RM-EC/commit/a0fee6d2b65613a1043d4ea4face1986827d6dde) | [4 覆盖](https://github.com/StKooofw/RM-EC/pull/4) | [通过](https://github.com/StKooofw/RM-EC/actions/runs/46243747445) |
| RA-03 汇总审阅 | `feature/ra03-uart-review` | [`d8f7280660deb25b2c680451983eaef3fb3779d8`](https://github.com/StKooofw/RM-EC/commit/d8f7280660deb25b2c680451983eaef3fb3779d8) | [4](https://github.com/StKooofw/RM-EC/pull/4) | [通过](https://github.com/StKooofw/RM-EC/actions/runs/46247239769) |
| RA-04a CAN 边界 | `codex/ra-04a-can-boundary-review` | [`25f8f2c08bea213dbb7c2a5c6807c0c4da0116d2`](https://github.com/StKooofw/RM-EC/commit/25f8f2c08bea213dbb7c2a5c6807c0c4da0116d2) | [7 覆盖](https://github.com/StKooofw/RM-EC/pull/7) | [通过](https://github.com/StKooofw/RM-EC/actions/runs/46243557166) |
| RA-04b RS485 边界 | `codex/ra-04b-rs485-boundary-review` | [`daad375fa0087d65eb888dddc234f6184a65ed97`](https://github.com/StKooofw/RM-EC/commit/daad375fa0087d65eb888dddc234f6184a65ed97) | [7 覆盖](https://github.com/StKooofw/RM-EC/pull/7) | [通过](https://github.com/StKooofw/RM-EC/actions/runs/46243709615) |
| RA-04 共享冻结 | `codex/ra-04-shared-contract` | [`bb52238eb13ce37431548afe45b84869cf0d4640`](https://github.com/StKooofw/RM-EC/commit/bb52238eb13ce37431548afe45b84869cf0d4640) | [7 覆盖](https://github.com/StKooofw/RM-EC/pull/7) | [通过](https://github.com/StKooofw/RM-EC/actions/runs/46245297253) |
| RA-04c CAN 实现 | `codex/ra-04c-can-impl` | [`7d91ef9732587508ca9e7bb75fc29082472fab1c`](https://github.com/StKooofw/RM-EC/commit/7d91ef9732587508ca9e7bb75fc29082472fab1c) | [5](https://github.com/StKooofw/RM-EC/pull/5) | [通过](https://github.com/StKooofw/RM-EC/actions/runs/46246656148) |
| RA-04d RS485 实现 | `codex/ra-04d-rs485-impl` | [`d9f7efca5ff9bb2de4647fc0c7c03d08602dc6b8`](https://github.com/StKooofw/RM-EC/commit/d9f7efca5ff9bb2de4647fc0c7c03d08602dc6b8) | [6](https://github.com/StKooofw/RM-EC/pull/6) | [通过](https://github.com/StKooofw/RM-EC/actions/runs/46246547511) |
| RA-04 软件组合 | `codex/ra-04-bus-integration` | [`76d05542f0cc238fbeeba2c9e9b500bc6c3ec880`](https://github.com/StKooofw/RM-EC/commit/76d05542f0cc238fbeeba2c9e9b500bc6c3ec880) | [7 覆盖](https://github.com/StKooofw/RM-EC/pull/7) | [通过](https://github.com/StKooofw/RM-EC/actions/runs/46246850548) |
| RA-04 汇总审阅 | `feature/ra04-bus-review` | [`286bf6b3642c964c2aedc3d9d42a4df305d95515`](https://github.com/StKooofw/RM-EC/commit/286bf6b3642c964c2aedc3d9d42a4df305d95515) | [7](https://github.com/StKooofw/RM-EC/pull/7) | [通过](https://github.com/StKooofw/RM-EC/actions/runs/46247256763) |

PR 事件的独立运行也已通过。RA-02 [46247232037](https://github.com/StKooofw/RM-EC/actions/runs/46247232037)、CAN [46247244837](https://github.com/StKooofw/RM-EC/actions/runs/46247244837)、RS485 [46247252321](https://github.com/StKooofw/RM-EC/actions/runs/46247252321)。

## 对话盘点与承接

| 历史对话或分工 | 核对结果 | 承接入口 |
| --- | --- | --- |
| 项目长期接管与 YOLO | 主控持有 RA-03/RA-04 组合与共享合同，维护路线、审查和合并。 | 保留为总控。 |
| RA-01 CI 与工程门禁 | 工程检查修复已合并，主线 CI 已验证。 | 保留为架构与工程工作流，同时协调 RA-02。 |
| RA-02 Flash 离线复核 | 两份已推送文档，硬件门禁仍开放事项。 | 将离线专项移交架构与工程。 |
| RA-03a UART 与 System Core 设计 | 设计在 `24e56dd`，原软件组合 `a0fee6d` 未包含该提交。汇总 `d8f7280` 包含两者与台架准备。 | UART 工作流，跨模块启动职责由架构与工程参与。 |
| UART 公共异步合同与 Host | RA-03b 提供同一公共 RX 及后端接口。 | UART 工作流。 |
| System Core 启动与任务所有权 | RA-03c 提供两板静态任务入口。属于 `a0fee6d` 的独立祖先，职责与 UART 公共接口分开。 | 架构与工程维护系统职责，UART 接管本次组合。 |
| Board C 异步 UART 适配，两条对话 | 同一工作树和分支，同一最终 `4a470a0`。读到相同实现交付；无第二分支、未提交文件或活跃写入。 | 归档两条，UART 工作流唯一承接。 |
| DM-MC02 异步 UART 适配，两条对话 | 同一工作树和分支。首轮 `40b70ad` 是最终 `8fb9bcd` 的祖先，后者补寄存器、启动和资源回归。无第二分支或未提交冲突。 | 归档两条，UART 工作流唯一承接。 |
| 两板 Robot UART RX 消费者 | RA-03f 复用 RA-03b 接口并在装配接入两板适配。其 final SHA 已进入软件组合。 | UART 工作流。 |
| RA-03g 双板 UART 实板验证 | 台架软件和只读证据已交付，实际 UART 输入验收待现场。 | 保留并作为 UART 工作流。 |
| Classic CAN / RS485 公共边界审查，各一条 | 各自提交只有一份设计报告，分支与 CI 均真实存在。两份报告已进入 RA-04 汇总入口。 | 分别移交 CAN、RS485 工作流。 |
| RA-04c / RA-04d 实现，各一条 | 两份代码在同一冻结提交上分支，改动路径交集为零。 | 保留为 CAN、RS485 工作流。 |
| 项目认知校准与执行偏差审计 | 只读任务，工作区主线未改。历史报告在本机 `out/project-alignment-audit/`。 | 架构与工程保留其问题依据。 |

重复分配产生了重复对话和在同一个工作树并发修改的可能性。当前 Git 证据可确认最终实现只有一条分支链。软件组合的 `d064ff2`、`7a3c131`、`4a470a0`、`8fb9bcd`、`e23a320` 均为 `a0fee6d` 的祖先。公共合同、两板适配、启动注入和消费者各有使用边界。组合已经解决 H7 CMake 与 Host mock 接线重叠，V1 冲突负向用例与两板向量回归均有记录。后续只发给现有 UART 入口，涉及公共启动或总线资源时由总控协调。

## 推进条件

- UART 优先验证已有设备和参考接线、V1 可构建及可复验，按台架矩阵补连续 RX、错误恢复和数据计量。与 CAN 串行使用 Board C 台架。MC02 只在实物确认和 RA-02 明确放行后启动新候选。
- CAN 在独立工作流核查新 API 的双板短周期验收入口与台架对端。先安排可判别的过滤、真实 ACK、有界恢复，再按容量评估峰值运行。RS485 独立准备 P4 对端、方向测量和超时中止，核查 USART2/UART5 的共享配置和回滚。两者可并行离线工作。
- 架构与工程保留 PR #1 合并证据，审核 L2 依赖和增量门禁，维持 RA-02 安全附录。主控按依赖顺序做统一合并后核验与系统回归，增量结果只更新本台账。

## 整改执行记录

已置顶总控，复用原 RA-03g、RA-04c、RA-04d、RA-01 对话执行 UART、CAN、RS485、架构与工程后续。四个工作流已收到下一包指令。UART 已推出 `feature/uart-bench-validation` 的 `ec86618199b07e9b8e5080a63c9cafb7b0f1f82b`，提供 V1 兼容和诊断产物复验。实板输入仍待取证。CAN、RS485 工装与 Host 回归均已交付，见 #10 与 #11 的远端 SHA 和 CI。实板使用各自对端采证，Board C 由主控串行安排。 [UART 跟进 PR #9](https://github.com/StKooofw/RM-EC/pull/9) · [同 SHA Actions 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46248165644)

12 条完成的专项与审计对话已归档，其中四条为两组重复 UART 适配对话。

Codex 在归档时清理了九个托管检出。已按原路径、原分支和相同 SHA 恢复已跟踪内容。部分本地忽略的历史专项日志和构建输出尚不可核验，原始记录以保存的主控证据与同 SHA Actions 为准。主控 RA-02 对照、RA-03 组合 CTest 与在用的 RA-03g Flash 备份已核查仍在。后续归档先外置备份并核对忽略证据。

早期项目初始化、原方案对照与版本历史核查保留为历史参考，均使用主工作区。可独立核对的主线提交见上表。其各自当时未提交的独立快照不能从现有远端分支反推。

当前堆叠审阅的完整基线、SHA 与合入顺序见 [PR 依赖表](pr-dependencies.md)。表中组合回归与实板状态分别登记。

## 2026-11-30 通信堆叠离线复建

总控重新读取实时远端状态后，为待集成通信栈建立独立检出并进行顺序合成复建。基线 `main`/`develop` 均为 `93ec76f6d7b449d34475d98623d6636725d0ed80`。参与工作分支为 #4 `bba661eea44aa6f323978b8acbb22388fee5850a`、#7 `9cfd013201d28a54220a46f4e84c3d70b629ae78`、#9 `f19994ba598166250a53e6c0791ccd8955560456`、#10 `1a20ff5da612eec3eb5f00273aacb496674f4e2a`、#11 `2e6e38168f946f524813fd4be95fb237adaae8f7`。这些 head 的 PR/Push Actions 均成功，PR 均保持 OPEN。

`#4 → #7 → #9 → #10 → #11` 的实时 head 顺序回放无树冲突。#5 的 CAN 实现和 #6 的 RS485 实现已是 #7 祖先，不再另行重复叠加。#12 的修复等价包含在 #4；单独预演 #12→#4 会与 `tests/unit/uart_board_c/FreeRTOS.h` 冲突。离线最终候选 `128ed7f4eba635c1e7202fe9e363ba5fd7544117` Host 111/111，十个板级 ARM Debug/Release 或台架构建通过，30 个 ELF/MAP/HEX 均生成，HEX 与 ELF 重导出的 Intel HEX 一致。ARM 编译警告 0。Host 存在既有 MSVC C4819，Robot CMake preset 另有既有未使用变量警告。

候选提交没有推送，没有 PR，也没有合并。它只证明当前通信栈差集可以组合与构建，不代表独立审查门禁、线上集成或实板通过。实板状态继续 NOT TESTED，Issue #18 写入 BLOCKED。逐 PR 文件差集和 merge-base 记录、完整原始日志及 30 个产物 SHA-256 索引见主控外置证据包 `2026-11-30-pr-stack-retarget/`。

PR #33（Issue #17）`6747e2aece033c60f522e1cf48c391f451e96491` 基于 #7 `9cfd013201d28a54220a46f4e84c3d70b629ae78`。Push 与 PR Actions 均 10/10。独立审查 **REQUEST CHANGES**，待修复增量重链、归档成员同构建来源校验、直接目标构建 post-link 覆盖、缓存 profile 切换和 runtime include 对账五项。该审查快照中 PR 保持开放，基线为 #7。该实现是受限 profile 切片，不代表完整 626 候选矩阵或旧诊断路径全覆盖。双板硬件 NOT TESTED，Issue #18 写入 BLOCKED。源码包复建证据见外置证据包 `2026-12-01-system-core-python-readability/` 和 `2026-12-01-system-core-release-ndebug/`。

## 2026-12-01 develop 集成批次

`develop` 从 `93ec76f6d7b449d34475d98623d6636725d0ed80` 前进到 `edb64797afef529c65ed5db61185a53d0e083590`。依次合入 #27 Board C RGB PWM、#4 双板 UART、#25 MC02 I2C 回归、#7 CAN/RS485、#20 MC02 SPI DMA 修复和 #9 UART 工装。每次以非作者独立技术 APPROVE、远端原始 head、实际差集和本地组合回归为合入依据。独立结论保存在项目审查对话。六个 GitHub 合并 SHA 均复跑 Host、两板 ARM Debug/Release 和同 SHA Actions。[完整盘点与证据](pr-dependencies.md#已核验的目标分支批次)

`main` 的发布基线仍是 `93ec76f6d7b449d34475d98623d6636725d0ed80`。#10/#11/#32 转向 `develop` 后完成独立审查及合并，见下段。#33 在该时间点的 head `4204c729e6c0f40ac7b4019a5cc44557cf1928c6` 正在合成验证，功能 PR 尚未合入。Board C 的 PWM 波形、两板 UART 与 CAN 线侧、MC02 RS485 均为 **NOT TESTED**。Issue #18 的写入准入为 **BLOCKED**。相关硬件 Issue 仍开放。

随后合入 #10、#11、#32，`develop` 前进到 `b62c7d666d0d1aa0d1b5e439ffb3dfd84b5435fa`。Host 114/114、两板 Robot Debug/Release 4/4，同 SHA Actions 10/10。两板 CAN 台架与 MC02 P4 只收和应答工装已完成软件集成。Board C 和 MC02 线侧仍为 **NOT TESTED**，MC02 写入为 **BLOCKED**。

#26 随后合入，`develop` 前进至 `6f2c151ae718802095268b0be07afec02ecfd6fc`。合并保留 ADC 修复头、当前 develop 和仅有的发布清单冲突修复。新 SHA Host 119/119、两板 Robot Debug/Release 4/4、Actions 10/10。[合并与验证](pr-dependencies.md#canrs485-台架与-uart-记录归集)


2026-12-01 后续合入 #26 ADC 启动恢复，随后 #8 治理与台账进入 `develop`。当前目标 SHA 为 `bbc3d91ebba5bd0b42679aaa3300230e20aae41c`，`main` 仍保持 `93ec76f6d7b449d34475d98623d6636725d0ed80`。#33 在当时的组合提交 `4852ba89552ad10f03f979628ca925eda5e43659` 通过同 SHA CI，该 head 独立复审为 **REQUEST CHANGES**，剩余问题为 Release 编译优化选项的顺序核验。Issue #17 保持开放。两板实板验收仍待执行，#18 写入 BLOCKED。

`develop` 随后合入 #22、#23、#24、#30 和 #21，推进到 `4ddfafe07d3c882a7bc858d47be5eab9a3befd27`。本地 Middleware 与诊断组合 Host 119/119，两板 Middleware 链接和 INFRA 各 4/4。源码包 CI 组合 Host 检出和解包均 119/119，DMA 1/1。Topic 的两板 Debug/Release 工装 4/4，工作流正在将其启动路径同步至 #33。各合并 SHA 的 Actions 均为 10/10。


### L5 轮式功率限幅复用（Issue #13）

`codex/shared-chassis-power-limit` 从 `develop` `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71` 起步。两板轮式应用与旧裁判兼容入口共享 `rmec_power_effort_scale`。L5 接收 W、J，返回 0 到 1 的归一化输出上限。各调用者负责时效与使能，现有 90% 功率预算和 20 J 缓冲策略保留。无效数值令输出限幅为零。台架实际功率、时序和回退 **HARDWARE VERIFICATION PENDING**，MC02 Flash 按 #18 继续 **BLOCKED**。

### System Core 与 RS485 归集结果

`develop` 软件基线推进到 `d2c8e5b90c0e23c971017ad41e35d59766d5f684`，发布分支 `main` 为 `93ec76f6d7b449d34475d98623d6636725d0ed80`。#33 将受审配置的 System Core 回调与运行时门禁接入两板。#35 让 BSP 持有公开 RS485 V1 端口，V1 和异步路径共用 P4 描述和 USART2 所有权。#34 承接 #3 的通用指南增量，原取证附录由专项负责人受控管理。

当时合并基线 Host 127/127，Actions 10/10。Issue #17 继续追踪诊断配置覆盖、双板实际运行和架构验收。Board C / DM-MC02 的 UART、CAN 及 MC02 RS485 实板新增项目为 **NOT TESTED**，Issue #18 的 MC02 独立只读和写入为 **BLOCKED**。 [准确合并 SHA 和软件证据](../architecture/execution-log.md)


### BMI088 双板启动恢复（Issue #13）

`codex/bmi088-sampling-lifecycle` 的双板共用采样任务可在受控退避后恢复临时启动故障。Host 实际任务入口覆盖总线暂忙、已认领后的传输超时与清理、新样本以及不支持 ID 停用。两板静态、轮询与 MC02 DMA 现场行为按候选版本采证，状态为 **HARDWARE VERIFICATION PENDING**。MC02 写入继续受 #18 门禁约束。

### BMI088 运行期恢复（Issue #13）

`codex/bmi088-confirmed-release` 基于 #78 候选。运行期恢复以 BSP 确认 SPI 释放为重启边界，Host 注入持续故障与释放失败，覆盖保留认领、无旧数据和独立的新样本。MC02 DMA 台架额外检查活动流阻止 SPI 释放。双板 **HARDWARE VERIFICATION PENDING**，MC02 写入 **BLOCKED**。

### 双板 Robot 与 BMI088 装配（Issue #13）

`codex/wheeled-bmi088-composition` 基于 BMI088 运行期恢复候选。双板组合由应用回调创建采样和控制任务。按现行矩阵保留组合镜像类别，并以 L2 对象的 Arm 符号及 Host 实际入口核验任务创建归属。轮式控制使用惯性数据的应用验证仍待开展，双板 **HARDWARE VERIFICATION PENDING**。

### 双板轮式惯性观察（Issue #13）

`codex/wheeled-imu-observer` 以双板组合装配候选为基线。使用生产采样入口发布带代次的 IMU Topic，双板轮式 Robot 消费并在实际周期输出只读倾角状态。超时和断点触发重建，物理精度与运行预算待双板现场测量。实板 **HARDWARE VERIFICATION PENDING**。MC02 写入受 #18 门禁约束。

### Robot 与 BMI088 组合镜像的 System Core 门禁（Issue #17）

Board C 与 DM-MC02 的四个 Robot＋BMI088 Debug/Release 配置进入 System Core 链接前后统一门禁。组合镜像由应用回调创建两项任务，独立 BMI088 镜像继续通过诊断回调装配。检查从镜像入口到应用描述和回调的重定位链，以及 L2、BSP、Platform 依赖、实际链接输入和 ELF。实板仍为 **HARDWARE VERIFICATION PENDING**，MC02 Flash #18 **BLOCKED**。

### 轮式 Robot 监督及 UART V1 回归修复

#39 恢复 DM-MC02 裸机 UART V1 的 Debug/Release 配置，保留同步与异步端口所有权互斥。合并至 `3fe3ac2f4a6c57c1de550130a2a2e017febb2af3`，源码包 Host 127/127，发布 ARM 10/10，六种 UART V1 兼容镜像通过。 [合并 Actions 12/12](https://github.com/StKooofw/RM-EC/actions/runs/46605049712)

#38 的轮式 Robot 监督已合入 `a96b02bfa56fde6a9368afc029ee9c48231c81ab`。独立复审确认最终输出阶段超预算时正确记录故障，下一健康周期才恢复。源码包与检出 Host 各 139/139，双板 Robot Debug/Release 4/4。现场观测项目见[集中验收](HARDWARE_ACCEPTANCE.md#轮式-robot-电机监督)。 [合并 Actions 12/12](https://github.com/StKooofw/RM-EC/actions/runs/46606929996)

### System Core RTOS 运行时链接边界

PR #49 的 `1bf6513d83e91690e4a098df15f6a136440fca3d` 经独立技术复审批准，合入 `develop` 的 `b8ac763579e152a4d3767ef1c7264d67a318005e`。该基线 Host 139/139，两板 Robot Debug/Release 4/4。链接边界检查覆盖已有独立运行时目标的配置，其他诊断保留分阶段迁移。实板 **NOT TESTED**，Issue #18 写入 **BLOCKED**。[合并 Actions 12/12](https://github.com/StKooofw/RM-EC/actions/runs/46629216397)

PR #50 的 `34a46e5762f6579aef7fe3606be88373d83c27cf` 经独立技术复审批准，合入 `develop` 的 `a83c3386989d243076fc24eea2e52023edaf335d`。合并基线 Host 143/143，两板 Robot 和 Topic Debug/Release 8/8，八份 HEX 与 ELF 重导出一致。两板 Topic 进入独立运行时门禁，Host 编译真实固件入口验证 Topic 回调交接。实板 **NOT TESTED**，Issue #18 写入 **BLOCKED**。[合并 Actions 16/16](https://github.com/StKooofw/RM-EC/actions/runs/46635441278)

PR #51 经独立技术复审批准，合入 `develop` 的 `8b16d2a7e3275546617c8e0e64e8bb92147d19a0`。合并基线 Host 147/147，两板 Robot 和 INFRA Debug/Release 8/8。独立 INFRA 纳入运行时门禁，H7 混合诊断保留原启动路径。实板 **NOT TESTED**，Issue #18 写入 **BLOCKED**。[合并 Actions 20/20](https://github.com/StKooofw/RM-EC/actions/runs/46639440473)

PR #53 经独立技术复审批准，合入 `develop` 的 `0aed109ba196a5b60788fb05abca3b873b78fd55`。合并基线 Host 149/149、#52 对账回归 8/8，双板 Robot 和六个 BMI088 ARM 构建共 10/10。两板独立 BMI088 示例及 DM-MC02 专用 SPI2 DMA 示例已纳入运行时门禁。实板 **NOT TESTED**，Issue #18 写入 **BLOCKED**。[合并 Actions 24/24](https://github.com/StKooofw/RM-EC/actions/runs/46643389099)

PR #54 经独立技术复审批准，合入 `develop` 的 `f91654bcdba400487e6d213a0622e2d0c07e5a79`。合并基线 Host 150/150、UART 专项 8/8、ARM 10/10。DM-MC02 独立 RTOS UART V1 Debug/Release 已纳入运行时门禁。实板 **NOT TESTED**，Issue #18 写入 **BLOCKED**。[合并 Actions 26/26](https://github.com/StKooofw/RM-EC/actions/runs/46645903401)

## 双板通信与诊断组合候选 `5fd1fd7`

`codex/reviewed-system-reconciliation` 已快进到 `5fd1fd739bb6873f84e07f2154ab62d77519a140`。它包含 #71 的通信现场包索引和 #90 的日志导出修订。远端 `develop` 为 `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71`，`main` 为 `93ec76f6d7b449d34475d98623d6636725d0ed80`。组合源码包核验 519 个归档成员，Host 173/173、ARM 16/16，包含六套 Robot/BMI088 混合配置。复建中断后从同一解包目录补验三套 MC02 混合配置，两套使用新构建目录。16 份 HEX 与对应 ELF 重导及上一候选逐字节一致。外置证据 `robot-log-field-5fd1fd7/` 包含原始复建与续跑日志、产物摘要及远端状态。[组合 Actions 35/35](https://github.com/StKooofw/RM-EC/actions/runs/47258696448)

CAN 恢复栈按 #69 → #73 → #74 集成。#69 面向 `develop` 并等待团队非作者审阅，#73 和 #74 保持草稿。源码包发布栈按 #72 → #84 集成。#71 与 #90 仍开放。现场使用[组合通信包](HARDWARE_ACCEPTANCE.md#双板通信组合现场包)所列源码和镜像，UART、CAN、RS485 线侧及当前 Robot SWD 日志导出为 **HARDWARE VERIFICATION PENDING**。MC02 Flash 写入受 Issue #18 门禁约束，保持 **BLOCKED**。

## 2026-12-04 组合验证与现场准入

系统验证候选 `f21a5e04cff2b6b62e7bfa56d7378bfe62a0e2c2` 包含 UART 恢复回归 #97、CAN 首帧报告 #98 和 RS485 恢复对账 #93。组合 Host 178/178、工程 Python 65/65、Actions 35/35。三项均通过独立技术复审，团队非作者审阅仍待完成。核验时 `develop` 为 `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71`，`main` 为 `93ec76f6d7b449d34475d98623d6636725d0ed80`。 [组合 Actions](https://github.com/StKooofw/RM-EC/actions/runs/47307470713)

团队离线交接包 `RM-EC-team-handoff-9a02f7e.zip` 固定 `9a02f7e58bbf2f6f472dbc46f78ef18b1c09107d`。本机空目录复建通过 Host 178/178、双板 ARM 16/16，并比对 16 份 HEX 与基准摘要。团队换手以接手者提交的回执、JUnit 和日志为准。 [交接记录 PR #84](https://github.com/StKooofw/RM-EC/pull/84)

双板外部 UART、CAN 和 MC02 P4 继续按现场批次采证。CAN 新增带类型的 Release 调试 ELF，P4 使用更新后的离线对账工具。MC02 写入准入待记录实测电压、测点和执行器隔离。 [集中验收](HARDWARE_ACCEPTANCE.md#can-恢复采证与-p4-对端对账) · [Issue #18](https://github.com/StKooofw/RM-EC/issues/18)

## 2026-12-01 集成状态（延续记录）

该记录的原始基线为 `develop` `8a2677f4cc0e151066ec8ec8ba629683877a9520`，发布分支 `main` 仍为 `93ec76f6d7b449d34475d98623d6636725d0ed80`。

- #55 的已审 head `ebdecac5a5f7a49672772f836700166a1c43c80c` 合入 `ddf41942cf68692e235a1f532a579340e1cea423`。MC02 921600 Robot Release 保留 `-O3`，通过 NDEBUG 装配回归和错误波特率负控。合并 Actions 27/27。
- #56 的已审 head `de970c0f410202f9250162dec180503663243a98` 合入 `3a59d151455eef480512d1583f2ed184ff787362`。CAN 静默过滤对账覆盖末序号和过滤类别缺失，聚合工具不判定 ACK、Bus-Off 或物理错误。合并 Actions 27/27。
- #57 的已审 head `c4eb8ead791c0dbd40bd71b97a668c6d48da1ff8` 合入 `8a2677f4cc0e151066ec8ec8ba629683877a9520`。P4 离线对账核对终态票据、TC 前缀、接收周转和双份原始快照。末尾未确认的发送字节及物理 DE/TC/A/B 时序均不会由软件计数宣称通过。合并 Actions 27/27，Host 150/150、Python 28/28、专项 10/10。

当时 Issue #13–#18 均开放。线侧状态按[集中硬件验收](HARDWARE_ACCEPTANCE.md)单项登记。Board C 与 DM-MC02 的 CAN/UART 物理对端测试 **NOT TESTED**。MC02 专用 P4 RS485 方向、电气周转和对端应答 **NOT TESTED**。BMI088/SPI2 DMA 实板功能 **NOT TESTED**。MC02 Flash 写入 **BLOCKED**。


## 2026-12-01 `5860a01` 核验快照

该批 `develop` 合并快照为 `5860a01ae68a778dd6cffb2ab535bfc17667de88`。#58 将 #55–#57 的合并关系、精确 head、Actions 与硬件边界写入台账。#58 合并后 Host 重跑 150/150、工程 Python 28/28，Actions 27/27。该批的发布分支 `main` 为 `93ec76f6d7b449d34475d98623d6636725d0ed80`。

两板 CAN/UART 物理对端、MC02 专用 P4 RS485 和 BMI088/SPI2 DMA 实板功能仍 **NOT TESTED**。MC02 独立探针读回和 Flash 写入仍 **BLOCKED**。架构与工程工作流继续 #17 的后续迁移评估，RS485 工作流维护 P4 离线核对工具。

## 2026-12-03 L6 命令消费者边界

[PR #75](https://github.com/StKooofw/RM-EC/pull/75) 从 `develop` `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71` 起步。轮式控制与只读观察者使用同一命令新鲜度检查和各自的 Topic 游标。Host 覆盖断流、回绕、旧权限清除及新消息恢复。双板 Robot Debug/Release 已构建。当前为软件候选，准确 SHA、CI 和复审见 PR，实板 **HARDWARE VERIFICATION PENDING**。设计见[命令边界](../../application/chassis/robot-command-boundary.md)。


2026-12-29 · Board-local ADC startup-fault hardware work package completed for PR #293 on both priority boards. Board C and MC02 Debug/Release normal and resource-conflict candidates were written, verified, read back, exercised, and restored. Status is IMPLEMENTED, SOFTWARE VERIFIED, INDEPENDENTLY REVIEWED, INTEGRATED, HARDWARE VERIFIED for the tested board-local state path. Real communication peers, external waveform, load behavior, and independent application handoff remain pending.

## 2026-12-29 较早总控记录（develop `1955f24fdad7a4e8dffd7a613748f9f45b64847a`）

- PR #305 已合入 `develop`，仅关闭已过时的 #252 分支记录。合并后 Actions `52496243902` 为 46/46 成功。
- Issue #18 已关闭。其历史门禁决策和原始备份证据继续保留，不能再作为当前开发阻塞条件。
- MC02 最近一次恢复试次在擦除后首个写入块因 CMSIS-DAP 错帧失败，之后没有完成新的整扇区核验，因此当前 Flash 内容、保护状态和 CPU 状态登记为 **UNKNOWN**。在稳定只读核验前，不执行新的 MC02 写入。
- 更正此前的枚举判断。英文名称筛选漏掉了中文 USB 设备，旧版 OpenOCD 在解析 HID 配置时已退出。按硬件 ID 找到两只 Horco，xPack 确认两板 UID。Board C 正在运行。本次未启动反向 UART 重测。此前板间 Debug 单向恢复和 CAN 互连证据继续有效。
- [MC02 补写现场](HARDWARE_ACCEPTANCE.md#2026-12-29-mc02-免擦除恢复中断)已完成失败后 S0 双读。免擦除恢复在第五块错帧，恢复仍未完成，勿复位。
- 已完成的软件、板载状态路径和离线证据仍按各自条目保留。软件验证、独立审查、集成和实板验证继续分开记录。
