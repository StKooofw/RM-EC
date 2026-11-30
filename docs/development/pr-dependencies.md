# RM-EC PR 依赖与合并顺序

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
| [#33](https://github.com/StKooofw/RM-EC/pull/33) | `feature/ra04-bus-review` `9cfd013201d28a54220a46f4e84c3d70b629ae78` → `codex/system-core-production-gate-20261130` `6747e2aece033c60f522e1cf48c391f451e96491` | **REQUEST CHANGES**. Push [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46480052676), PR [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46480178907). | Stacked on #7, which remains open. Do not merge before the #7 integration baseline and all findings are accepted. |

Findings require corrections for same-directory incremental rebuilds, same-build provenance verification of linked archive members, post-link coverage when explicitly building the firmware target, reuse of a build directory across valid profiles, and runtime include-root policy validation. The bounded six-Debug-profile and two-Robot-Release results do not establish the full profile space or complete legacy-diagnostic parity. Hardware remains **NOT TESTED**, and Issue #18 write remains **BLOCKED**.

## 2026-12-01 · System Core implementation PR

| PR | Base / Head | Current result and dependency |
| --- | --- | --- |
| [#33](https://github.com/StKooofw/RM-EC/pull/33) | `feature/ra04-bus-review` `9cfd013201d28a54220a46f4e84c3d70b629ae78` → `codex/system-core-production-gate-20261130` `6747e2aece033c60f522e1cf48c391f451e96491` | PR #7 is the integration base and must be accepted before #33 is considered for merge. Push Actions [46480052676](https://github.com/StKooofw/RM-EC/actions/runs/46480052676) and PR Actions [46480178907](https://github.com/StKooofw/RM-EC/actions/runs/46480178907) both pass 9/9. Independent review pending. Scope is a bounded runtime/profile-gate implementation, not completion of all configurations or diagnostic parity. Hardware NOT TESTED; Issue #18 write BLOCKED. |
