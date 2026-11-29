# RM-EC PR 依赖与合并顺序

2026-11-29，北京时间。GitHub API、远端引用及本地提交图已逐项核对。PR #1 已合并。#3、#4、#8 已切到 `develop`，堆叠草稿保留依赖分支。#8 行记录本表发布前的已验证提交，本表发布提交的 CI 见 [PR #8](https://github.com/StKooofw/RM-EC/pull/8)。

| PR | Base 分支与当前 SHA | Head 分支与当前 SHA | 状态与 CI | 依赖和合入顺序 |
| --- | --- | --- | --- | --- |
| [#1](https://github.com/StKooofw/RM-EC/pull/1) | `main` `dec3f19a43d989d71e7ebb23f793b2b6a5302774` | `codex/ra-01-ci` `cefcbe1591c8e105a637ba6cc5e9867c05721812` | 已合并，[main CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46260443299) | 合并提交 `93ec76f6d7b449d34475d98623d6636725d0ed80`。表中 base SHA 为合并前的基线。 |
| [#3](https://github.com/StKooofw/RM-EC/pull/3) | `develop` `93ec76f6d7b449d34475d98623d6636725d0ed80` | `codex/ra-02-flash-offline` `f900229b65a995851b1d40431f4eac456299187c` | 待审，[同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46249671875) | 已解除 #1 依赖，可与 #4、#8 独立审查。 |
| [#4](https://github.com/StKooofw/RM-EC/pull/4) | `develop` `93ec76f6d7b449d34475d98623d6636725d0ed80` | `feature/ra03-uart-review` `d8f7280660deb25b2c680451983eaef3fb3779d8` | 草稿开放，[同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46247239769) | 先审查并纳入 #12 的 Board C 启动时基修复，再完成 UART 整包审查。进入 develop 后承接 #7、#9。 |
| [#5](https://github.com/StKooofw/RM-EC/pull/5) | `codex/ra-04-shared-contract` `bb52238eb13ce37431548afe45b84869cf0d4640` | `codex/ra-04c-can-impl` `7d91ef9732587508ca9e7bb75fc29082472fab1c` | 草稿开放，[同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46247244837) | 基于冻结合同。用于 CAN 实现审查，其 head 已是 #7 的祖先，由 #7 统一纳入集成分支。 |
| [#6](https://github.com/StKooofw/RM-EC/pull/6) | `codex/ra-04-shared-contract` `bb52238eb13ce37431548afe45b84869cf0d4640` | `codex/ra-04d-rs485-impl` `d9f7efca5ff9bb2de4647fc0c7c03d08602dc6b8` | 草稿开放，[同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46247252321) | 基于冻结合同。用于 RS485 实现审查，其 head 已是 #7 的祖先，由 #7 统一纳入集成分支。 |
| [#7](https://github.com/StKooofw/RM-EC/pull/7) | `feature/ra03-uart-review` `d8f7280660deb25b2c680451983eaef3fb3779d8` | `feature/ra04-bus-review` `286bf6b3642c964c2aedc3d9d42a4df305d95515` | 草稿开放，[同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46247256763) | 等待 #4 的目标基线和 #5、#6 的独立审查。已包含两条实现 head，整包只集成一次。 |
| [#8](https://github.com/StKooofw/RM-EC/pull/8) | `develop` `93ec76f6d7b449d34475d98623d6636725d0ed80` | `feature/collaboration-governance` `2003cb6d732d79fce653a58bf7c80900b9c75238` | 待审，[上次同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46263159734) | 与 #3、#4 可独立审查。 |
| [#9](https://github.com/StKooofw/RM-EC/pull/9) | `feature/ra03-uart-review` `d8f7280660deb25b2c680451983eaef3fb3779d8` | `feature/uart-bench-validation` `1b1f92b3ea5b7620049f7c24ddd0ae2aae523cca` | 草稿开放，[同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46262909401) | 等 #4 进入目标分支，复核差集只有 UART 工装及文档后转入同一集成线。 |
| [#10](https://github.com/StKooofw/RM-EC/pull/10) | `codex/ra-04c-can-impl` `7d91ef9732587508ca9e7bb75fc29082472fab1c` | `feature/can-bench-validation` `6074c6b0a597e080c02224b15016222cd653f664` | 草稿开放，[同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46262875271) | 在 #5 分支上审查。等 #7 进入目标分支后，复核差集只有 CAN 工装，再变更目标。 |
| [#11](https://github.com/StKooofw/RM-EC/pull/11) | `codex/ra-04d-rs485-impl` `d9f7efca5ff9bb2de4647fc0c7c03d08602dc6b8` | `feature/rs485-bench-validation` `3a17d996317b0ed66f9d8f4afc39b1d6cbeee222` | 草稿开放，[同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46262790782) | 在 #6 分支上审查。等 #7 进入目标分支后，复核差集只有 RS485 工装，再变更目标。 |
| [#12](https://github.com/StKooofw/RM-EC/pull/12) | `feature/ra03-uart-review` `d8f7280660deb25b2c680451983eaef3fb3779d8` | `feature/board-c-uart-startup-fix` `ec3eb0fddecf99d550c210ebc7e44682d95e3767` | 待审，[同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46261780772) | 启动修复审查完成后纳入 #4。随后核对 #7 与 #9 建议合成树是否包含该修复。 |

堆叠草稿的主题 base tip 是各自 head 的祖先。#3、#4、#8 的 develop merge-base 均为 `cefcbe1`，变更目标后逐项比较的三点 diff 保持一致。#7 的 head 同时包含 #4、#5、#6 的完整 SHA。#9、#10、#11 的 head 均在 #7 之外。优先保留祖先关系的合并策略。若团队选择 squash，变更 PR 基线前用实际目标 SHA 检查三点 diff 和等价补丁，再通过正常增量提交消除重复，避免重写已推送历史。已从验证通过的 main 建立 develop，同 SHA 的 [develop CI](https://github.com/StKooofw/RM-EC/actions/runs/46260590528) 通过。

[PR #1 已发出非作者审阅请求](https://github.com/StKooofw/RM-EC/pull/1#issuecomment-7254007761)，当前仓库仅列出作者账号。RA-01 的修复分支 push CI 为 46173167904，PR 当前 head CI 为 46173440388，均绑定 cefcbe1 并通过。main 当前为 dec3f19，其历史 push CI 46166471010 的 Host 失败。合并后的 main SHA 和 CI 仍待实际合并。

## 独立审查与合并顺序

2026-11-29，按 #12、#4、#3、#19、#8 完成审查。使用独立 Codex 对话 `01a2274b-520e-79b1-bce6-520581b8a52d` 的实际 diff 和复验。以下结论限定所列 head。GitHub 非作者 Review 未提交。

| PR | 独立结论、证据与返工 |
| --- | --- |
| #12 | **APPROVE**，限 `ec3eb0f` 的软件修复。`platform/stm32f407/firmware/rtos/board_c_rtos.c` 保持 Robot 首次派发时 TIM7 可用。`tests/unit/uart_board_c/board_c_rtos_startup_test.c` 的旧代码对照复现 `status=6, TIM7 UIE=0`，普通 RTOS 对照通过。修复后独立 Host 102/102，PR CI 9/9，板端 NOT TESTED。 |
| #4 | **REQUEST CHANGES**。`stm32f407_uart_async.c:232` 可在 `PE\|NE` 且 `RXNE=0` 时进入 `FAULTED` 并关闭 IRQ。`application/chassis/robot_task.c:34` 只在入口启动 RX，故障解除后正式消费者仍离线。待 #12 纳入后由 UART 工作流补显式恢复、失效输出与新代正反向用例。独立 Host 100/100 和 PR CI 9/9 未覆盖任务运行期自动恢复。 |
| #3 | **APPROVE**，限 `f900229` 的两份离线文档。`docs/development/ra02-flash-offline-review.md` 的八份转储与四处异常字节经独立复算一致，安全附录保持独立探针、只读和恢复边界。PR CI 9/9。现场准入 BLOCKED，写入 BLOCKED。 |
| [#19](https://github.com/StKooofw/RM-EC/pull/19) | **REQUEST CHANGES**。基线 `develop`，`feature/system-core-boundary-design` 的审查 head `5b8929574fc87e92607399c90ae00f70ee2ad5e7` 只新增设计文档。[CI 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46262949464) 通过。`docs/architecture/system-core-boundary-design.md:75` 需检查两板 runtime 的具名 L6 未定义符号，并用本地声明直接引用 CAN/Robot 的负向样例证明门禁。已退架构与工程工作流。 |
| #8 | **REQUEST CHANGES** 针对 `2003cb6d`。`project-status.md:48` 和 `pr-dependencies.md` 仍把历史主线或旧 PR head 当成当前值。已由总控在原分支更正，后续以最新提交复审。原 head CI 9/9。 |

#12 经非作者 Review 后先进入 #4 主题分支，验证该分支实际 merge SHA 的 push CI。#4 修复并复审后进入 `develop`。#3 的离线报告与更正和复审完成的 #8 可独立进入 `develop`。#19 完成设计复审后才进入后续实施决策。#7 等 #4 和 #5 的修复进入合成树，核对 #5/#6 只集成一次。#9 等修订 DBUS 对账判据并跟随 #4，#10/#11 等 #7，#11 另需修复半帧静默后污染下一帧的工装缺陷。每次合并验证目标分支实际 SHA 的 CI，再重新核对剩余 PR 的差集。实板 Issue 保持开放。

### 实板窗口前置条件

- Board C 先排 UART。确认真实 DBUS、裁判输入、隔离、线束和采样，再验证接收、丢包、峰值、溢出和恢复。CAN 在 UART 释放窗口后执行，确认独立对端、端接、执行器隔离及 ACK 和 bus-off 观测设备。两项候选均先锁定实际固件 SHA 与扇区恢复基线。保全 Board C Sector 1 全量原始字节。
- MC02 先完成 Issue #18 的独立有线探针、线束、MCU 身份、供电、两次整扇区只读和恢复证据。Flash 写入保持 BLOCKED。后续按 UART 921600、CAN 线侧、RS485 P4 分窗，分别核对真实对端、差分波形或时序采集。三条线侧验收均为 NOT TESTED。

## 历史组合回归与证据

将 #3、#9、#10 和 #11 的先前提交 `05fc801` 合成到 #7，得到树 `ebd2d577abfaf1b55f7c158172f102fa8d5fee14`，文件无合并冲突，`git diff --cached --check` 通过。总控复验 Host 108/108、ARM 7/7。ARM 覆盖两板 Robot Debug、MC02 Robot 921600、双板 CAN 实例台架、MC02 P4 异步 RX-only 和 Echo。此组合仅用于审查验证，候选均待相应线侧验收。

仓库外已保全 7,150 份现有原始证据、卷影恢复文件及回归产物，并逐文件复读校验 SHA-256。RA-03f、RA-04a、RA-04b 的原工作树忽略目录未在卷影中找到，保留对应 Actions 日志和可审查提交。RA-02 跨探针归档、近期 Flash 转储和恢复载荷留有校验副本。MC02 新镜像写入门禁为 **BLOCKED**。
