# RMEC 官方硬件参考资料

2026 年 11 月 22 日（北京时间）从 GitHub 和 Gitee 获取以下完整 Git 克隆。RM-EC 将索引、忽略规则和分析文档作为团队资料。两个独立克隆由本目录 `.gitignore` 排除。2026 年 11 月 22 日 Phase 03 重新检查本地 HEAD、工作树、远程地址和完整历史，两份克隆通过 `git fsck --full --no-dangling`。

| 本地克隆（相对 RM-EC） | 官方 `upstream` | 本地分支 | 分析基线 | 历史 / 工作树 | 许可 |
| --- | --- | --- | --- | --- | --- |
| `reference/board_c/` | `https://github.com/RoboMaster/Development-Board-C-Examples.git` | `master` | `59d12b1adcd321dbf1f9e9166aef5eb95ab657bf` | 8 个提交，完整，干净 | 上游程序 GPL-3.0-or-later，含第三方条款 |
| `reference/dmmc02/` | `https://gitee.com/kit-miao/dm-mc02.git` | `master` | `0ad8a919495c6da38f36b9352ca1118e490ef4c2` | 69 个提交，完整，干净 | 无统一根许可证，含第三方条款，团队已确认复制与分发授权 |

两个上游在获取时各公开一个分支，均无标签。当前树无 submodule gitlink，可达历史未找到 `.gitmodules` 或 `.gitattributes`，`git lfs ls-files --all` 均无条目。历史中最大的普通 Git blob 分别为 13,294,064 字节的 ARM 数学库和 39,113,347 字节的 STEP 模型。

C 板仓库用于交叉核对 MCU、启动和接口配置，MC02 仓库另外包含板级原理图、管脚图和芯片数据手册。硬件依据及适用范围见 [C 板分析](../docs/hardware/board_c_reference_analysis.md)、[MC02 分析](../docs/hardware/dmmc02_reference_analysis.md)、[许可审查](../docs/hardware/reference_licenses.md)与 [平台差异表](../docs/hardware/platform_comparison.md)。例程源代码由各自上游维护。

## 跃鹿 MC02 移植对照

团队参考库 `HNUYueLuRM/basic_framework_MC02`，本次核对的 `master` 提交为 `14ea0f490ba984015f775c39da75887b6cfe446c`。厂商原理图和例程仍用于确认板上接线。跃鹿该版用于核对 H723 上实际选择的时钟、外设和模块组合。[固定源码树](https://github.com/HNUYueLuRM/basic_framework_MC02/tree/14ea0f490ba984015f775c39da75887b6cfe446c)

| 对照项 | 固定版本中的证据 | RM-EC 的采用范围 |
|---|---|---|
| 时钟与 CAN | `Basic_Framework_MC02.ioc` 指定 H723VGT6、24 MHz HSE、480 MHz SYSCLK、120 MHz FDCAN。FDCAN1 RX/TX 为 PD0/PD1，以预分频 3、段 29/10 得到 1 Mbit/s | RM-EC 同样使用 PD0/PD1 和 Classic CAN 1 Mbit/s，当前时钟方案为 24 MHz、预分频 1、段 17/6。时序参数随各自内核时钟成组使用 |
| 板载 BMI088 | SPI2 SCK PB13、MOSI PC1、MISO PC2_C；CS2_ACCEL 为 PC0，CS2_GYRO 为 PC3_C | 与现有 SPI2、双片选绑定交叉核对。DMA 与缓存仍按 RM-EC 目标镜像验证 |
| 遥控、裁判 | `application/cmd/robot_cmd.c:53` 使用 UART5 接遥控，Cube 配置为 PD2 RX、100000、偶校验；`application/chassis/chassis.c:106` 将 USART1 传给裁判/UI，`Core/Src/usart.c:234` 初始化为 921600 | RM-EC 遥控同用 UART5，裁判同用 USART1 RX PA10，现有裁判入口为 115200。现场按接收设备实际设置核验波特率 |
| 达妙电机 | `modules/motor/DMmotor/dmmotor.h` 给出该例程的位置、速度与力矩范围上限 12.5、45、18 | RM-EC 达妙适配要求调用者显式提供设备量程。上游这一组值仅描述所选例程 |

移植库 README 说明 Flash、USB 在该版尚未适配；RM-EC 的 Flash 流程沿用自身经核验的板级记录。以上为源码对照，未执行该移植工程的板测。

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
