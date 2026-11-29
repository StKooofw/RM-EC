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
| [#8](https://github.com/StKooofw/RM-EC/pull/8) | `develop` `93ec76f6d7b449d34475d98623d6636725d0ed80` | `feature/collaboration-governance` `3899203620825e32d79283d81bbe0233c3be5c87` | 待审，[上次同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46260779285) | 与 #3、#4 可独立审查。 |
| [#9](https://github.com/StKooofw/RM-EC/pull/9) | `feature/ra03-uart-review` `d8f7280660deb25b2c680451983eaef3fb3779d8` | `feature/uart-bench-validation` `ec86618199b07e9b8e5080a63c9cafb7b0f1f82b` | 草稿开放，[同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46248165644) | 等 #4 进入目标分支，复核差集只有 UART 工装及文档后转入同一集成线。 |
| [#10](https://github.com/StKooofw/RM-EC/pull/10) | `codex/ra-04c-can-impl` `7d91ef9732587508ca9e7bb75fc29082472fab1c` | `feature/can-bench-validation` `fa1d5852130178a82e8733147e639d1825d77b49` | 草稿开放，[同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46249466308) | 在 #5 分支上审查。等 #7 进入目标分支后，复核差集只有 CAN 工装，再变更目标。 |
| [#11](https://github.com/StKooofw/RM-EC/pull/11) | `codex/ra-04d-rs485-impl` `d9f7efca5ff9bb2de4647fc0c7c03d08602dc6b8` | `feature/rs485-bench-validation` `1013ea4ffd9a0301886ffd8e1713ecfbf1853fa9` | 草稿开放，[同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46260896372) | 在 #6 分支上审查。等 #7 进入目标分支后，复核差集只有 RS485 工装，再变更目标。 |
| [#12](https://github.com/StKooofw/RM-EC/pull/12) | `feature/ra03-uart-review` `d8f7280660deb25b2c680451983eaef3fb3779d8` | `feature/board-c-uart-startup-fix` `ec3eb0fddecf99d550c210ebc7e44682d95e3767` | 待审，[同 SHA CI 通过](https://github.com/StKooofw/RM-EC/actions/runs/46261780772) | 启动修复审查完成后纳入 #4。随后核对 #7 与 #9 建议合成树是否包含该修复。 |

堆叠草稿的主题 base tip 是各自 head 的祖先。#3、#4、#8 的 develop merge-base 均为 `cefcbe1`，变更目标后逐项比较的三点 diff 保持一致。#7 的 head 同时包含 #4、#5、#6 的完整 SHA。#9、#10、#11 的 head 均在 #7 之外。优先保留祖先关系的合并策略。若团队选择 squash，变更 PR 基线前用实际目标 SHA 检查三点 diff 和等价补丁，再通过正常增量提交消除重复，避免重写已推送历史。已从验证通过的 main 建立 develop，同 SHA 的 [develop CI](https://github.com/StKooofw/RM-EC/actions/runs/46260590528) 通过。

[PR #1 已发出非作者审阅请求](https://github.com/StKooofw/RM-EC/pull/1#issuecomment-7254007761)，当前仓库仅列出作者账号。RA-01 的修复分支 push CI 为 46173167904，PR 当前 head CI 为 46173440388，均绑定 cefcbe1 并通过。main 当前为 dec3f19，其历史 push CI 46166471010 的 Host 失败。合并后的 main SHA 和 CI 仍待实际合并。

## 组合回归与证据

将 #3、#9、#10 和 #11 的先前提交 `05fc801` 合成到 #7，得到树 `ebd2d577abfaf1b55f7c158172f102fa8d5fee14`，文件无合并冲突，`git diff --cached --check` 通过。总控复验 Host 108/108、ARM 7/7。ARM 覆盖两板 Robot Debug、MC02 Robot 921600、双板 CAN 实例台架、MC02 P4 异步 RX-only 和 Echo。此组合仅用于审查验证，候选均待相应线侧验收。

仓库外已保全 7,150 份现有原始证据、卷影恢复文件及回归产物，并逐文件复读校验 SHA-256。RA-03f、RA-04a、RA-04b 的原工作树忽略目录未在卷影中找到，保留对应 Actions 日志和可审查提交。RA-02 跨探针归档、近期 Flash 转储和恢复载荷留有校验副本。MC02 新镜像写入门禁为 **BLOCKED**。
