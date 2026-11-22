# RMEC 官方硬件参考资料

2026 年 11 月 22 日（北京时间）从 GitHub 和 Gitee 获取以下完整 Git 克隆。RM-EC 将索引、忽略规则和分析文档作为团队资料。两个独立克隆由本目录 `.gitignore` 排除。2026 年 11 月 22 日 Phase 03 重新检查本地 HEAD、工作树、远程地址和完整历史，两份克隆通过 `git fsck --full --no-dangling`。

| 本地克隆（相对 RM-EC） | 官方 `upstream` | 本地分支 | 分析基线 | 历史 / 工作树 | 许可 |
| --- | --- | --- | --- | --- | --- |
| `reference/board_c/` | `https://github.com/RoboMaster/Development-Board-C-Examples.git` | `master` | `59d12b1adcd321dbf1f9e9166aef5eb95ab657bf` | 8 个提交，完整，干净 | 上游程序 GPL-3.0-or-later，含第三方条款 |
| `reference/dmmc02/` | `https://gitee.com/kit-miao/dm-mc02.git` | `master` | `0ad8a919495c6da38f36b9352ca1118e490ef4c2` | 69 个提交，完整，干净 | 无统一根许可证，含第三方条款，团队已确认复制与分发授权 |

两个上游在获取时各公开一个分支，均无标签。当前树无 submodule gitlink，可达历史未找到 `.gitmodules` 或 `.gitattributes`，`git lfs ls-files --all` 均无条目。历史中最大的普通 Git blob 分别为 13,294,064 字节的 ARM 数学库和 39,113,347 字节的 STEP 模型。

C 板仓库用于交叉核对 MCU、启动和接口配置，MC02 仓库另外包含板级原理图、管脚图和芯片数据手册。硬件依据及适用范围见 [C 板分析](../docs/hardware/board_c_reference_analysis.md)、[MC02 分析](../docs/hardware/dmmc02_reference_analysis.md)、[许可审查](../docs/hardware/reference_licenses.md)与 [平台差异表](../docs/hardware/platform_comparison.md)。例程源代码由各自上游维护。

## 获取和更新

在 RMEC 根目录运行。新成员可按需要获取其中一份，也可以在网络可达时获取两份。

```powershell
git clone --origin upstream https://github.com/RoboMaster/Development-Board-C-Examples.git reference/board_c
git clone --origin upstream https://gitee.com/kit-miao/dm-mc02.git reference/dmmc02
git -C reference/board_c pull --ff-only upstream master
git -C reference/dmmc02 pull --ff-only upstream master
```

复查报告时用 `git -C reference/<目录> show <分析基线>` 查阅固定快照，更新后记录新提交并重新核对受影响的硬件参数。独立克隆让 RMEC 的克隆与主机构建无需额外账号、递归克隆和下载大型模型。Submodule 可以由主仓库固定提交，但会要求成员管理额外仓库权限与初始化命令。本阶段用本文记录基线。

## GitHub 私有镜像

团队确认两套参考工程的复制和分发授权后，于 2026 年 11 月 22 日完成完整镜像。两库均已核验为 Private，默认分支 `master` 与上表的上游提交一致。Phase 03 用只读 API 和 `git ls-remote` 重新确认两个私有镜像及官方上游的 `master`。两个本地克隆将 GitHub 镜像登记为 `origin`，官方远程仍登记为 `upstream`。

| GitHub 镜像 `origin` | 镜像说明 |
| --- | --- |
| [RM-EC-Board-C-Reference](https://github.com/StKooofw/RM-EC-Board-C-Reference) | [`mirror-info/README.md`](https://github.com/StKooofw/RM-EC-Board-C-Reference/blob/mirror-info/README.md) |
| [RM-EC-DMMC02-Reference](https://github.com/StKooofw/RM-EC-DMMC02-Reference) | [`mirror-info/MIRROR_README.md`](https://github.com/StKooofw/RM-EC-DMMC02-Reference/blob/mirror-info/MIRROR_README.md) |

`mirror-info` 只增加镜像说明，保留各自的上游 README、提交及版权声明。后续同步后更新说明中的基线。

后续在各参考克隆执行 `git fetch --prune --tags upstream`，确认镜像目标为 Private 后，用 `git push origin refs/remotes/upstream/master:refs/heads/master` 快进同步；新增上游分支和标签显式逐项核对后推送。若上游改写历史，保留已有远端状态，记录分歧并核对后再处理。
