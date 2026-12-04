# 集中硬件验收

此处登记当前候选的现场队列。候选以[项目台账](project-status.md)和[PR 依赖表](pr-dependencies.md)的准确 SHA 为准。镜像构建、目标身份、备份和恢复使用[双板验收流程](dual-board-validation.md)。历史板端结果保留在[执行日志](../architecture/execution-log.md)。

| Issue / 工作流 | 当前状态与前置条件 | 执行步骤与判定 |
| --- | --- | --- |
| [#14 UART](https://github.com/StKooofw/RM-EC/issues/14) | **NOT TESTED**。Board C 当前以 Horco 序列号和 STM32F407 身份识别，Windows 设备父节点核验为 COM11，MC02 对应 COM5。接入两板真实 DBUS、裁判对端和采样链路后再验收。MC02 新镜像写入受 #18 门禁约束，保持 **BLOCKED**。 | 锁定下文登记的 UART RX 专用候选。Board C 新路径 Sector 0/1 各两份全量读回及当前候选预期见下文。正式写入前按双板流程核对备份、恢复及目标现场条件。真实输入验收记录发送与接收、持续 RX、溢出、错误及恢复，另按工装判据核对 V1 与 MC02 921600。 |
| [#15 CAN](https://github.com/StKooofw/RM-EC/issues/15) | **NOT TESTED**。两板需隔离总线、端接、真实活动对端和抓帧设备。锁定下文登记的 CAN 实例候选。 | 对端核验帧和 ACK。分别记录发送终态、定序接收、接受和拒绝的过滤帧、FIFO 溢出以及硬件报告的 Bus-Off。恢复后重新验证新帧和 ACK。 |
| [#16 RS485](https://github.com/StKooofw/RM-EC/issues/16) | **NOT TESTED**。MC02 P4 新候选受 #18 约束。确认真实对端、终端、差分采样和 P4 模式。使用下文登记的异步 P4 候选，基线已含 #35 的 V1/异步所有权收敛。 | 先同步采集 DE/RE 与 A/B，测外部末位、线路释放和半双工周转。精确 USART2 内部 TC 到 A/B 释放的延迟需经同步校验的观测链路，保持待验，见 [RS485 工装判据](rs485-p4-bench-validation.md)。用真实对端验证应答、部分发送、中止和超时，恢复后对账一条独立的新应答。 |
| [#18 MC02 Flash 安全准入](https://github.com/StKooofw/RM-EC/issues/18) | 独立路径 **NOT TESTED / BLOCKED**，写入 **BLOCKED**。独立有线探针、实际线束和供电待确认。 | 按双板验收流程核对 MCU 身份、两次完整只读备份、哈希及恢复载荷。RA-02 取证附录由专项负责人受控提供。现场准入与写入门禁分别记录。 [双板验收流程](dual-board-validation.md#身份备份下载与恢复) |
| MC02 SPI2 DMA / BMI088 | **NOT TESTED**，当前新镜像受 #18 约束。锁定 DMA 候选、缓存配置及轮询对照。 | 对比同一传感器轮询与 DMA 的有效样本、超时、缓冲区内容和恢复后样本。负载窗口应记录缓存配置、可复现数据来源及错误计数。 |
| Board C RGB PWM | 独立 Debug/Release 的寄存器与释放状态 **PASS**。实测波形 **HARDWARE VERIFICATION PENDING**，纳入集中示波器批次。 | 使用[RGB 示波器验收卡](#rgb-示波器验收卡)记录频率、占空比、启停和回退。 |

## 2026-12-04 Board C RGB PWM 台架预检

独立 RGB 镜像来自组合源码 `9ab49cad94bf81e38622bb6659bb4402d110a79c`。实测时间为 UTC+08:00。使用已供电、外设与执行器隔离的 Board C，经 Horco COM11、FW 2.1.0、SWD 250 kHz 核对目标 `0x100f6413`、Flash 1024 KiB。该批次无 VTref 实测值。

| 构建 | HEX SHA-256 | ELF SHA-256 | 原始证据 `sha256.csv` 的 SHA-256 |
| --- | --- | --- | --- |
| `f407-rgb-debug` | `3cf4880c1a5046186210f5f844bac8fc87e09ec49fb2bc8d26b0f351d0d12442` | `ab032ea11936e277dbfaf7d90030dfa1d7a6cae359e276a22c519052fcaae701` | `ea46a1b4c7c33f73b47a76bba9d1e5989010345c70de2c63bf13eacaa9676aaf` |
| `f407-rgb-release` | `aa1be7287a7b93c33f83513ea98a8939979a2883dc28268795f16037120d7dfa` | `d0d83d3960681ea63daa3ac895483d79f5ba417e17e116d526f0eba3a3612b97` | `f5dbf8f4aadb6d284590b6ef3c78053a357f0de4e1eb8dc5e66828378aaec8b9` |

两配置活跃快照均显示 TIM5 计数与三路输出使能，`PSC=0`、`ARR=83999`、`CCR1/2/3=8400/16800/25200`，PH10/11/12 为 AF2。按 84 MHz 定时器配置计算得到 1 kHz 与 10%/20%/30%。释放后 TIM5 门控关闭，PH10/11/12 切回 GPIO 输出低，三脚 `IDR`、`ODR` 对应位均低，三路 `board_c_rgb_status` 均为 `RMEC_OK`。GDB 快照验证了寄存器配置和释放状态。三路实际频率、占空比和启停瞬态为 **NOT TESTED**。

两个候选及回退均只擦写 S0。各次 S0–S2 写前双读、候选写后及回退后的整扇区内容均按各自预期逐字节核对。两次回退后的 S0–S2 均匹配各自写前数据。末次复位后 CAN bench Release 静默运行，HAL 和 RTOS 时基各推进 636 ms，CFSR/HFSR 均为零。

两份原始证据副本的目录名均为 `2026-12-04-board-c-rgb-preflight-9ab49ca/`。每个 `f407-rgb-*-register-run/` 中的 `sha256.csv` 索引 75 个文件，复核覆盖两份副本的长度与摘要。候选 ELF/MAP/HEX 位于对应 `f407-rgb-*` 目录。

### RGB 示波器验收卡

1. 先断电，保持外设和执行器隔离。按实物 PCB 修订和板图确认蓝/绿/红控制网络 PH10/PH11/PH12（TIM5 CH1/2/3），在板图与照片上标出可接触的测点和板上 GND。本批只核实了 MCU 网络映射，实物焊盘编号尚未核实。无法确认安全测点时记录 **NOT TESTED**。确认后接高阻 10× 探头与板上 GND，重新上电并记录 VTref、板卡修订和探头配置。
2. 按[双板验收流程](dual-board-validation.md#身份备份下载与恢复)复核 Board C 身份、保护状态、上表的镜像摘要及当日 S0–S2 双读。写前以当日读回锁定回退载荷。候选只擦写 S0，完成 Verify 后逐字节核对候选 S0 与保全的 S1/S2。
3. 每种构建用单次上升沿触发，示波器触发电平可先设为实测 VTref 的约一半。启动后约 100 ms 内输出 PWM。触发前预留至少 5 ms，捕获触发后至少 120 ms，采样率至少 1 MSa/s。运行控制保持不设断点。通道不足时可分别测量蓝、绿、红，每个测点重新复位并保留独立采集。
4. 本台架以中段 10 个完整周期判定频率为 990–1010 Hz，蓝/绿/红占空比分别为 9–11%、19–21%、29–31%。同时保留启停边沿，确认启动前测点处于稳态低电平、输出只出现在一次启动指示窗内，释放后至少 10 ms 无新脉冲。记录首末脉宽与窗口长度，启停观测窗口以仪器实际采样为准。每配置保留原始波形和截图，并登记测点照片、采样设置、实测值、镜像摘要与判定。
5. 完成或中止后按已锁定的 S0 恢复载荷回退，验证 S0–S2 全量匹配当次写前读回，并记录复位后的静默运行及故障寄存器。

## 2026-12-04 Board C CAN 组合候选重复内环回

组合源码 `b3f5771b8559c209b52ff0c5148994fcfae799ad` 的 Board C CAN 台架启用 `RMEC_CAN_INSTANCE_VALIDATION=ON`。Debug HEX SHA-256 `6b41a361ff9a97a6d30ef888b686f7151764ea2f4b4ec01992702870dbf60772`，Release `6cafda9a586ae13eb9f994c3bc96da1546b7039dc046b915e294877e2a532c5e`。两份均与对应 ELF 重导一致，只覆盖 S0/S1。Horco / COM11、250 kHz 确认 STM32F407 身份和保护状态。两次部署分别从双读的完整 S0–S2 准备，原镜像与可信回退归档逐字节一致。

Debug 和 Release 各连续三次执行 command 2。每次均有 16 条 TX 终态与 16 条 RX，耗时 31 ms，错误、失序、额外接收及外部 ACK 计数均为零。每组的控制器运行代次按 `3 → 5 → 7` 推进，命令前后的 BTR 均为 `0x80290002`。写后完整读回比对了候选 S0/S1 及保全的 S2。每次试验结束恢复原镜像，S0–S2 完整读回与写前逐字节一致，复位后 HAL/RTOS 时基推进，CAN 静默，CFSR/HFSR 为零。

当前结论为 Board C 控制器重复静默内环回 **PASS**。接线端收发、物理 ACK、线侧取消与 Bus-Off 恢复仍为 **HARDWARE VERIFICATION PENDING**。本批未采集电压数值。六份原始板端报告、S0–S2 转储和验证日志位于外置批次 `board-c-can-b3f5771`。证据清单 SHA-256 `fb2bcd7598b43eb97090f743e4b693aa08ae649741a8ebe4a5ce3e94e4034bd7`。 [Issue #15](https://github.com/StKooofw/RM-EC/issues/15)

## 2026-12-03 Board C CAN 内环回实测

Issue #15 的 Board C CAN 控制器内环回已在真实 STM32F407 上使用 Horco 序列号 `8147221232`、FW 2.1.0、SWD 250 kHz 完成 Debug 与 Release 候选验证。Windows 设备父节点核验为 COM11。验证时 MCU ID 为 `0x100f6413`，Flash 1024 KiB。另一只 Horco 序列号 `0340448332` 由 Windows 设备父节点核验为 COM5，只读识别为 Cortex-M7、DBGMCU ID `0x10016483`。SWD 目标由探针序列号和 MCU ID 双重确认。现场负责人确认 Board C 已供电且外设和执行器断开，但本轮没有记录 VTref/3.3 V 数值。测试镜像来自源码提交 `151eb6d9b9280b7207611f55700011abea9b2f7e`，验证工具来自 PR #87 head `7ca816e862b37aac756839668f501588e25f6a94`。Debug HEX SHA-256 `4ddbcf4a48268ea4cfcbb3fe8a10d8e0cec72eb3ed5eda0a37316dab335701da`，Release HEX SHA-256 `6a7a8ae86dd3f8c7ed27b65fcfc312dd4bef9f0a5a0476819ade244b67c023e8`。两者均只影响 Sector 0/1，执行器与外设断开。

两种配置的 command 2 内环回各完成 16/16 发送终态和 16/16 接收，`command_status=OK`、`restore_status=OK`、`tx_errors=0`、`tx_failed=0`、`tx_unconfirmed=0`、`tx_cancelled=0`、`tx_fault=0`、`bus_off_detected=false`，之后恢复静默模式。对应完整板端报告二进制 SHA-256 分别为 Debug `1d3feaaf3944efe21b6b46cde5921c3979be8e30a61b4718928ed9a95c1e34ad` 和 Release `075e14f88abb314fd2d4cf6ac1194246d11a0c4b220196158f0c2e4cc190c49a`。

Debug 写入后的两次全扇区读回均与候选 S0/S1 预期逐字节相同，S2 均与既有保全副本相同。随后恢复正式 Robot Release，恢复会话内 S0/S1 整扇区 Verify 通过。另起会话取得一轮完整 S0–S2 原始转储，S0/S1 匹配 Robot Release 预期，S2 匹配保全副本。随后完成静默运行采样。之后为补做 Release CAN 台架，Release 镜像已写入并通过 HEX Verify 与工具返回成功。首轮完整读回匹配，第二轮因 Horco CMSIS-DAP 传输计数与命令不匹配中断。重连复读完整匹配。异常原始日志和短读文件已保留，根因 **UNKNOWN**。随后以独立的非停机 MEM-AP 会话再次逐扇区对账，S0/S1 匹配 Release，S2 匹配保全副本，HAL 和 RTOS 时基各推进 648 ms，CAN1 保持静默，采样时 CFSR/HFSR 均为零。当前运行 CAN bench Release。后续 Flash 写入前复核链路及恢复副本。

Board C 沿用已验证的 Horco 250 kHz 和指定探针序列号。读回遇到传输中断时，保留原始日志和短读文件，退出 OpenOCD，再用新会话复核目标身份并重读完整扇区。完整长度、会话日志和逐字节内容均核对通过后，可继续当次验收。写入会话中断时，先用新的只读会话核对全部涉写扇区，再依据实读结果及已核验的恢复副本处置。遇到反复中断、身份或保护状态变化、内容不匹配时，暂停当次写入环节并定位链路问题。板端功能按对应测试的运行证据判定。Issue #18 继续按独立探针准入执行。

上述是板载控制器内部环回，不验证外部收发器、连接器、电气终端、物理 ACK、真实对端过滤行为或 Bus-Off 恢复。Issue #15 整体仍 **HARDWARE VERIFICATION PENDING**。外部总线测试待 CAN 对端、端接与 ACK 槽采样设备齐备。完整日志、三扇区读回、候选镜像、写入/恢复命令和比较文件保存在外置 `D:/RM-EC-evidence/2026-12-03-dual-board-live-20261203-103454/` 与 `D:/RM-EC-evidence/2026-12-03-can-active-tx-audit/`。现场报告 SHA-256 `6dc9560ebfd6e1dca8f2cd68ecc569c6695a663eb002c27bdc2128f17571b718`，逐扇区比较 SHA-256 `58b18faa6cd997268ccb2dd801500a791341169db5fb9ae5e29d11ad50f8cdd9`，证据清单 SHA-256 `c73ede388a392a37fe27c343fe5d98ebf4bde5b4e9d78347e05ac156a4c7c3e0`。追加核验在 `2026-12-03-dual-board-live-20261203-103454/readonly-closeout-20261203-141725/`，其中 `closeout.md` 校正旧报告的串口推断、CAN Release 写前镜像和读回顺序，`ports.json` 保留 USB 设备父节点，`sha256.csv` 的 SHA-256 为 `8510d4d6a065c6181589cb65146925aa496671f72987a29aef3daefb8a552971`。

双板 Topic 工装见 [PR #21](https://github.com/StKooofw/RM-EC/pull/21)。2026-12-04（UTC+08:00）Board C 使用 `216eed9c6555194a9fb50f4925da9713d35fd75c` 的 `f407-topic-debug` 实测 **PASS**。HEX SHA-256 为 `d3d45d590ac19a60500bc2830adf26dec92bb1e9537f9bb66faab2d307ed080a`。两路订阅者均读到合并通知后的最新值 11，随后报告过期和超时，最终重新收到值 29。HAL 时基的超时与恢复记录分别为 91 ms 和 171 ms，两路错误计数均为零。

Debug 写入及 Verify 覆盖 S0/S1，独立会话整扇区核对了候选内容和保全的 S2。回退到 CAN bench Release 后，S0–S2 与本次写前数据一致，复位后确认静默运行。原始证据保留了 GDB 字符编码告警和完整的两路记录。证据清单 SHA-256 为 `efe0c6b0f0a84375ac0e440c8776f3fb6a96bf8fb06d47d1cf45a36410f07977`。

同一源码的标准 `f407-topic-release` 实测 **PASS**，HEX SHA-256 为 `a668d0bef430108446032f569331275c4ef055ad7d034c4dd8715827594dbdc2`。标准 ELF 重导出 HEX 与烧录文件一致。按 ELF 符号地址采集两路结果及诊断缓冲原始字节，两路均得到值 11、91 ms 超时、171 ms 收到值 29 并恢复，错误数为零。Release 只擦写 S0，写后新会话验证候选 S0 及保全的 S1/S2。回退 CAN bench Release 后，S0–S2 匹配写前数据，复位后确认静默运行，HAL 和 RTOS 时基均推进 644 ms。证据清单 SHA-256 为 `acab976860e8e17ae621b000ceb0d9979097dcf610d2b41d14261485fa1ff6ef`。MC02 Topic **NOT TESTED**，MC02 写入按 #18 保持 **BLOCKED**。

## 2026-12-04 Board C 静默 Robot／BMI088 Release 实板复测

Board C 的 **静默运行及 BMI088 持续采样 PASS**。现场时间 UTC+08:00。候选源码 `216eed9c6555194a9fb50f4925da9713d35fd75c`，Release HEX SHA-256 `03f84c58e56bf6c9615f2455b256bc1804a9aa91392b0ebb27205e50fc9d881e`。通过 Horco COM11、FW 2.1.0 及 250 kHz SWD 连接到目标 `0x100f6413`、1024 KiB。现场确认供电和隔离，未采集电压数值。

写前 S0/S1/S2 各两次完整读回，均匹配事前归档。候选 Verify、三个整扇区逐字节检查和复位均成功。两次 GDB V3 快照绑定同一连接、实读载荷与候选 ELF。11.264 秒内 Robot 任务完成 3,755 个周期，BMI088 新增 536 个有效样本，超预算次数增量为零。记录的最大周期执行时间为 1 ms，预算 2 ms，栈余量 370 words，末次姿态样本龄 12 ms。V3 六项判据通过。Robot 诊断导出没有记录。姿态精度、外部通信及带执行器整车仍待验收。

恢复 CAN bench Release 后，S0/S1/S2 完整读回与当次写前数据逐字节一致。复位后 HAL 和 RTOS 时基分别推进 644 ms 和 643 ms。CAN1 静默，环回位清零，CFSR/HFSR 均为零。原始采证、完整扇区、候选与恢复件保存在 `E:/RM-EC-evidence/board-c-imu-live-20261204-000215/`，第二份副本在 `H:/rm27/outputs/board-c-imu-live-20261204-000215/`。证据清单 SHA-256 为 `c2af65a43b4cb512321f4e70ece06f9169f62d1679d84a3f38a96b4ef4304523`。MC02 新镜像写入按 Issue #18 保持 **BLOCKED**。

## 2026-12-04 Board C 静默 Robot／BMI088 Debug 实板补测

同源码 `216eed9c6555194a9fb50f4925da9713d35fd75c` 的 Debug 静默运行及 BMI088 持续采样 **PASS**。使用 `f407-robot-debug-bmi088`，HEX SHA-256 `9c3cc3c6a4ef2a8847b90f1ad7d824285adff76307df0c1c4fd7e82b6da8c900`。沿用现场确认的供电与外设隔离，通过 Horco COM11、FW 2.1.0 和 250 kHz SWD 核对 STM32F407 身份。S0/S1/S2 各通过写前双读、候选写后单独会话完整读回和回退后完整读回。

V3 两次同连接快照通过六项判据。11.267 秒内完成 3,755 个 Robot 周期，新增 536 个 BMI088 有效样本，新增超预算次数为零，栈余量 368 words，末次姿态龄 12 ms。周期执行时间计数为 0 ms，受时基分辨率限制。CAN bench Release 回退后复位并通过静默运行核验，HAL 和 RTOS 时基均推进 646 ms，故障寄存器读值为零。

原始证据保存在 `E:/RM-EC-evidence/board-c-imu-debug-live-20261204-002053/`，对照副本位于 `H:/rm27/outputs/board-c-imu-debug-live-20261204-002053/`。证据清单 SHA-256 为 `b7eb077e780390250abb08fd442a32d62ff80537cedff33a0f8895cc98312060`。姿态夹具、真实线侧和整车仍待验收。MC02 新镜像按 #18 保持 **BLOCKED**。

## 2026-12-04 Board C BMI088 三姿态响应

使用 `216eed9c6555194a9fb50f4925da9713d35fd75c` 的同一 Board C 静默 Release 镜像。在现场分别确认的水平、竖直、放回水平姿态下采集 V3 快照。末次向上向量依次为 `(0.013621, 0.002123, 0.999905)`、`(-0.035400, 0.999356, 0.005853)` 和 `(0.036165, -0.013070, 0.999260)`，使用芯片坐标。向量夹角分别为水平至竖直 89.57°、竖直至放回水平 90.49°，两次水平相差 1.56°。三个窗口分别新增 536 个有效样本，超预算增量均为零，V3 六项判据均通过。

本轮验证姿态响应。朝上板边和角度计读数未记录，夹具精度与 PCB 安装轴核验仍为 **HARDWARE VERIFICATION PENDING**。已恢复 CAN bench Release，S0–S2 完整读回与当次写前数据一致，复位后确认静默运行。证据清单 SHA-256 为 `6415ee352c97e360aa6aa3d00d01598e4d39a144edc0612cadaf4ba668682bed`。

## 2026-12-04 Board C UART 诊断无输入启动

从 `d80e49ef1baec466a60a90f7fe692ae42dc22f2d` 重建 RX 专用诊断镜像。Board C HEX SHA-256 为 `e7be62759456e287e8251a0388136060aa66c7ce57c58f0c766a2f3ad769532b`。Horco COM11、250 kHz。S0/S1 写入、Verify 和完整读回通过，S2 匹配原始数据。无外部输入时，两次稳定快照相隔 2,215 ms，诊断任务推进 738 轮，DBUS 和裁判端口均为 `RUNNING`、运行代次 1，DATA 字节和 GAP 事件均为零。回退后 S0–S2 匹配当次写前数据，CAN bench Release 静默运行。

UART/CAN 现场包 v2 包含五份诊断镜像、合成回放、完整对账工具和操作步骤。ZIP SHA-256 为 `31e0a881b81d099dc381feb4fa39d8d2154f4341c7fc16959df7131c96c1a8b8`。空目录解包通过五个 CLI 入口检查、UART 12/12 和 CAN 20/20。实板原始证据清单 SHA-256 为 `ee819be004c751de877c06e6a2a6af829d08a8178e5ba08613ca2ba0f2be6c87`。现场只有两块板和 Horco，真实 UART/CAN 线侧仍为 **HARDWARE VERIFICATION PENDING**。MC02 新镜像写入保持 **BLOCKED**。

## 2026-12-01 现场接线

2026-12-01 现场记录：两板各接一只 Horco，Windows 枚举 COM5 与 COM11。该日记录将 COM11 关联 Board C。2026-12-03 新一轮按 USB 序列号重新核验，结果为Windows 设备父节点把序列号 `8147221232` 映射到 COM11、序列号 `0340448332` 映射到 COM5。SWD 分别读到 STM32F407 和 STM32H723 的调试 ID，与现场板卡对应。

Board C 使用指定 USB 探针的 Horco FW 2.1.0、250 kHz 和 MEM-AP，只读确认 STM32F407、Flash 1024 KiB 及保护状态匹配。Sector 0 和 1 各采集两次完整读回，每份 16384 字节，各自与可信归档逐字节一致。新读回共享同一探针和线束。按当前 UART 与 CAN 候选 HEX 生成逐扇区写后与恢复预期，原始日志、读回及比对见外置证据目录 `2026-12-01-target-integration/board-c-horco-readiness/`。本轮未擦写或复位。正式上板测试前仍须现场核实执行器隔离、目标供电和对应台架信号源。

真实 UART 输入、CAN 活动对端和 RS485 对端仍待接入。示波器可用于已有信号源的时序采证。MC02 独立有线探针、线束和供电准入证据待补齐，独立路径只读复核与写入保持 **BLOCKED**。

## 2026-12-01 验收候选

候选源码基线为 `67e0e6be260584c5f05c047dbb40dc14f0712ebd`。原组合树 `64700005ced110951940f0c8290bc1964a66336d` 的构建记录保留为历史证据。

| Issue | 现场候选 | 离线核验 | 实板 |
| --- | --- | --- | --- |
| #14 | Board C RX 诊断、MC02 默认与 921600 RX 诊断 | 3 个 Debug 构建、诊断符号、IRQ 向量、环形缓冲区布局 | **NOT TESTED** |
| #15 | Board C 与 MC02 CAN 实例专用台架 | 2 个 Debug 构建、实例台架报告符号 | **NOT TESTED** |
| #16 | MC02 P4 异步 RX-only 与 Echo | 2 个 Debug 构建、异步驱动入口符号 | **NOT TESTED** |

团队外置证据目录 `2026-12-01-target-integration/wire-acceptance-67e0e6b/` 的 `candidates.csv` 记录了完整源码 SHA、构建参数、ELF/MAP/HEX SHA-256 及镜像扇区。7 份 HEX 均与对应 ELF 独立重导出逐字节一致。Board C 的两个候选涉及 Sector 0 和 1，MC02 的五个候选涉及 Sector 0。现场仍须独立确认 Board C 的既有扇区数据与恢复预期。MC02 的独立读回和写入仍按 #18 保持 **BLOCKED**。

UART RX 另按已核验 `develop` `2b4efaf2d2be4c813e034ded8132b15a63e5063b` 的源码包重建三种候选。现用候选和校验文件见外置证据目录 `2026-12-01-target-integration/uart-rx-2b4efaf/sha256.csv`。Board C 仍涉及 Sector 0/1，MC02 默认速率和 921600 仍只涉及 Sector 0。三个 Debug 镜像的中断向量、缓冲区布局和 ELF 重导出均通过，板端 **NOT TESTED**。

每次运行记录板卡版本、固件完整 SHA、构建参数、探针、接线、对端或仪器、输入参数、通过判据和原始日志或波形。Board C 共用窗口先 UART 后 CAN，切换前核对安全状态和备份。保持 Board C Sector 1 原始全量备份。软件结果按 PR 单独追踪。


## 轮式 Robot 电机监督

监督功能随 `a96b02bfa56fde6a9368afc029ee9c48231c81ab` 合入。两板静默和双组 Debug 候选使用源码 `17d09375497f6995a38dc027e834222628e0d416`。团队外置证据目录 `2026-12-01-target-integration/robot-acceptance-17d0937/` 的 `candidates.csv` 登记了构建选项、产物哈希和涉写扇区。四份 HEX 均与各自 ELF 重导出逐字节一致。两板实物验证 **NOT TESTED**。

Board C 的这两份 Robot 候选涉及 Sector 0、1、2。部署前在两个独立会话中分别取得这三个扇区的完整写前读回，逐扇区比较两份原始数据及 SHA-256。按当前 HEX 和已核对的原始数据分别核对每个扇区的写后预期和恢复预期，保全 Sector 1 既有数据。UART/CAN 工装的 Sector 0/1 记录属于各自的历史候选。MC02 的两份候选涉及 Sector 0，独立读回和写入仍按 #18 保持 **BLOCKED**。

2026-12-01 已补采 Board C Sector 2 两份完整读回，并与受控归档的官方 Board C 二进制偏移 `0x8000` 起的相同范围逐字节比对。Sector 0/1 沿用同日新读回与可信归档对账。两份 Robot 候选的三扇区写后和恢复预期见外置 `2026-12-01-target-integration/board-c-robot-sector2/expectations.json`。仍须按当前选定镜像、现场供电和隔离条件安排实板试验。

| 现场阶段 | 观测与判定 |
| --- | --- |
| 默认静默镜像 | 在确认隔离的总线上由对端提供有效反馈。在整个观测窗口采集线端记录与 `rmec_robot_tasks.slots[0].stats.runs`，确认任务计数持续增长且线上无 Robot 命令。记录 `rmec_robot_can_status` 以核对启动结果。 |
| 故障与恢复 | 在已确认隔离、断开电机的台架，使用明确选配的 CAN 活动候选和受控输入。同步记录反馈、命令、`rmec_robot_arm` 和板端故障槽，观察 50 ms 反馈失效、旧命令退出、所有已配置组完成零帧扫尾，以及重新显式使能。标准轮式配置的 ID 1–4 只检查 `0x200`。双组对照使用 `RMEC_ROBOT_FIXTURE=ON` 的 ID 7/2/5/4 配置，检查 `0x200` 和 `0x1FF`。线侧记录须区分板端提出取消、对端实际收到的帧和协议确认。 |
| 周期和栈 | 在相同负载窗口记录 `rmec_robot_tasks.slots[0].stats` 的 `runs`、`max_execution_ms`、`max_jitter_ms`、`overruns` 和 `stack_free_words`，同时记录 `rmec_robot_deadline_fault`。对齐 3 ms 周期、2 ms 预算及 512 words 栈配置，按实际负载记录最小栈余量。 |

启动和板端证据采集沿用[双板验收流程](dual-board-validation.md)。
