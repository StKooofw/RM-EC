# RM-EC PR 依赖与合并顺序

## 2027-01-02 双板输入与外置应用

合并目标均为 `develop`。按合并顺序，#387 之后先进入 #389，再合入已复核的 #388。#390–#394 均晚于开发候选 `b8c759d`。下列 Actions 依次为分支、PR 与合并提交，均为 46/46。独立技术复核与 GitHub 正式 Review 分列，本表所列合入项的后者均为 0。现场结论见[板间验收](HARDWARE_ACCEPTANCE.md#2027-01-02-mc02-高速-uart-板间实测)。

| PR 和分支 | 已复核 head → 实际合并提交 | 集成内容与验证 |
|---|---|---|
| [#388](https://github.com/StKooofw/RM-EC/pull/388) · `bugfix/mc02-robot-uart-debug-budget` | `ea2258340ae42c5aca2695b23aba901ecc183d82` → `b8c759d106d4c0cdfeece33cc92bc0d42cbe191d` | 在 #389 的公共反馈监督之上集成 MC02 Robot 调度与接收路径修复。[分支](https://github.com/StKooofw/RM-EC/actions/runs/53201412177) · [PR](https://github.com/StKooofw/RM-EC/actions/runs/53201417966) · [合并](https://github.com/StKooofw/RM-EC/actions/runs/53208722572) |
| [#390](https://github.com/StKooofw/RM-EC/pull/390) · `fix/l6-rs485-rx-poll` | `77a47f8e98ef5ea1be92253834a796e7d69f0763` → `1145e1678b5547f095b167d95849a7315e59fe7a` | 外置应用选择 `rs485` 后可链接 P4 轮询接收。保留异步生命周期用例。Host 专项 15/15。[分支](https://github.com/StKooofw/RM-EC/actions/runs/53215760012) · [PR](https://github.com/StKooofw/RM-EC/actions/runs/53215766650) · [合并](https://github.com/StKooofw/RM-EC/actions/runs/53216599687) |
| [#391](https://github.com/StKooofw/RM-EC/pull/391) · `fix/uart-bounded-referee-burst` | `6aa214a1bb97e44b94e8b4638008bf05e498828c` → `1d8c18e4f00556376fd1aee3813593393c1c9dfe` | 在 #390 上修复晚到 GAP 重复拒收，限定高速批宽，优化 CRC8。合并树与 head 相同。Host 227/227，双板 Robot 两档及 MC02 高速两档 ARM 共 6/6。[分支](https://github.com/StKooofw/RM-EC/actions/runs/53227568956) · [PR](https://github.com/StKooofw/RM-EC/actions/runs/53227647400) · [合并](https://github.com/StKooofw/RM-EC/actions/runs/53228749347) |
| [#392](https://github.com/StKooofw/RM-EC/pull/392) · `feature/public-mecanum-kinematics` | `b9ef74dd283a20da63334ae2ddd9acff771e348d` → `d852198bcf064ebea55c9d2174889d37b0a8be9b` | 基于 #391，共享 L5 逆运动学和 L6 外置输入任务，合并树与 head 一致。Host 228/228，接入示例后专项 5/5，ARM 参考底盘、内环回链、Robot 与树外应用共 14/14。[分支](https://github.com/StKooofw/RM-EC/actions/runs/53232203830) · [PR](https://github.com/StKooofw/RM-EC/actions/runs/53232241160) · [合并](https://github.com/StKooofw/RM-EC/actions/runs/53233117051) |
| [#393](https://github.com/StKooofw/RM-EC/pull/393) · `fix/uart-field-convergence` | `ba25b7b11f79f74dd7fce714893d2e10940e1bc5` → `c00134123639ce0f82fe8bcdd45c62b901b3c8c0` | 基于 #392，缩短异步 UART 取出 DATA 的临界区，保留 384 字节上限及 GAP 顺序。合并树与 head 一致。[分支](https://github.com/StKooofw/RM-EC/actions/runs/53235564377) · [PR](https://github.com/StKooofw/RM-EC/actions/runs/53235569413) · [合并](https://github.com/StKooofw/RM-EC/actions/runs/53236524977) |
| [#394](https://github.com/StKooofw/RM-EC/pull/394) · `feature/board-uart-input-ports` | `59aa6ef81d8a86958309836e77d3d0f3762a5bf9` → `a10bbbe9a5c39d527d26bbfd84e09d2e699975c5` | 基于 #393，双板 BSP 装配异步输入和事件时基。Host 228/228。独立技术审查在合并后补做，核对同树并通过，未满足先审后合顺序。[分支](https://github.com/StKooofw/RM-EC/actions/runs/53240035135) · [PR](https://github.com/StKooofw/RM-EC/actions/runs/53240061416) · [合并](https://github.com/StKooofw/RM-EC/actions/runs/53241721073) |
| [#395](https://github.com/StKooofw/RM-EC/pull/395) · `feature/uart-console-binding` | `69e27869e8683fd607ef09c6789c633f0de361df` → `dbdd673aa9a06de9abc4d0500a71b14afbd646b6` | 基于 #394，外置 UART 发送共用 BSP 轮询实例。独立技术复核在合并前完成，Host 228/228，双板外置收发 8/8。[分支](https://github.com/StKooofw/RM-EC/actions/runs/53250920022) · [PR](https://github.com/StKooofw/RM-EC/actions/runs/53250923465) · [合并](https://github.com/StKooofw/RM-EC/actions/runs/53251700917) |

[#396](https://github.com/StKooofw/RM-EC/pull/396) · `bugfix/task-fault-recovery` 基于 #395。代码 `05218ecc552a2b5d84e1329367870dc4230ad4e2` 已独立复核，[分支](https://github.com/StKooofw/RM-EC/actions/runs/53253913280)与 [PR](https://github.com/StKooofw/RM-EC/actions/runs/53254036832) 各 46/46。验证覆盖任务诊断接口、旧中断队列消费者、外置 UART 应用和 Robot。最终头 `e1a4fedfe0d2c39f12db9ea654cfdb7463bad8f8` 经复审后合入 `97c59bb7cc274e738b26b45bd812c5f91dcae2ba`，两棵源码树相同。[最终分支](https://github.com/StKooofw/RM-EC/actions/runs/53255582108)、[最终 PR](https://github.com/StKooofw/RM-EC/actions/runs/53255586552)、[合并](https://github.com/StKooofw/RM-EC/actions/runs/53256512874) 各 46/46。

[#397](https://github.com/StKooofw/RM-EC/pull/397) · `perf/uart-rx-prefix` 基于 #396。代码 `8519c49daf5966978a077dcfd7c8b590a8af643c` 经独立技术复核，覆盖异步接收所有权、出错时已取出的事件、诊断任务 DBUS 帧年龄。Host 228/228，双板正式应用 6、诊断 6、外置接收 4 个镜像经逐产物核对。[代码分支](https://github.com/StKooofw/RM-EC/actions/runs/53260817840)、[代码 PR](https://github.com/StKooofw/RM-EC/actions/runs/53260823449) 各 46/46。帧错误和溢出实测对应 `a10bbbe`。最终头 `373fa5dd2749e4b70cda0c9995d567d6e6f1232e` 仅追加八份文档，复核了三组故障试验的九份摘要，合入 `e71900fe8978d6921ca469cfe185c9f98cbabb0f` 的树与该头一致。[分支](https://github.com/StKooofw/RM-EC/actions/runs/53265522838)、[PR](https://github.com/StKooofw/RM-EC/actions/runs/53265527347)、[合并](https://github.com/StKooofw/RM-EC/actions/runs/53266403128) 各 46/46。

[#398](https://github.com/StKooofw/RM-EC/pull/398) · `fix/comms-recovery-windows` 基于 #397。代码 `89e344c4c8f88c121a33ceaa46fce78dd144d307` 的 CAN 故障保留、P4 旧前缀过期、UART 外置示例进展期限均经独立技术复审。Host 228/228、LLVM 通过，[分支](https://github.com/StKooofw/RM-EC/actions/runs/53267315090)与 [PR](https://github.com/StKooofw/RM-EC/actions/runs/53267346772) 各 46/46。已核对双板外置收发示例的八个镜像。CAN 双板与 MC02 两套 P4 工装在 `a9256c24887da2debc7284dd9c54ac83d3772a10` 共构建八个镜像，最后一笔代码变更仅涉及 UART 示例、说明及其 Host 用例。真实 Bus-Off、P4 线侧和独立换手另行验收。最终头 `6058bd8c3ea0c10206b1a88adaf6b884438fa662` 相对代码头仅改七份记录，独立复核 42 组正式应用样本。合入 `79935a2a33baaf4315ac330be4d6943ce4ffdeb4`，两棵树相同。[分支](https://github.com/StKooofw/RM-EC/actions/runs/53271557445)、[PR](https://github.com/StKooofw/RM-EC/actions/runs/53271562151)、[合并](https://github.com/StKooofw/RM-EC/actions/runs/53272728840) 各 46/46。

[#399](https://github.com/StKooofw/RM-EC/pull/399) · `feature/portable-starter-ports` 基于 #398。独立技术复核通过的组合头 `f8b53418983a6b4450c8438b0c3c8e725437705d`，[分支](https://github.com/StKooofw/RM-EC/actions/runs/53272925236)与 [PR](https://github.com/StKooofw/RM-EC/actions/runs/53272936895)各 46/46。旧版无 MCU 宏时 SPI 示例不能编译。树外 CAN、PWM 四例在 `cc66fc987ddacbb821d31b8af149f28ac8c5edb2` 构建 16 组。I2C、SPI 两例在 `f9a56ed50a34617e14f756b79426770a4a1a7033` 构建 8 组，Host 228/228，LLVM 通过。逐组核对公开入口、原实例地址及产物。重放到 #398 后，源码与验证树一致。独立换手与新绑定上板另行签收。

2026-12-26，#247 合入 40a7b8c，#249 合入 87eb868，#248 在两者之上合入 0952059。#248 首轮 SDK 下载失败，951f2ea 重跑后 push 和 PR 各 42/42。#250 只修改构建隔离检查与测试，未用于判定 #248 实板结果。

## 2026-12-26 双板静默启动基线

#245 修复 MC02 异步 UART 时基失效，[18fe718 合并验证](https://github.com/StKooofw/RM-EC/actions/runs/51815467635)通过。#246 在该基线上修复 System Core 启动顺序，[fcfa670 合并验证](https://github.com/StKooofw/RM-EC/actions/runs/51817007660)通过。两者均完成独立技术复核。#247 拆分板级 BMI088 契约，#249 在 #247 合入后加强构建产物对账。后续改动不继承 fcfa670 的实板结论。

## 2026-12-10 当前 develop 精确交付

远端 `main`=`93ec76f6d7b449d34475d98623d6636725d0ed80`，`develop`=`ff268f527799ede79ef214f540b9319da2c0d3b6`，合并后 Actions `48552975043` 成功 41/41。当前 develop 精确源码包 `RM-EC-develop-ff268f5.zip` SHA-256 `b2ea487e78667856aa9117818545fe575bd0228683d4f3d620dfc9d775427abe`，H 盘空目录复建 Host 184/184、标准 ARM 10/10、Robot/BMI088 组合 6/6，16 个 HEX 对账通过，零警告。功能 PR #134 当前 head `9af864628aa73cd90e5228d3ff1aeda682e388d8`、base `ff268f527799ede79ef214f540b9319da2c0d3b6`，同 SHA Push/PR Actions `48556479983` / `48556492841` 均 41/41，PR 保持 Draft 和 OPEN。

## 2026-12-10 远端实时状态（develop `4ceeee4`）

远端 `main`=`93ec76f6d7b449d34475d98623d6636725d0ed80`，`develop`=`4ceeee4da261bfd8d25e2fbe2c8da770f5fcefb1`，`develop` 包含 `main`。PR #139 合并后的 develop Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48543158733) 成功。Issue #13–#17 OPEN，Issue #18 CLOSED。当前唯一开放 PR 为 #134。

| PR | 当前状态与 head | 依赖和集成结论 |
|---|---|---|
| [#134 MC02 只读 DAP 调查](https://github.com/StKooofw/RM-EC/pull/134) | OPEN 草稿；base `develop` `4ceeee4da261bfd8d25e2fbe2c8da770f5fcefb1`；head `e0d6d3b5881b29a7876b4e4dae1816945bdfdc9d` | 同一 head 的 Push [48547683239](https://github.com/StKooofw/RM-EC/actions/runs/48547683239) 与 PR [48547692647](https://github.com/StKooofw/RM-EC/actions/runs/48547692647) 均 41/41 成功。Windows HID 接收边界重复报告关联额外 UCX IN 完成，物理发送端 UNKNOWN。重连后只读预检与 10/10 halt/sample/resume 通过，不能据此宣称根因修复。|

## 2026-12-10 实时状态（PR #138 合并后）

远端 `main`=`93ec76f6d7b449d34475d98623d6636725d0ed80`，`develop`=`c2d56111d972ca4684504f4859f93ba795564100`，`develop` 包含 `main`。PR #138 合并后 Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48529056269) 成功。Issue #13–#17 OPEN，Issue #18 CLOSED。当前唯一开放 PR 为 #134。

| PR | 当前状态与 head | 依赖和集成结论 |
|---|---|---|
| [#134 MC02 只读 DAP 调查](https://github.com/StKooofw/RM-EC/pull/134) | OPEN 草稿；base `develop` `d3247c5b8d3628e93592ad660337ae139936704c`；head `a804adb966c803a9f8364d552e124ba5c07a3099`；GitHub merge state `DIRTY` | 同 head Actions [48538276192](https://github.com/StKooofw/RM-EC/actions/runs/48538276192) 为 41/41。调查看到 Windows HID 接收边界重复报告和额外 UCX IN 完成；更换数据线后五次独立会话 50/50 只读样本通过，但先前错帧仍发生，物理来源 UNKNOWN。PR base 落后于当前 develop，集成前须同步与重核差集。|
| #3 RA-02 Flash 离线证据 | CLOSED；head `0bc95f2682d4cd786fb5f2128c573cd05dcf5726` | Horco 单工具决策及 Issue #18 关闭说明已记录；项目正常逐次 Flash 流程继续适用。|
| #5 双板 Classic CAN | CLOSED；head `27b705ab4902544fb8e9d290ac9f90e89edd97c4` | Head 已是 develop 祖先，代码通过 #7 集成。|
| #6 MC02 P4 RS485 | CLOSED；head `d9f7efca5ff9bb2de4647fc0c7c03d08602dc6b8` | Head 已是 develop 祖先，代码通过 #7 集成。|
| #12 Board C 启动修复 | CLOSED；head `ec3eb0fddecf99d550c210ebc7e44682d95e3767` | Patch-id `2e697dcb199973f1efb8c2e58b15d46f68cd1e97` 与已集成提交匹配。|
| #115 starter 系统组合候选 | CLOSED，未合并；head `dbb5efc5d2299df4b50a3fb357dc3bd84542c77b` | 过期候选会回退当前双任务 Topic/Daemon 资料、System Core gate 和源码清单。历史分支和 Actions 保留。|
| #127–#131 文档和状态记录 | CLOSED | 准确 merge SHA 的目标 Actions 均 41/41；当前活动 Issue 不因记录 PR 关闭。|
| #132 Issue #18 关闭与 MC02 Topic/Daemon 试次记录 | CLOSED；head `8ab610fc91b7f5606eb54539f919e8bd56353eb9`，merge `b3c22781064ddb1e34dc15503880fbcde52605e7` | Same-SHA push/PR Actions 各 41/41，merge 后 develop Actions 41/41。|

以上表格绑定 `develop` `c2d56111d972ca4684504f4859f93ba795564100` 与本次实时 GitHub 查询。历史 PR 条目用于追踪既有集成，不改变当前只有 PR #134 开放这一状态。MC02 Topic/Daemon Debug 与 Release 的独立现场试次记录见[硬件验收](HARDWARE_ACCEPTANCE.md#2026-12-10-mc02-topicdaemon-debugrelease-实板试次)。

## 2026-12-10 板端现场状态

Board C Topic/Daemon Debug/Release PASS WITH CONDITIONS，包 r2 SHA-256 `aa2c640494afe525edfb533128d33e7ae007077563d2a5ad84b88973641c9989`。CAN 公共 instance 内部 silent-loopback 16/16 功能 PASS，包 `BOARD-C-CAN-INTERNAL-ba2d995-r1.zip` SHA-256 `355d21d3fd35e1902208e399603863c32c9bb4d739beb26f7ef44064b810be0a`。CAN 候选恢复工具 Verify 成功，恢复后完整读回因 Horco DAP 错误 BLOCKED，现场记录 PARTIAL。Issue #15 物理总线、ACK、对端和恢复仍 NOT TESTED。MC02 Topic/Daemon Debug/Release 已按 S0 单扇区流程完成写入、读回及运行验证，具体证据见硬件验收记录。Issue #18 已关闭。

MC02 Robot Debug 也已在 `979a11d` 完成 S0 写入、Verify、整扇区回读和静默安全启动观察。Robot Release 在 Sector 0 擦除后遇 Horco `cannot read IDR`，写入和 Verify 中断；当前只读会话不能连接，S0 实际内容 UNKNOWN。该 Flash 恢复是当前单项 BLOCKED，其他软件开发、Host/ARM 验证和不依赖该写入的工作继续。完整证据包为 `mc02-robot-field-979a11db-r1.zip`，SHA-256 `73efd8fb4b936a3d5390d6d8fd5a96beebf2ddcc6735231c71436db40cea18ab`，见[硬件验收](HARDWARE_ACCEPTANCE.md#2026-12-10-mc02-robot-debugrelease-启动试次)。

## 2026-12-10 集成核验（PR #127 合并后快照）

远端 `main`=`93ec76f6d7b449d34475d98623d6636725d0ed80`，`develop`=`e528724e870afb0ba7725442c4c767b4dc7c929b`，已确认 `develop` 包含 `main`。PR #127 的 merge commit 为 `e528724e870afb0ba7725442c4c767b4dc7c929b`，合并后 Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48370129812) 成功。Issue #13–#18 均保持 OPEN。

| 开放 PR | 远端 base / head SHA | 状态与准确 head Actions | 依赖和集成判定 |
|---|---|---|---|
| [#3 MC02 Flash 离线证据](https://github.com/StKooofw/RM-EC/pull/3) | `develop` `e528724e870afb0ba7725442c4c767b4dc7c929b` / `codex/ra-02-flash-offline` `965255fd1853d9d69ba136159526e4f98423a31c` | OPEN；push [9/9](https://github.com/StKooofw/RM-EC/actions/runs/46297508931)，PR [9/9](https://github.com/StKooofw/RM-EC/actions/runs/46297514411) | Head 尚未进入 develop。合并前需逐项复核文档中的 Flash 门禁与现行 Issue #18 一致，不能把离线证据当作本次写入准入。 |
| [#5 双板 Classic CAN](https://github.com/StKooofw/RM-EC/pull/5) | `codex/ra-04-shared-contract` `bb52238eb13ce37431548afe45b84869cf0d4640` / `codex/ra-04c-can-impl` `27b705ab4902544fb8e9d290ac9f90e89edd97c4` | OPEN 草稿；push [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46265854411)，PR [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46265858914) | Head 是 develop 的祖先，CAN 实现已通过 #7 集成。不得再次集成该提交。 |
| [#6 MC02 P4 异步 RS485](https://github.com/StKooofw/RM-EC/pull/6) | `codex/ra-04-shared-contract` `bb52238eb13ce37431548afe45b84869cf0d4640` / `codex/ra-04d-rs485-impl` `d9f7efca5ff9bb2de4647fc0c7c03d08602dc6b8` | OPEN 草稿；push [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46246547511)，PR [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46247252321) | Head 是 develop 的祖先，RS485 实现已通过 #7 集成。不得再次集成该提交。 |
| [#12 Board C 启动修复](https://github.com/StKooofw/RM-EC/pull/12) | `feature/ra03-uart-review` `bba661eea44aa6f323978b8acbb22388fee5850a` / `feature/board-c-uart-startup-fix` `ec3eb0fddecf99d550c210ebc7e44682d95e3767` | OPEN；push [9/9](https://github.com/StKooofw/RM-EC/actions/runs/46261749917)，PR [9/9](https://github.com/StKooofw/RM-EC/actions/runs/46261780772) | Full head 未进入 develop。PR #12 的 `board_c_rtos.c` 修改 patch-id `2e697dcb199973f1efb8c2e58b15d46f68cd1e97` 与 develop 中 `bff55f266d667ef0de7186d5ce7bef736db060c8` 相同，修复已随 PR #4 集成。 |
| [#115 双板 starter 系统组合验证](https://github.com/StKooofw/RM-EC/pull/115) | `codex/reviewed-system-reconciliation` `af9a1a8865502213d2166c4a90016b3801db9ad3` / `codex/starter-system-combination` `dbb5efc5d2299df4b50a3fb357dc3bd84542c77b` | OPEN 草稿；push [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48070833837)，PR [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48070849927) | Head 未进入 develop，base 是较早的系统组合分支。将其作为验证证据入口保留，任何集成前都要对最新 develop 重查三点差异、重复提交和新增功能。 |

PR #127 已关闭并合入。Head `38ad2502f52ea05c678c56f7d5a70f892641d30d` 的 push/PR Actions 分别为 41/41，merge SHA `e528724e870afb0ba7725442c4c767b4dc7c929b` 的目标 Actions 为 41/41。r5 包内容哈希核对通过，但现场运行仍 NOT TESTED；PR/CI 不提升硬件验收状态。
## 2026-12-09 集成核验

本次核验基线为 `develop` `2d360dd19fd98d371acb6bc2faec68b0dc9eb592`（[Actions 41/41](https://github.com/StKooofw/RM-EC/actions/runs/48144642588)），发布分支为 `main` `93ec76f6d7b449d34475d98623d6636725d0ed80`。`develop` 包含 `main`。#68 和 #70 分别合入 `a0de94444f8db9d3c351f69d35dc96ab2a13f899` 和 `2d360dd19fd98d371acb6bc2faec68b0dc9eb592`。上轮 #69 → #73 → #74 → #104、BMI088、源码包及底盘隔离依赖均已按序集成。现场验收仍按对应项登记。

| 开放 PR | 当前目标及 head | 核验与处理 |
|---|---|---|
| #3 MC02 历史 Flash 证据 | `develop`，`965255fd1853d9d69ba136159526e4f98423a31c` | 旧有线准入文字与 Issue #18 现行 Horco 规则冲突。历史取证按原记录保留，后续文档更新须按现行门禁。 |
| #5 双板 Classic CAN | `codex/ra-04-shared-contract`，`27b705ab4902544fb8e9d290ac9f90e89edd97c4` | head 是 `develop` 祖先，实现随 #7 集成。 |
| #6 MC02 P4 异步 RS485 | `codex/ra-04-shared-contract`，`d9f7efca5ff9bb2de4647fc0c7c03d08602dc6b8` | head 是 `develop` 祖先，实现随 #7 集成。 |
| #12 Board C 启动 | `feature/ra03-uart-review`，`ec3eb0fddecf99d550c210ebc7e44682d95e3767` | 稳定 patch-id `2e697dcb199973f1efb8c2e58b15d46f68cd1e97` 与 `bff55f266d667ef0de7186d5ce7bef736db060c8` 相同，后者已随 #4 集成。 |
| #115 系统验证分支的双板 starter | `codex/reviewed-system-reconciliation`，`dbb5efc5d2299df4b50a3fb357dc3bd84542c77b` | #114 的受审 head `167be207186da77e8356553711f09246f344faf5` 已在 `develop` 祖先中。#115 保留为候选和证据入口，外置应用和板端调度按 `develop` 候选重新核验。 |

## 2026-12-08 远端核验历史快照

本节为 2026-12-08 核验快照。后面的 12 月 2 日及更早表格保留历史记录，不作为现状。仓库为 `StKooofw/RM-EC`，远端 `develop`=`ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71`，`main`=`93ec76f6d7b449d34475d98623d6636725d0ed80`。`develop` 包含 `main`，两者相差 255 个提交。PR #71 在写入本节前的 head `ef39337c613a30ae8657a37650da8aed27fbb2fb` 的 push 和 PR Actions 均成功。该 PR 本身承载本节及后续路线校正，提交本次改动会推进其 head，故合并前以 GitHub PR 页显示的最新 head 和对应 Actions 为准。

远端有 49 个开放 PR。REST API 对其逐项核对了 head、base、草稿状态、当前 SHA 对应的 Actions 及正式 GitHub review。表中 Actions 指 GitHub 返回的该 SHA 最新 push/PR workflow，不等同独立审查。本次查询返回的正式 Review 无 APPROVED 或 CHANGES_REQUESTED。#77 首次查询失败，重查后确认 0 条。独立技术审查的本地结论另按精确 SHA 记录，不能替代 GitHub 非作者批准。

| 依赖/主题 | 当前开放 PR | 集成判断 |
|---|---|---|
| 应用框架合同与模板 | #113 `cd5b6acaab7774ca9b86f975bfd5dcb8ba535ecf`、#114 `a5e0db041ecfb4db7244ae917b79ba2460c1c756`，均 base `develop`。各自 push/PR Actions 均 success。 | #113 定义框架与业务边界，#114 实施独立双板 starter。可分别审查，集成次序先 #113 再 #114。两者均未合并，实际启动及队员独立换手未验证。 |
| 现场批次与项目状态 | #71，base `develop`。该 PR 承载当前核验快照，head 随本次提交及后续修订同步变化。 | 文档包可独立审查；不依赖应用模板代码。当前记录已限定 #18 范围及只读归档结果。合并前重新核对最新 head、Actions 与正式 review。 |
| 诊断回归 | #112 `fed6943699403e6fcaed9f397ef9d73d6afa0206`，base `develop`。push/PR Actions 均 success。 | 可独立集成，不影响六层接口。 |
| BMI088 链 | #78 → #79 → #80 → #81 → #82/#83；#107/#109 以 `codex/bmi088-confirmed-release` 为 base，#108 以 `codex/wheeled-imu-field-evidence` 为 base。 | 堆叠 PR 不能直接并入 develop。先审查并按祖先顺序收敛基础链，再复核下游三点差异与来源清单。#108 的 push workflow 为 `startup_failure`，PR workflow success，必须分别处理。 |
| CAN 与底盘运行链 | #69 → #73 → #74 → #104；#87/#106 以 CAN 审计分支为基线，#101 → #102。 | 分支头显示真实堆叠关系。先核对祖先、三点 diff 和重复提交，再按依赖顺序集成。CI 通过不代表硬件 CAN ACK/Bus-Off 验收。 |
| 源码包链 | #72 → #84。 | #84 以 `codex/source-package-ec2c37f` 为 base，待 #72 合入后复核清单差异并更新 base。当前有 `bf87d69` 空目录复建证据，但目标 develop 尚未包含该后续系统候选。 |
| 保留/过时 PR | #3、#5、#6、#12。 | #5/#6 的实现已包含在既有 #7 集成祖先中，不得重复合并。#12 等价启动修复已由 #4 集成。#3 原独立探针文字已过时，Issue #18 当前采用 Horco 单工具逐次操作准入，需单独更新其文档差异后再考虑集成。 |

**依赖原则：** 一条 stacked PR 的 base 尚未进入目标时，先处理其父 PR。合并前检查 `merge-base`、三点 diff、祖先关系、文件差异、同 SHA Actions 和独立审查。PR 描述和独立 Codex 报告均不等于 GitHub 正式 review。合并后再检查目标 SHA、Actions 和下游 PR 的差异。

## 2026-12-02 当前远端状态

GitHub `StKooofw/RM-EC` 的 `develop` 为 PR #66 合并提交 `2d6ebf94898d92a7de7d58ff24061ae8c92515dc`，`main` 为 `93ec76f6d7b449d34475d98623d6636725d0ed80`。[#66 合并 Actions 27/27](https://github.com/StKooofw/RM-EC/actions/runs/46735953544) · [#62 和 #63 集成证据](project-status.md#62-与-63-集成记录)

| PR | 当前 base / head | 状态与精确 SHA 证据 | 依赖与集成处理 |
|---|---|---|---|
| [#66 INFRA 故障输出](https://github.com/StKooofw/RM-EC/pull/66) | `develop` / `codex/middleware-consumer-boundary` | 已合并。首轮 **REQUEST CHANGES** 为历史结论，P2 修订 `16e855fefec38c210429ebcd8ea2243e8f15073e` 获独立复审 **APPROVE**。合并 `2d6ebf94898d92a7de7d58ff24061ae8c92515dc`。[合并 Actions 27/27](https://github.com/StKooofw/RM-EC/actions/runs/46735953544) | 双板每周期最多消费两条 ISR 事件，积压清空且静默满 100 ms 后确认恢复，故障行先于恢复行入队。实板 **NOT TESTED**。 |
| [#64 通用 Middleware 与 DJI 兼容服务](https://github.com/StKooofw/RM-EC/pull/64) | `develop` / `codex/middleware-protocol-boundary` | 已合并。Head `78dd2389de64b40a60d72003a4f598e746a79970`，合并 `fd242b6967e8de701afca7e24c35f9e43a7cff68`。[合并 Actions 27/27](https://github.com/StKooofw/RM-EC/actions/runs/46725233521) | 通用服务脱离 DJI 依赖。Robot 显式链接 L4 DJI，旧服务通过兼容目标提供。候选实板 **NOT TESTED**。 |
| [#60 System Core 外设后端依赖门禁](https://github.com/StKooofw/RM-EC/pull/60) | `develop` / `codex/system-core-convergence-20261202` | 已合并。审查 head `ba6648d78dc486f72bcb4dd580eae5bf0dec6987`，merge commit `08f95631f59f723bf907ef20c90ca60fadc518c9`。审查结论 APPROVE，head push/PR Actions 各 27/27，合并后 develop Actions 27/27。 | #17 软件边界收敛的最后直接 BSP 符号检查已集成。实板新验收另列，#18 不受此合并影响。 |
| [#61 路线和台账](https://github.com/StKooofw/RM-EC/pull/61) | `develop` / `codex/release-bundle-20261202` | 已合并。Head `523d6e7cccc883d68e32f93bd973f6e3a249a76d`，合并 `dc4703067b30e30a527b8a4fa23f8556b974f2eb`。Push、PR 和合并 Actions 各 27/27。 | 以 #60 合并提交为基线。合并后独立审查提出三项文档修正。 |
| [#3 MC02 Flash 离线复核](https://github.com/StKooofw/RM-EC/pull/3) | `develop` / `codex/ra-02-flash-offline` | OPEN，head `965255fd1853d9d69ba136159526e4f98423a31c`。Push/PR Actions [9/9](https://github.com/StKooofw/RM-EC/actions/runs/46297508931) / [9/9](https://github.com/StKooofw/RM-EC/actions/runs/46297514411)。 | 对 `dc47030` 的 `git merge-tree` 在 `docs/development/dual-board-validation.md` 报冲突。#18 现场准入和写入继续 BLOCKED。 |
| [#5 Classic CAN 实现](https://github.com/StKooofw/RM-EC/pull/5) | `codex/ra-04-shared-contract` / `codex/ra-04c-can-impl` | OPEN 草稿，head `27b705ab4902544fb8e9d290ac9f90e89edd97c4`。 | 此 head 已包含在合并的 #7 祖先链。不可再次集成。 |
| [#6 MC02 P4 RS485 实现](https://github.com/StKooofw/RM-EC/pull/6) | `codex/ra-04-shared-contract` / `codex/ra-04d-rs485-impl` | OPEN 草稿，head `d9f7efca5ff9bb2de4647fc0c7c03d08602dc6b8`。 | 此 head 已包含在合并的 #7 祖先链。不可再次集成。 |
| [#12 Board C 启动修复](https://github.com/StKooofw/RM-EC/pull/12) | `feature/ra03-uart-review` / `feature/board-c-uart-startup-fix` | OPEN、CONFLICTING，head `ec3eb0fddecf99d550c210ebc7e44682d95e3767`。 | 等价启动修复已随合并 #4 集成。不得再次合并旧分支。 |

PR #60 的软件验收与 `develop` 集成已通过。Issue #17 为 **OPEN**，待 `main` 发布核验。Issue #13、#14、#15、#16、#18 均为 **OPEN**。候选实板 **NOT TESTED**，#18 Flash **BLOCKED**。PR #3、#5、#6、#12 是保留历史的开放 PR。[Issue #17](https://github.com/StKooofw/RM-EC/issues/17)

## 2026-11-29 PR 依赖历史快照

2026-11-29，北京时间。GitHub API、远端引用及本地提交图已逐项核对。PR #1 已合并。#3、#4、#8 已切到 `develop`，堆叠草稿保留依赖分支。#8 行记录本表发布前的已验证提交，本表发布提交的 CI 见 [PR #8](https://github.com/StKooofw/RM-EC/pull/8)。

| PR | Base 分支与 GitHub 记录 SHA | Head 分支与盘点 SHA | 状态与 CI | 依赖和合入顺序 |
| --- | --- | --- | --- | --- |
| [#1](https://github.com/StKooofw/RM-EC/pull/1) | `main` `dec3f19a43d989d71e7ebb23f793b2b6a5302774` | `codex/ra-01-ci` `cefcbe1591c8e105a637ba6cc5e9867c05721812` | 已合并，[main CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46260443299) | 合并提交 `93ec76f6d7b449d34475d98623d6636725d0ed80`。表中 base SHA 为合并前的基线。 |
| [#3](https://github.com/StKooofw/RM-EC/pull/3) | `develop` `93ec76f6d7b449d34475d98623d6636725d0ed80` | `codex/ra-02-flash-offline` `f900229b65a995851b1d40431f4eac456299187c` | 待审，[同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46249671875) | 已解除 #1 依赖，可与 #4、#8 独立审查。 |
| [#4](https://github.com/StKooofw/RM-EC/pull/4) | `develop` `93ec76f6d7b449d34475d98623d6636725d0ed80` | `feature/ra03-uart-review` `57620b1f080e738147f6b70bb592f1bba057ef37` | 草稿开放，[同 SHA CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46274586748) | 已以 `bff55f266d667ef0de7186d5ce7bef736db060c8` 纳入 #12 等价补丁。独立复审 P2 正在处理。进入 develop 后承接 #7、#9。 |
| [#5](https://github.com/StKooofw/RM-EC/pull/5) | `codex/ra-04-shared-contract` `bb52238eb13ce37431548afe45b84869cf0d4640` | `codex/ra-04c-can-impl` `27b705ab4902544fb8e9d290ac9f90e89edd97c4` | 草稿开放，[同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46265858914) | 初版 `7d91ef9` 已在 #7 祖先链，修复增量已通过独立复审，待 #7 归集。 |
| [#6](https://github.com/StKooofw/RM-EC/pull/6) | `codex/ra-04-shared-contract` `bb52238eb13ce37431548afe45b84869cf0d4640` | `codex/ra-04d-rs485-impl` `d9f7efca5ff9bb2de4647fc0c7c03d08602dc6b8` | 草稿开放，[同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46247252321) | 基于冻结合同。用于 RS485 实现审查，其 head 已是 #7 的祖先，由 #7 统一纳入集成分支。 |
| [#7](https://github.com/StKooofw/RM-EC/pull/7) | `feature/ra03-uart-review` `d8f7280660deb25b2c680451983eaef3fb3779d8` | `feature/ra04-bus-review` `286bf6b3642c964c2aedc3d9d42a4df305d95515` | 草稿开放，[同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46247256763) | 包含 #5 初版及 #6 当前 head。待纳入 #5 的 BUSY 修复和 #4 的已审最终基线，整包只集成一次。 |
| [#8](https://github.com/StKooofw/RM-EC/pull/8) | `develop` `93ec76f6d7b449d34475d98623d6636725d0ed80` | `feature/collaboration-governance` `a0c09094f9bd1be6cbd51515c478635962c4fa01` | 上一已审快照，[同 SHA CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46266130651) | 与 #3、#4 可独立审查。 |
| [#9](https://github.com/StKooofw/RM-EC/pull/9) | `feature/ra03-uart-review` `d8f7280660deb25b2c680451983eaef3fb3779d8` | `feature/uart-bench-validation` `7ab98ccfb8f910a960dd2a841793e1c0dd5172f3` | 草稿开放，[同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46265770249) | 等 #4 进入目标分支，复核差集只有 UART 工装及文档后转入同一集成线。 |
| [#10](https://github.com/StKooofw/RM-EC/pull/10) | `codex/ra-04c-can-impl` `7d91ef9732587508ca9e7bb75fc29082472fab1c` | `feature/can-bench-validation` `6074c6b0a597e080c02224b15016222cd653f664` | 草稿开放，[同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46262875271) | 记录的 base SHA 同时为盘点 merge-base。#5 分支 tip 已为 `27b705a`，在 #10 分支推进回归。等 #7 进入目标分支后，复核差集只有 CAN 工装，再变更目标。 |
| [#11](https://github.com/StKooofw/RM-EC/pull/11) | `codex/ra-04d-rs485-impl` `d9f7efca5ff9bb2de4647fc0c7c03d08602dc6b8` | `feature/rs485-bench-validation` `1503cd499a7f395713b252502fc2646ff4e51256` | 草稿开放，[同 SHA CI](https://github.com/StKooofw/RM-EC/actions/runs/46265910177)，半帧修复已通过独立复审 | 在 #6 分支上审查。等 #7 进入目标分支后，复核差集只有 RS485 工装，再变更目标。 |
| [#12](https://github.com/StKooofw/RM-EC/pull/12) | `feature/ra03-uart-review` `d8f7280660deb25b2c680451983eaef3fb3779d8` | `feature/board-c-uart-startup-fix` `ec3eb0fddecf99d550c210ebc7e44682d95e3767` | 独立技术审查通过，[同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46261780772) | 补丁已在 #4，保持 PR 状态单独追踪，避免重复集成。 |
| [#19](https://github.com/StKooofw/RM-EC/pull/19) | `develop` `93ec76f6d7b449d34475d98623d6636725d0ed80` | `feature/system-core-boundary-design` `c270f1501f993cc506847917578720c963364746` | 设计独立复审通过，[同 SHA CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46265772450) | 设计单独审阅。实施待批准的组合基线。 |

盘点时堆叠草稿的 GitHub 记录 base SHA 是各 head 的祖先。当前 base 分支 tip 另用远端引用核对。#3、#4、#8 的 develop merge-base 均为 `cefcbe1`，变更目标后逐项比较的三点 diff 保持一致。#7 的盘点 head `286bf6b` 包含 #4 的历史基线 `d8f7280`、#5 初版 `7d91ef9` 和 #6 盘点提交。#4 的 `57620b1` 及其启动和运行期恢复增量仍在该盘点树之外。#12 的等价补丁随 #4 纳入，#5 修复增量单独核对后归集。#9、#10、#11 的 head 均在 #7 之外。优先保留祖先关系的合并策略。若团队选择 squash，变更 PR 基线前用实际目标 SHA 检查三点 diff 和等价补丁，再通过正常增量提交消除重复，避免重写已推送历史。已从验证通过的 main 建立 develop，同 SHA 的 [develop CI](https://github.com/StKooofw/RM-EC/actions/runs/46260590528) 通过。

PR #1 已合入。`cefcbe1` 为合并提交的第二父提交。本地 `main` 和远端 `main`、`develop` 均已核对为 `93ec76f6d7b449d34475d98623d6636725d0ed80`，两个目标分支的同 SHA CI 均为 9/9。`dec3f19` 的失败 CI 46166471010 属于合并前历史。Issue #13–#18 均开放。[main CI](https://github.com/StKooofw/RM-EC/actions/runs/46260443299) · [develop CI](https://github.com/StKooofw/RM-EC/actions/runs/46260590528)

## 持续推进后的分支对账

上表保留分发时点的快照。下表记录此后已核验的远端变化，实际合并前重新获取两侧 tip 和 merge-base。

| PR | 基线和 head | 归集顺序 |
| --- | --- | --- |
| #4 | `develop` `93ec76f`，head `bba661eea44aa6f323978b8acbb22388fee5850a` | #12 补丁等价于 `bff55f2`。#7/#9 已有功能基线 `a7868be`。最新 #4 只增加已复审的发布清单，后续组合须纳入该增量。 |
| #7 | base `feature/ra03-uart-review` `a7868be`，head `ae03310ffc8369bf7db4ce108de28723956820c9` | #4、#5 `27b705a` 和 #6 `d9f7efc` 均为祖先。三点差集与归集 #4 前的总线增量等价。 |
| #8 | `develop` `93ec76f`，2026-11-30 实时核对 head `d04203c35b5b9a4a6c2a9366d4823d3c156a6a51` | 发布快照记录的历史 head 为 `779d0bdd9479f48497ccabf0727e1276ae2084b6`。[PR CI](https://github.com/StKooofw/RM-EC/actions/runs/46371663519) 和 [push CI](https://github.com/StKooofw/RM-EC/actions/runs/46371655109) 通过。 |
| #9 | base `feature/ra03-uart-review` `a7868be`，head `d339e7dd0f815cc102178a1695e146e688c71e76` | #4 为祖先。三点差集限两份 UART 验收文件。 |
| #10 | base `codex/ra-04c-can-impl` `27b705a`，head `19f32076589565fd333fc5358f829bb500515756` | #5 最终 head 已纳入，重复恢复修订已通过独立复审。#7 进入目标后再复查 CAN 工装三点差集。 |
| #11 | base `codex/ra-04d-rs485-impl` `d9f7efc`，head `004925a4b1bd24b05ae6bc5658e94319c49691ad` | 确认 #7 已包含 #6。#11 只归集工装增量。 |
| #20 | `develop` `93ec76f`，head `6343eb06d625a199714b156ba3b21fc56cef895e` | SPI2 DMA/BMI088 独立于通信分支，已持久化 DMA 专项 CI。 |
| #21 | `develop` `93ec76f`，head `8be1c27e259d68e7a4a091941eb9c2e209256852` | Topic 工装单独审阅，与 #7 合成已验证，保留既定 #19 启动生命周期边界。 |
| #22 | `develop` `93ec76f`，head `db058b12f0dff088d159a416c4132e9ef7562cf6` | Motor Service 多配置回归独立于通信分支，ARM 验证入口已修复并复审。 |
| #23 | `develop` `93ec76f`，head `fec91b1d3014ea606e91897d2bd3fba3d96365ec` | 故障槽与普通 ISR 队列的 Host 正负向回归独立交付。 |
| #24 | `develop` `93ec76f`，head `93c3db077447bd92e72714e7ecbb6003ad4a48ae` | CI 门禁与 #20 分别使用 ARM 和 Host 作业。试合并保留两项检查。 |
| #25 | `develop` `93ec76f`，head `f03ba112a17242c67f2ff611fd6a11d82715e4c9` | H723 I2C V1 组合读回归独立审查；试合并 #7 无冲突。 |
| #26 | `develop` `93ec76f`，head `81c88504062331561715219bad411d4ba9bd5e0d` | H723 ADC12 启动超时复位及重试恢复独立复审通过。 |
| #27 | `develop` `93ec76f`，head `84092225d7d4c6b16bcb4cbd4777f17c049027b8` | Board C TIM5 RGB 三路 PWM，共用计数器时基且独立通道所有权，独立复审通过。波形实测待验。 |
| #28 | `develop` `93ec76f`，head `a6446aa739854b3b5d2a9b5a826a761705865468` | 设计独立复审通过。首个实现叠加此审查版本，Robot 迁移继续依赖获准的组合基线。 |
| #29 | `feature/generic-motor-service-design` `a6446aa`，head `97ca1d0c530d4a4b117b266714e8362e7ee40f96` | [PR CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46296337669) 与 [push CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46296332670) 通过。独立对话复审 **PASS**。GitHub Review 未提交，PR 开放、未合并。实板 **NOT TESTED**。合并顺序跟随 #28，Robot 迁移另需获准组合基线。 |
| #3 | `develop` `93ec76f`，head `965255fd1853d9d69ba136159526e4f98423a31c` | 双板验收指南可离线读取 #18 门禁。文档独立增量已审，写入 BLOCKED。 |
| #19 | `develop` `93ec76f`，2026-11-30 核对的远端 head `ca049b99ab921768bcf4740754805f298cf5d2e1` | 当前 head 的 [PR CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46368287412) 和 [push CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46368281851) 均通过。历史设计审查证据 SHA `d1be4404fb78bcf0d2f7a3717ede08838a7f40dc` 的启动前置证据和恢复合同已通过独立增量复审。后续清单增量也已独立复审。GitHub 未收到正式 Review。PR 开放、未合并。生产接入 **HOLD**。隔离门禁已复现组合缺失，合入前须独立核对实际镜像的登记完整性并确认公共组合基线。RS485 同步 V1 为后续独立实现。 |
| #30 | `develop` `93ec76f`，head `999f2d1bff4d09a170bb272edfb1a975631d29c9` | 源码包 Host 对账独立复审通过。当前基线可单独审阅，归集功能分支时须同时更新相关源码清单。 |

后续清单增量已独立复审。#7 `9cfd013`、#9 `f19994b`、#10 `e3ad6f0`、#11 `6b67bc7`、#19 `ca049b9`、#20 `e991414`、#26 `33e7403`、#28 `5b17e49` 和 #30 `89a6d1f`。以实际远端提交组成的候选只在发布清单发生加法冲突，已在仓库外完成合并预演和复建。归集时按本表原有顺序核验实际基线及同 SHA CI。

## 独立审查与合并顺序

2026-11-29，按 #12、#4、#3、#19、#8 完成审查。使用独立 Codex 对话 `01a2274b-520e-79b1-bce6-520581b8a52d` 的实际 diff 和复验。以下结论限定所列 head。GitHub 非作者 Review 未提交。

| PR | 独立结论、证据与返工 |
| --- | --- |
| #12 | **APPROVE**，限 `ec3eb0f` 的软件修复。`platform/stm32f407/firmware/rtos/board_c_rtos.c` 保持 Robot 首次派发时 TIM7 可用。`tests/unit/uart_board_c/board_c_rtos_startup_test.c` 的旧代码对照复现 `status=6, TIM7 UIE=0`，普通 RTOS 对照通过。修复后独立 Host 102/102，PR CI 9/9，板端 NOT TESTED。 |
| #4 | **REQUEST CHANGES**，限 `57620b1`。既有运行期与启动失败恢复已补。`application/chassis/robot_task.c` 给重试传入 HAL tick，时基冻结期间即使任务运行也停滞。独立审查在 Board C、MC02 默认和 921600 配置均复现。需验证受控调度时钟、间隔与回绕。独立 Host 102/102、同 SHA CI 9/9。 |
| #3 | **APPROVE**，限 `f900229` 的两份离线文档。`docs/development/ra02-flash-offline-review.md` 的八份转储与四处异常字节经独立复算一致，安全附录保持独立探针、只读和恢复边界。PR CI 9/9。现场准入 BLOCKED，写入 BLOCKED。 |
| [#19](https://github.com/StKooofw/RM-EC/pull/19) | **REQUEST CHANGES**。基线 `develop`，`feature/system-core-boundary-design` 的审查 head `5b8929574fc87e92607399c90ae00f70ee2ad5e7` 只新增设计文档。[CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46262949464) 通过。`docs/architecture/system-core-boundary-design.md:75` 需检查两板 runtime 的具名 L6 未定义符号，并用本地声明直接引用 CAN/Robot 的负向样例证明门禁。架构与工程已修订。独立复审 **APPROVE**，限设计 `c270f1501f993cc506847917578720c963364746`，双板具名符号、直接链接负向与通用回调正向判据均已补。[同 SHA CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46265772450) |
| #8 | **APPROVE**，限 `a0c0909` 的台账。旧版本的主线与盘点冲突已消除。持续推进规则的新增差集随本 PR 单独复审。 |

#12 的完整启动补丁已通过 cherry-pick 纳入 #4，验证 #4 当前 head 时覆盖该修复。#4 修复并复审后进入 `develop`。#3 的离线报告与更正和复审完成的 #8 可独立进入 `develop`。#19 完成设计复审后才进入后续实施决策。#7 等 #4 和 #5 的修复进入合成树，核对 #5/#6 只集成一次。#9 的 DBUS 对账判据在 `7ab98cc` 复审通过，继续跟随 #4。#10/#11 等 #7。#11 的半帧静默修订已通过独立复审。每次合并验证目标分支实际 SHA 的 CI，再重新核对剩余 PR 的差集。实板 Issue 保持开放。

### 实板窗口前置条件

- Board C 先排 UART。确认真实 DBUS、裁判输入、隔离、线束和采样，再验证接收、丢包、峰值、溢出和恢复。CAN 在 UART 释放窗口后执行，确认独立对端、端接、执行器隔离及 ACK 和 bus-off 观测设备。两项候选均先锁定实际固件 SHA 与扇区恢复基线。保全 Board C Sector 1 全量原始字节。
- MC02 先完成 Issue #18 的独立有线探针、线束、MCU 身份、供电、两次整扇区只读和恢复证据。Flash 写入保持 BLOCKED。后续按 UART 921600、CAN 线侧、RS485 P4 分窗，分别核对真实对端、差分波形或时序采集。三条线侧验收均为 NOT TESTED。

## 历史组合回归与证据

将 #3、#9、#10 和 #11 的先前提交 `05fc801` 合成到 #7，得到树 `ebd2d577abfaf1b55f7c158172f102fa8d5fee14`，文件无合并冲突，`git diff --cached --check` 通过。总控复验 Host 108/108、ARM 7/7。ARM 覆盖两板 Robot Debug、MC02 Robot 921600、双板 CAN 实例台架、MC02 P4 异步 RX-only 和 Echo。此组合仅用于审查验证，候选均待相应线侧验收。

仓库外已保全 7,150 份现有原始证据、卷影恢复文件及回归产物，并逐文件复读校验 SHA-256。RA-03f、RA-04a、RA-04b 的原工作树忽略目录未在卷影中找到，保留对应 Actions 日志和可审查提交。RA-02 跨探针归档、近期 Flash 转储和恢复载荷留有校验副本。MC02 新镜像写入门禁为 **BLOCKED**。

## 2026-11-30 实时依赖与组合回归增量

最新核验的 PR #4/#7/#9/#10/#11 head 分别为 `bba661eea44aa6f323978b8acbb22388fee5850a`、`9cfd013201d28a54220a46f4e84c3d70b629ae78`、`f19994ba598166250a53e6c0791ccd8955560456`、`1a20ff5da612eec3eb5f00273aacb496674f4e2a`、`2e6e38168f946f524813fd4be95fb237adaae8f7`。当前线上 base 分别是 `develop`、`feature/ra03-uart-review`、`feature/ra03-uart-review`、`codex/ra-04c-can-impl`、`codex/ra-04d-rs485-impl`。PR #5/#6 head 是 #7 祖先，#10/#11 只保留各自工具增量。#12 原修复等价随 #4，重复集成会导致测试替身冲突。

总控只读预演按 #4→#7→#9→#10→#11，均无文件树冲突。离线组合 Host 111/111、10 个 ARM 预设通过、30 个 ELF/MAP/HEX 已校验。完整证据及同 SHA Actions run 引用列在项目状态记录中。本地合成 SHA 没有推送或合并，不改变 PR 开放状态。

## 2026-12-01 System Core implementation review

| PR | Base and head | Independent review and CI | Dependency / merge state |
| --- | --- | --- | --- |
| [#33](https://github.com/StKooofw/RM-EC/pull/33) | `feature/ra04-bus-review` `9cfd013201d28a54220a46f4e84c3d70b629ae78` → `codex/system-core-production-gate-20261130` `6747e2aece033c60f522e1cf48c391f451e96491` | **REQUEST CHANGES**. Push [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46480052676), PR [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46480178907). | At this initial review snapshot, #7 was open. #7 has since merged into develop; the updated PR #33 head and base are recorded below. |

Findings require corrections for same-directory incremental rebuilds, same-build provenance verification of linked archive members, post-link coverage when explicitly building the firmware target, reuse of a build directory across valid profiles, and runtime include-root policy validation. The bounded six-Debug-profile and two-Robot-Release results do not establish the full profile space or complete legacy-diagnostic parity. Hardware remains **NOT TESTED**, and Issue #18 write remains **BLOCKED**.

## 2026-12-01 主线集成盘点

[`CONTRIBUTING.md`](../../CONTRIBUTING.md) 将 `develop` 定义为常规集成目标，`main` 接收已验收发布或紧急修复。停滞发生在开发分支到 `develop` 的归集环节。多个完整工作包留在草稿或堆叠 base 上，上游 #4 未合入，#7、#9 和后续总线工装因此长期排队。`.github/workflows/build.yml` 的 push/PR 工作流提供验证，权限为 `contents: read`，合入由总控按审查结论执行。

下表保留主线盘点开始时的 25 个开放 PR 及完整 head。详见后续合并与审查记录。CI 栏引用该 head 的 PR Actions，Host 与 ARM Debug/Release 是该运行的作业结果。硬件栏限定本批，历史实测见能力矩阵。

| PR | 盘点 base → head | 模块和依赖 | 代码与独立审查 | Host / ARM Debug、Release | 本批实板 | 进入 develop |
| --- | --- | --- | --- | --- | --- | --- |
| [#3 docs(flash): 审阅 MC02 离线复核和独立探针清单](https://github.com/StKooofw/RM-EC/pull/3) | `develop` → `965255fd1853d9d69ba136159526e4f98423a31c` | Flash 安全证据。依赖 无 | 离线审查通过；现场准入另行取证 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/3/checks) | BLOCKED | 文档可独立归集；#18 仍 BLOCKED |
| [#4 feat(uart): 审阅双板异步 UART RX 与 System Core 接入](https://github.com/StKooofw/RM-EC/pull/4) | `develop` → `bba661eea44aa6f323978b8acbb22388fee5850a` | 两板异步 UART、Robot 输入与恢复、启动交接。依赖 #12 等价补丁随包 | 独立 APPROVE，核对故障抑制和 100 ms 重试 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/4/checks) | NOT TESTED | 已合并，见批次记录 |
| [#5 feat(can): 审阅双板 Classic CAN 实例与生命周期](https://github.com/StKooofw/RM-EC/pull/5) | `codex/ra-04-shared-contract` → `27b705ab4902544fb8e9d290ac9f90e89edd97c4` | 两板 Classic CAN 后端。依赖 冻结合同 | 随 #7 审查；查实完整 head 是 #7 祖先 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/5/checks) | NOT TESTED | 已由 #7 纳入，原 PR 开放 |
| [#6 feat(rs485): 审阅 MC02 P4 异步半双工接口](https://github.com/StKooofw/RM-EC/pull/6) | `codex/ra-04-shared-contract` → `d9f7efca5ff9bb2de4647fc0c7c03d08602dc6b8` | MC02 RS485 后端。依赖 冻结合同 | 随 #7 审查；查实完整 head 是 #7 祖先 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/6/checks) | NOT TESTED | 已由 #7 纳入，原 PR 开放 |
| [#7 feat(bus): 审阅 RA-04 冻结合同与 CAN / RS485 集成](https://github.com/StKooofw/RM-EC/pull/7) | `feature/ra03-uart-review` → `9cfd013201d28a54220a46f4e84c3d70b629ae78` | CAN/RS485 合同、后端与集成。依赖 #4、#5、#6 | 独立 APPROVE，远端 head 与目标合并树已核验 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/7/checks) | NOT TESTED | 已合入 develop `af8d0573a7f63b2e821c633c9fcc49482a89c056` |
| [#8 docs(team): 收敛 RM-EC 工作流与远端交付](https://github.com/StKooofw/RM-EC/pull/8) | `develop` → `d04203c35b5b9a4a6c2a9366d4823d3c156a6a51` | 协作治理与台账。依赖 无 | 独立 APPROVE，远端 head 与目标合并树已核验 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/8/checks) | 仅文档/CI | 已合入 develop `bbc3d91ebba5bd0b42679aaa3300230e20aae41c` |
| [#9 test(uart): 复验双板 V1 兼容与 RX 候选布局](https://github.com/StKooofw/RM-EC/pull/9) | `feature/ra03-uart-review` → `f19994ba598166250a53e6c0791ccd8955560456` | UART 工装、V1 对照及验收文档。依赖 #4 | 清单增量有历史复审，当前目标组合另行复审 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/9/checks) | NOT TESTED | 独立 APPROVE，已合并 |
| [#10 test(can): 准备双板 Classic CAN 实例台架验收](https://github.com/StKooofw/RM-EC/pull/10) | `codex/ra-04c-can-impl` → `1a20ff5da612eec3eb5f00273aacb496674f4e2a` | 双板 CAN 台架及收发恢复。依赖 #5 经 #7 | 独立 APPROVE，远端 head 与目标合并树已核验 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/10/checks) | NOT TESTED | 已合入 develop `2613f623a3d2a0881b5d96c4df0350ac9ae6ecbc` |
| [#11 test(rs485): 增加 MC02 P4 异步台架验收入口](https://github.com/StKooofw/RM-EC/pull/11) | `codex/ra-04d-rs485-impl` → `2e6e38168f946f524813fd4be95fb237adaae8f7` | MC02 P4 RS485 台架与验收。依赖 #6 经 #7 | 独立 APPROVE，远端 head 与目标合并树已核验 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/11/checks) | NOT TESTED | 已合入 develop `c08597a8092ea1932c99d622c3ab8788ab76b2b1` |
| [#12 fix(board-c): 修复 Robot 启动时 HAL tick 暂停竞争](https://github.com/StKooofw/RM-EC/pull/12) | `feature/ra03-uart-review` → `ec3eb0fddecf99d550c210ebc7e44682d95e3767` | Board C Robot 启动 TIM7。依赖 #4 早期基线 | 独立 APPROVE，补丁等价已随 #4 进入 develop | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/12/checks) | NOT TESTED | 已有实现，原 PR 不重复合并 |
| [#19 docs(architecture): 设计 System Core 启动与六层依赖边界](https://github.com/StKooofw/RM-EC/pull/19) | `develop` → `ca049b99ab921768bcf4740754805f298cf5d2e1` | System Core 六层启动设计。依赖 无；实施参考 #4/#7 | 设计及清单独立复审通过 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/19/checks) | 仅文档/CI | 设计可独立归集；实施走 #33 |
| [#20 fix(spi): 恢复 MC02 SPI2 DMA 中止后的配置与采样](https://github.com/StKooofw/RM-EC/pull/20) | `develop` → `e991414bc0d0ca88786de025d142ad092cec3b35` | MC02 SPI2 DMA 异常重置及 BMI088 样本。依赖 无 | 生产修复、专项 CI、清单有历史复审；当前组合另核 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/20/checks) | NOT TESTED | 独立 APPROVE，已合并 |
| [#21 test(middleware): 双板共用双订阅者 Topic 诊断](https://github.com/StKooofw/RM-EC/pull/21) | `develop` → `8be1c27e259d68e7a4a091941eb9c2e209256852` | 双板 Middleware Topic 工装。依赖 无；组合时核对 H7 诊断入口 | 历史独立复审覆盖订阅、到期、恢复 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/21/checks) | NOT TESTED | 可单独排队，组合检查入口选择 |
| [#22 test(middleware): 验证 Motor Service 跨配置失联隔离](https://github.com/StKooofw/RM-EC/pull/22) | `develop` → `db058b12f0dff088d159a416c4132e9ef7562cf6` | Motor Service 多配置回归。依赖 无 | 历史独立复审覆盖失联隔离 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/22/checks) | NOT TESTED | 可单独排队，复核当前目标 |
| [#23 test(middleware): 验证 ISR 队列饱和时任务侧故障证据留存](https://github.com/StKooofw/RM-EC/pull/23) | `develop` → `fec91b1d3014ea606e91897d2bd3fba3d96365ec` | Diagnostics 故障证据留存回归。依赖 无 | 历史独立复审覆盖队列饱和正负向 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/23/checks) | NOT TESTED | 可单独排队，复核当前目标 |
| [#24 ci(middleware): 将两板独立 ARM 验证目标纳入门禁](https://github.com/StKooofw/RM-EC/pull/24) | `develop` → `93c3db077447bd92e72714e7ecbb6003ad4a48ae` | Middleware 两板 ARM CI。依赖 无；与 #20、#30 同工作流文件 | 需核对合成流水线仍运行全部专项 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/24/checks) | 仅文档/CI | 组合工作流验证后归集 |
| [#25 test(i2c): 验证 MC02 I2C1 组合读超时及显式恢复](https://github.com/StKooofw/RM-EC/pull/25) | `develop` → `f03ba112a17242c67f2ff611fd6a11d82715e4c9` | MC02 I2C1 组合读及 I2C2 隔离回归。依赖 无 | 独立 APPROVE，核对两项用例确实运行 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/25/checks) | NOT TESTED | 已合并，见批次记录 |
| [#26 fix(adc): 修复 MC02 ADC 启动超时后的门控泄漏](https://github.com/StKooofw/RM-EC/pull/26) | `develop` → `33e74032631f6d87fdb77a131ca3c2e472d9b160` | MC02 ADC12 启动失败资源恢复。依赖 无 | 独立 APPROVE，远端 head 与目标合并树已核验 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/26/checks) | NOT TESTED | 已合入 develop `6f2c151ae718802095268b0be07afec02ecfd6fc` |
| [#27 feat(pwm): 接入 Board C TIM5 三路 RGB](https://github.com/StKooofw/RM-EC/pull/27) | `develop` → `84092225d7d4c6b16bcb4cbd4777f17c049027b8` | Board C TIM5 RGB 三路 PWM。依赖 无 | 独立 APPROVE，核对时基所有权、V1 和实测边界 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/27/checks) | NOT TESTED | 已合并，见批次记录 |
| [#28 docs(architecture): 审查通用 Motor Service 与设备协议边界](https://github.com/StKooofw/RM-EC/pull/28) | `develop` → `5b17e4954b57a592394686fc8d2f1a50f2c47346` | 通用 Motor Supervision 设计。依赖 无 | 合同和清单有独立复审 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/28/checks) | 仅文档/CI | 设计归集后复核 #29 |
| [#29 feat(middleware): 实现独立 Motor Supervision 首包](https://github.com/StKooofw/RM-EC/pull/29) | `feature/generic-motor-service-design` → `97ca1d0c530d4a4b117b266714e8362e7ee40f96` | 独立 Motor Supervision 和协议隔离测试。依赖 #28 | 最新监督夹具增量有独立复审，未迁移 Robot | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/29/checks) | NOT TESTED | 等 #28，并核对共享 CMake/发布清单 |
| [#30 ci(release): 从源码包复建并运行 Host 测试](https://github.com/StKooofw/RM-EC/pull/30) | `develop` → `89a6d1f7385f6d4131a779381076e9fd2fcfebd4` | 源码包 Host 与 checkout 测试清单对账。依赖 无；与 #20、#24 同工作流文件 | 历史独立复审通过；集成需保存全部专项 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/30/checks) | 仅文档/CI | 组合工作流验证后归集 |
| [#31 docs(team): reconcile governance and supervision review status](https://github.com/StKooofw/RM-EC/pull/31) | `feature/collaboration-governance` → `162ab89250e6e6c31966a963cc5943bf76cf5e94` | PR 台账和验收记录。依赖 #8 | 盘点时为开放状态，后续审查见下文 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/31/checks) | 仅文档/CI | #8 已合并；待复审与 #31 合入 |
| [#32 docs(uart): 补录 11 月 30 日台架准备复核](https://github.com/StKooofw/RM-EC/pull/32) | `feature/uart-bench-validation` → `f1c2a63f840437bb0a21c59ef748fb3df46ffcb8` | UART 现场准备补录。依赖 #9 | 独立 APPROVE，远端 head 与目标合并树已核验 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/32/checks) | 仅文档/CI | 已合入 develop `b62c7d666d0d1aa0d1b5e439ffb3dfd84b5435fa` |
| [#33 feat(system): isolate RTOS runtime by verified profile](https://github.com/StKooofw/RM-EC/pull/33) | `feature/ra04-bus-review` → `6747e2aece033c60f522e1cf48c391f451e96491` | System Core 启动、运行时依赖和构建门禁。依赖 #7，设计参考 #19 | 盘点 head REQUEST CHANGES，架构与工程工作流修订中 | PASS / PASS [检查](https://github.com/StKooofw/RM-EC/pull/33/checks) | NOT TESTED | #7 已合并，待修订 head 和独立复审 |

### 已核验的目标分支批次

| PR | GitHub develop 合并 SHA | 新增内容 | 本地 Host | ARM | 同 SHA Actions |
| --- | --- | --- | --- | --- | --- |
| [#27](https://github.com/StKooofw/RM-EC/pull/27) | `660f2b7109e86f55532991589e6959d0d52dcb2a` | TIM5 三路 RGB 独立通道、共享时基和部分释放 | 90/90 | 6/6 | [9/9](https://github.com/StKooofw/RM-EC/actions/runs/46561671945) |
| [#4](https://github.com/StKooofw/RM-EC/pull/4) | `5fcde1a2458792ccc25e1834d24b95a308238214` | 双板异步 UART RX、Robot 输入故障恢复及 #12 等价启动修复 | 103/103 | 5/5 | [9/9](https://github.com/StKooofw/RM-EC/actions/runs/46561953594) |
| [#25](https://github.com/StKooofw/RM-EC/pull/25) | `34ffb2c1c67189138d4698ad633c761414988dba` | MC02 I2C V1 组合读超时与恢复回归 | 105/105 | 4/4 | [9/9](https://github.com/StKooofw/RM-EC/actions/runs/46562207113) |
| [#7](https://github.com/StKooofw/RM-EC/pull/7) | `af8d0573a7f63b2e821c633c9fcc49482a89c056` | 双板 Classic CAN v2、MC02 异步 RS485、共享合同与 V1 兼容 | 110/110 | 6/6 | [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46562822113) |
| [#20](https://github.com/StKooofw/RM-EC/pull/20) | `b6386d680e035b9098827121c873a87d563a47b7` | MC02 SPI2 DMA 中止恢复、BMI088 样本保护及专项 CI | 110/110 + DMA 1/1 | 5/5 | [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46563126517) |
| [#9](https://github.com/StKooofw/RM-EC/pull/9) | `edb64797afef529c65ed5db61185a53d0e083590` | UART 台架脚本、向量和缓冲区审计及硬件验收记录 | 110/110 | 7/7 | [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46563483985) |

合并保留原 PR head 的祖先关系。#12 的 `ec3eb0f` 已通过等价补丁 `bff55f2` 随 #4 集成。#7 的 #5/#6 是提交图祖先。#7/#9/#10/#11/#32 转到 `develop` 前已校验三点 diff 内容相同，试合并均无冲突。#10/#11/#32 转目标后的合并见下节。#33 的 #7 祖先已进入目标分支，修订后重新核对差集及 CI。UART、CAN、RS485 线侧待测，Issue #18 的 MC02 写入准入 **BLOCKED**。Board C 的 RGB 波形和启停瞬态 **NOT TESTED**。

### CAN、RS485 台架与 UART 记录归集

| PR | GitHub develop 合并 SHA | 集成范围 | 本地 Host | ARM | 同 SHA Actions |
| --- | --- | --- | --- | --- | --- |
| [#10](https://github.com/StKooofw/RM-EC/pull/10) | `2613f623a3d2a0881b5d96c4df0350ac9ae6ecbc` | 两板 CAN 专用工装、总线恢复及首个有效帧对账 | 111/111 | 两板 Robot Debug/Release 和 CAN Debug 6/6 | [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46564347540) |
| [#11](https://github.com/StKooofw/RM-EC/pull/11) | `c08597a8092ea1932c99d622c3ab8788ab76b2b1` | MC02 P4 异步只收和应答工装、半帧超时与现场验收文档 | 114/114 | 两板 Robot Debug/Release 4/4，合并树等同候选的 CAN 与 P4 工装 Debug/Release 8/8 | [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46564567977) |
| [#32](https://github.com/StKooofw/RM-EC/pull/32) | `b62c7d666d0d1aa0d1b5e439ffb3dfd84b5435fa` | UART 现场准备记录 | 114/114 | 两板 Robot Debug/Release 4/4 | [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46564769545) |
| [#26](https://github.com/StKooofw/RM-EC/pull/26) | `6f2c151ae718802095268b0be07afec02ecfd6fc` | MC02 ADC12 启动超时清理和重试回归、源码清单两条路径 | 119/119 | 两板 Robot Debug/Release 4/4 | [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46576787675) |

[#26](https://github.com/StKooofw/RM-EC/pull/26) 将 `develop` 的 `c08597a` 普通合并到原 ADC 分支，唯一冲突位于发布清单。修订 head `bedd441b042c7a489065b4a351a7af08a2452640` 的差集保留原 ADC 实现、回归及两条清单路径，本地 Host 119/119、双板 Robot Debug/Release 4/4。待同 SHA CI 和独立复审。

[#33](https://github.com/StKooofw/RM-EC/pull/33) 初次同步 `develop` 时的合成 head 为 `4204c729e6c0f40ac7b4019a5cc44557cf1928c6`，其冲突在 `application/can_bench/firmware.cmake` 和 `tools/team/release-files.txt`，已在原分支解决。当时的 head 和复核结果见下方 `bbc3d91` 核验快照。

PR #8 新 head `a3885873e0b6f264fb279173d1da80db2c507ba7` 将已核验的 `develop` `6f2c151ae718802095268b0be07afec02ecfd6fc` 纳入祖先，PR 有效差集仍限治理文件和源码清单新增路径。旧冲突仅为双方源码路径新增，合并清单含 458 个唯一存在路径，并保留两侧原有顺序。Host 119/119；源码包 SHA-256 `6d8df8bd9194c802ce75decec6fd357c7ab3d97e2b3630f1e15eabc29f7c6563`，包内清单与检出清单一致，解包复建 Host 119/119，名称逐项相同。两板 BMI088、Robot Debug/Release、RTOS Release ARM 8/8。同 SHA push/PR Actions `46578267798` / `46578269653` 均 10/10，独立复审 APPROVE，随后以 merge commit `bbc3d91ebba5bd0b42679aaa3300230e20aae41c` 纳入 develop。

PR #33 在 `develop` `bbc3d91ebba5bd0b42679aaa3300230e20aae41c` 上的审查快照为 `4852ba89552ad10f03f979628ca925eda5e43659`。PR/push Actions `46580264523` / `46580257852` 均 10/10。组合 Host 121/121、九个配置通过、四个直接 Robot/CAN bench 目标执行 post-link。源码清单含 470 条路径，ZIP 共 471 个文件成员。该 head 独立复审结论为 **REQUEST CHANGES**。


### 2026-12-01 `bbc3d91` 核验快照

- `main` 仍为 `93ec76f6d7b449d34475d98623d6636725d0ed80`，发布策略没有触发。`develop` 为 `bbc3d91ebba5bd0b42679aaa3300230e20aae41c`。其增量已合入 #8 的治理文件。
- #8 head `a3885873e0b6f264fb279173d1da80db2c507ba7` 独立复审 APPROVE，merge commit `bbc3d91ebba5bd0b42679aaa3300230e20aae41c`，同 SHA push/PR Actions `46578267798` / `46578269653` 各 10/10。软件包清单 458 个唯一且存在路径，源码 ZIP SHA-256 `6d8df8bd9194c802ce75decec6fd357c7ab3d97e2b3630f1e15eabc29f7c6563`，解包 Host 119/119，名称与 checkout 一致。两板 BMI088、Robot Debug/Release 和 RTOS Release ARM 8/8。
- #26 已由 `6f2c151ae718802095268b0be07afec02ecfd6fc` 合并，目标 Actions `46576787675` 10/10，Host 119/119，两板 Robot Debug/Release 4/4。线侧 NOT TESTED。
- #33 的历史审查提交 `4852ba89552ad10f03f979628ca925eda5e43659` 以 `develop` 为 base。PR 和 push Actions `46580264523` / `46580257852` 均 10/10。原五项门禁修订、#10 CAN fixture、#26 ADC 和 #8 治理增量组合 Host 121/121，配置九个矩阵均通过，四个 Robot/CAN bench 直接目标链接及 post-link 检查通过，ZIP manifest 有 470 条源码项，归档含 471 个文件成员且验证通过。工作树外证据 `E:/RM-EC-evidence/2026-12-01-target-integration/`。独立复审 **REQUEST CHANGES**。Release 编译选项 `-O3` 和 `-Os` 顺序互换后门禁仍通过，镜像发生变化。执行工作流正在修复。Issue #17 和所有硬件 Issue 保持开放。实板 NOT TESTED，Issue #18 写入 BLOCKED。


### Middleware 与 CI 后续归集

| PR | `develop` 合并 SHA | 纳入范围 | 同 SHA Actions |
| --- | --- | --- | --- |
| [#22](https://github.com/StKooofw/RM-EC/pull/22) | `f434136d38c8cde5dc22f964289b982a6a284214` | Motor Service 跨配置失联隔离回归 | [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46588729589) |
| [#23](https://github.com/StKooofw/RM-EC/pull/23) | `61dc7c5590acc624fb8778772809d21c19b60900` | ISR 队列饱和故障证据留存回归 | [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46588959226) |
| [#24](https://github.com/StKooofw/RM-EC/pull/24) | `d9cdae3d21ec6f35a97b8921431f92b27b42922b` | 双板 Middleware 独立 ARM 链接门禁 | [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46589365716) |
| [#30](https://github.com/StKooofw/RM-EC/pull/30) | `bee13baef257bdebdd9c8dfa69701622d084a2c3` | 源码 ZIP 解包 Host 复建和测试清单对账 | [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46589566140) |
| [#21](https://github.com/StKooofw/RM-EC/pull/21) | `4ddfafe07d3c882a7bc858d47be5eab9a3befd27` | 双板 Topic 诊断工装 | [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46589755475) |

#31 历史审查针对 `ba9a95bdf6a83c95d03425315a0ff388ef61944d`。本次修订恢复盘点时的 #31 head、更新 #33 的独立审查结论，并补录上述合并证据。#33 后续同步须保留 #21 的 H7 Topic 独立启动和创建失败处理。双板新增实板项目 **NOT TESTED**，Issue #18 写入 **BLOCKED**。

### Board C Horco 批次核验

截点为 `develop` `de334f55b7c876bb49aa26f984ffece9d3644b91`，发布分支 `main` 为 `93ec76f6d7b449d34475d98623d6636725d0ed80`。

| PR | 当前核验的依赖和处理 |
| --- | --- |
| [#44](https://github.com/StKooofw/RM-EC/pull/44) | 独立复审 `e41e07096ac8173561a2bfff390fcc4b9487cf53` 通过，合入 develop `97845a44687864395ee0101ae9c9d7f06b13ed2c`。合并 SHA Host 139/139、双板 Robot Debug/Release 4/4，[Actions 12/12](https://github.com/StKooofw/RM-EC/actions/runs/46616889111)。 |
| [#43](https://github.com/StKooofw/RM-EC/pull/43) | 基于 #33，检查实际 Robot 链接对象并沿用 #35 的 RS485 对象检查。独立复审 `f1fd182157eb073444f7a7658d8b3059a8342a1e` 通过，合入 `de334f55b7c876bb49aa26f984ffece9d3644b91`。Host 139/139、双板 Robot Debug/Release 4/4、[目标 Actions 12/12](https://github.com/StKooofw/RM-EC/actions/runs/46618153821)。 |
| [#3](https://github.com/StKooofw/RM-EC/pull/3) | #34 已承接通用验收指南。原分支在该指南与 develop 有冲突，原始附录保留受控。#18 仍 **BLOCKED**。 |
| [#5](https://github.com/StKooofw/RM-EC/pull/5)、[#6](https://github.com/StKooofw/RM-EC/pull/6) | 两个原 head 均经 #7 纳入 develop，原 PR 保持历史跟踪。 |
| [#12](https://github.com/StKooofw/RM-EC/pull/12) | Board C 启动修复的等价补丁 `bff55f2` 随 #4 已集成，原 PR 保持历史跟踪。 |

### 2026-12-01 `66bb628` 集成快照

当前 `develop` `66bb62826a278f6a67619cd0e3c91ff55e0560d3`。#46 的独立审查针对准确头 `037ed1a93534abc5b6b1371c28a330ad1b1ace3d` 为 APPROVE。该检查以 CMake 生成阶段捕获延迟链接声明。PR/push Actions `46622708127`、`46622699789` 均 12/12。合并提交 `cc9409fa491188634084114d06b7484edf357602` 保留 `21abaaf` 和修订 head 祖先关系。合并 Actions `46623600423` 为 12/12，Host 139/139、双板 Robot ARM Debug/Release 4/4。

#47 的准确头 `d2f409c665d202e7fb404775e95f9ba7e50da89c` 经独立审查 APPROVE 后合并为 `66bb62826a278f6a67619cd0e3c91ff55e0560d3`。PR/push Actions `46622709691`、`46622657478` 和目标 Actions `46623860246` 均 12/12。Host 重跑 139/139。源码包复建记录与实际离线证据见[执行日志](../architecture/execution-log.md#develop-源码包复建)。

`main` 未变，发布门禁保持。双板新通信和应用行为仍未完成实板验收。#17 下个执行包检查两板可复用 RTOS 运行时目标，不重做 #43/#46。#13–#18 仍开放。

## 2026-12-01 已核验合并（#55–#57）

`develop` `8a2677f4cc0e151066ec8ec8ba629683877a9520` 当时已包含以下经过独立审查的提交。

| PR | 已审 head | `develop` merge SHA | 合并验证 |
| --- | --- | --- | --- |
| [#55](https://github.com/StKooofw/RM-EC/pull/55) | `ebdecac5a5f7a49672772f836700166a1c43c80c` | `ddf41942cf68692e235a1f532a579340e1cea423` | NDEBUG 默认与 921600 Release 装配正向及变异测试通过，Actions 27/27 |
| [#56](https://github.com/StKooofw/RM-EC/pull/56) | `de970c0f410202f9250162dec180503663243a98` | `3a59d151455eef480512d1583f2ed184ff787362` | 静默 RX 计数和过滤类别审计通过反例，Actions 27/27 |
| [#57](https://github.com/StKooofw/RM-EC/pull/57) | `c4eb8ead791c0dbd40bd71b97a668c6d48da1ff8` | `8a2677f4cc0e151066ec8ec8ba629683877a9520` | P4 原始快照顺序、终态一致性及恢复边界复审通过，Actions 27/27 |

#55–#57 仅提供离线软件或采证核对。对应 CAN 与 RS485 真实对端、物理总线状态、P4 DE/TC/A/B 时序继续按硬件台账验收。Issue #18 Flash BLOCKED。


### 2026-12-01 `5860a01` 台账合并快照

截至 `5860a01ae68a778dd6cffb2ab535bfc17667de88`，#58 文档 PR 已通过独立复审并合入。其 head 为 `3b2b6794a71040c61027432ab350adf77923b33e`，合并树 `5918fff2488f6a3c4356c5cdc423ee76193a7463`。精确 SHA 的 push 和 PR Actions `46681020131`、`46681136982` 均 27/27。合并后 Host 150/150、工程 Python 28/28、P4 专项 10/10。本地检出与远端一致。`main` 保持发布基线 `93ec76f6d7b449d34475d98623d6636725d0ed80`。
