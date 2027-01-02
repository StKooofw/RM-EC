# 双板 UART V1 兼容与 RX 候选复验

2027-01-02 · [正式 Robot 板间实测](HARDWARE_ACCEPTANCE.md#正式-robot-高速输入) 在 #391 上发现高速连续流仍可能耗尽一次 DATA 预算。接收路径继续每次只取一个事件，锁内复制数据、时标和代次，解锁后只更新调用方事件中的非 GAP 固定字段。容量用尽后出现的新 GAP 必须保留，下一次调用先交付 GAP，再交付新代次的数据。不得用累计触限次数推断实际丢字节、超时或失能次数。

2027-01-01 · [双板 Flash 实测](HARDWARE_ACCEPTANCE.md#2027-01-01-双板-uart-诊断收发)已覆盖两板互换发送和接收角色的 115200 诊断示例。启动前缀异常及改正后的对照单独判定。真实 DBUS、裁判对端和独立线侧采集仍待验收。Issue #18 已关闭，以下早期写入限制仅代表当时的状态。

2026-11-29（北京时间）。工作分支 `feature/uart-bench-validation` 最初从 PR #4 的 `d8f7280660deb25b2c680451983eaef3fb3779d8` 派生，复验后已将获总控独立审查通过的 PR #4 head `a7868be15445f6dd005ab31dd7bd6ad750f66db3` 普通合入本主题分支。当前工作包覆盖 UART 诊断构建与验收，关联 [#2 协作整改](https://github.com/StKooofw/RM-EC/issues/2)、[#4 UART 软件审阅](https://github.com/StKooofw/RM-EC/pull/4)和[#14 双板实板验收](https://github.com/StKooofw/RM-EC/issues/14)。

DBUS 每周期最多处理 63 个事件。控制提交前若已有未读 IDLE，且已缓存与排队的数据足以组成 18 字节帧，本周期禁止输出，下一周期继续按原顺序解析。单独的空闲边界或恰好读空不会触发此保护。新增状态字段 `rx_idle_pending` 与 `rx_pending_bytes` 在同一临界区采样，使用方需同步重编。现场需验证停机帧尾跨周期到达、零输出和显式重新使能。

裁判接收每周期最多处理 384 个数据字节。达到上限时，若状态快照中仍有未读数据或快照失败，本周期禁止输出，保留排队字节供下一周期解析。恰好读空不因触及预算而停机。`rx_pending_bytes` 只计软件队列的未读 DATA，不含 IDLE、GAP 和硬件 FIFO。MC02 的 921600 接收端在同一临界区用 `rx_fifo_pending` 表示硬件中仍有数据，即使尚未达到中断阈值。查询不读走字节，后续仍由中断按序入队。其他未启用 FIFO 的配置该位为假。升级时需同步重编使用 `rmec_uart_async_status_t` 的模块。现场验证需保留禁用帧跨越预算边界时的输出和后续重新使能记录。

正式 Robot 的 `rmec_robot_input_stats` 在原有 `drain_limit_hits` 外记录三项累计值。用同一次启动的起止差值判断。只有裁判输入未被拒绝的提交才计入 `drain_limit_checked`。其中队列或硬件 FIFO 仍有数据的提交计入 `drain_pending_hits`，硬件 FIFO 非空的子集计入 `drain_fifo_hits`。同一周期两处都有数据只算一次待处理。已检查次数减去待处理次数才是确认读空的次数。未检查的触限不能算作读空，待处理次数也不表示整机输出从使能切换到失能的次数。

RA-03g 只读取输入，不执行 Robot 控制提交。该镜像不产生上述三项提交证据。采样时使用与烧录镜像配对的 ELF 读取字段，旧镜像沿用原判定，不按新增字段回填。

## V1 兼容构建

轮询 V1 首次初始化前检查外设时钟、复位和 NVIC 使能位。Board C 检查 USART6，MC02 检查 USART1 及其独占的 TIM5 超时计数器。即使时钟关闭，只要对应复位仍有效或 IRQ 仍使能，也返回 `RMEC_ERROR_BUSY`，不解除他方复位或中断。释放资源后由调用方按原约定串行初始化。固件组合仍禁止同口 `uart_console` 与 `uart_async` 同时启用。

使用 ARM GCC 13.3.1，各行从独立构建目录运行 `cmake --preset <preset> -B <目录> -D<选项>=ON`、`cmake --build <目录>` 和 `python tools/debug/firmware_evidence.py inspect <board> <hex>`。

| 固件入口 | Preset | 选项 | ARM 结果与 ELF 观察 |
|---|---|---|---|
| Board C RTOS 传感器控制台 | `f407-rtos-debug` | `RMEC_BOARD_C_SENSOR_DIAGNOSTIC` | PASS。USART6 控制台保留 `board_c_console_write` 和同步 `rmec_uart_write`。`USART6_IRQHandler` 为弱入口。 |
| Board C 裸机 IST8310 控制台 | `f407-debug` | `RMEC_BOARD_C_IST8310_DIAGNOSTIC` | PASS。旧控制台保留 `HAL_UART_Transmit`。`USART6_IRQHandler` 为弱入口。 |
| DM-MC02 裸机同步 V1 | `dmmc02-debug`、`dmmc02-release` | `RMEC_DMMC02_UART_DIAGNOSTIC` | 2/2 PASS。保留 `rmec_uart_read`、`rmec_uart_write` 和诊断命令符号。`USART1_IRQHandler` 为弱入口。 |
| DM-MC02 RTOS 同步 V1 | `dmmc02-rtos-debug`、`dmmc02-rtos-release` | `RMEC_DMMC02_UART_DIAGNOSTIC` | 2/2 PASS。同步符号及 `dmmc02_uart_validation_create_task` 保留。`USART1_IRQHandler` 为弱入口。 |

同一选项分别叠加到正式 Robot preset 时，四组冲突均在 CMake 配置期以退出码 1 正确拒绝。`f407-robot-debug` 对传感器控制台及裸机 IST8310 控制台分别报告 `both own USART6`。`dmmc02-robot-debug` 和 `dmmc02-robot-referee-921600-debug` 对同步 V1 分别报告 `both own USART1`。

Host 使用 MSVC 构建后运行 `ctest --test-dir out/uart-bench-validation/host --output-on-failure`，100/100 PASS，覆盖同步 V1、公共异步生命周期、溢出与恢复及两板 Robot 串口替身。V1 结果覆盖编译、链接和 Host 行为。

## RX 候选的向量与缓冲

运行 `./tests/diagnostics/ra03g/build.ps1 -OutputName uart-bench-rx-checked`。脚本从 ELF 提取 `.isr_vector`，通过固定 CMSIS 的外部 IRQ 编号索引实际向量表，核对表项指向独立的强处理函数且带 Thumb 位。脚本同时核对 RAM 中两个缓冲的链接大小和地址范围，并保留逐镜像布局日志。

| 候选 | 实际向量项 | ELF 中的 RX 缓冲 |
|---|---|---|
| Board C 115200 | USART3 IRQ 39 `0x08001fb5`，USART6 IRQ 71 `0x08001fbd` | DBUS `0x200023b0`，63 槽 / 504 B。裁判 `0x200013b8`，511 槽 / 4088 B。 |
| MC02 115200、921600 | UART5 IRQ 53 `0x0800258d`，USART1 IRQ 37 `0x08002595` | DBUS `0x20001fa8`，63 槽 / 504 B。裁判 `0x20000fb0`，511 槽 / 4088 B。 |

三份候选均通过上述检查，HEX SHA-256 与 [RA-03g 备份和镜像记录](ra03g-uart-hardware.md)逐一一致。链接布局验证不覆盖实测水位、IRQ 时序或吞吐。

## Issue #14 验收矩阵

首批复核记录的 `main` 和 `develop` 为 `93ec76f6d7b449d34475d98623d6636725d0ed80`。当时 PR #12 的 Board C 启动修复 `ec3eb0fddecf99d550c210ebc7e44682d95e3767` 尚未进入 PR #4，PR #9 的软件基线为 `ec86618199b07e9b8e5080a63c9cafb7b0f1f82b`。本节此前的镜像和兼容构建记录属于该历史基线，不能作为更新后部署候选。 [Issue #14](https://github.com/StKooofw/RM-EC/issues/14) · [PR #12](https://github.com/StKooofw/RM-EC/pull/12) · [#12 CI](https://github.com/StKooofw/RM-EC/actions/runs/46261780772)

2026-11-29 总控独立复审确认 PR #4 提交 `a7868be15445f6dd005ab31dd7bd6ad750f66db3` 通过。PR #12 等价补丁位于 PR #4 的 `bff55f266d667ef0de7186d5ce7bef736db060c8`，与原提交 patch-id 一致且只出现一次。将该 #4 head 临时合入 PR #9 后无冲突，预览合并树 `8069bbe817a42b17422b6c029187b2f21eccd094` 与随后集成提交的文件树一致。PR #9 相对 #4 head 的三点差集仍只有本验收文档和 RX 工装构建脚本。

该合并树上 Host CTest **102/102**；F407 与 H723 Robot Debug/Release、H723 921600、两板六种同步 V1 配置共 **11/11** 干净 ARM 构建；三份 RX 诊断候选 **3/3** 构建和 HEX/ELF、向量、缓冲检查通过。四种 USART6/USART1 V1 争用配置均被拒绝。V1 HEX 对照中五项与上一轮软件基线逐字节一致。Board C RTOS 传感器诊断镜像 SHA 从 `b83a279c6af1b99045b67ecfdea89dac0a85b21541d4247fdf10b46ec416288c` 变为 `db5230543f9630d451f595c2436680054c95b826d7c0c839074503ab03a39afd`，对应 PR #12 的 Board C 启动修复。**这些结果均为 Host/ARM 软件验证，不能替代实板验收。**

每组板端试验独立登记板卡型号及修订、MCU 身份、源码提交、preset、ELF 和 HEX SHA-256、接收实例和引脚、线序和电平、供电与共地、执行器隔离、真实对端或回放器型号、仪器时基精度及原始文件 SHA-256。上电无输入时先记录两路启动返回值和任务计数，并确认采样过程中核心持续运行。真实协议验收使用正式 Robot 入口，受控负载和精确字节对账使用 RX 诊断镜像。各镜像的结论对应各自的任务时序和负载。

| 项目 | 对照及验收 | 当前证据 |
|---|---|---|
| Board C 真实输入 | DBUS USART3/PC11 `100000 8E1`、裁判 USART6/PG9 `115200 8N1`。分别接实际接收机与裁判设备，连续采集每路至少 30 s，含可识别的输入变化。核对线端帧和 Robot 输入有效性及时间戳，随后分别断流和恢复。 | **NOT TESTED**。缺真实对端、已核实线束及采样链路。 |
| DM-MC02 真实输入 | DBUS UART5/PD2 `100000 8E2`、裁判 USART1/PA10 以实物支持的 `8N1` 速率接入。使用相同窗口，并记录 PCB 修订对应的 DBUS 反相链路和裁判接头针序。 | **NOT TESTED**。缺真实 DBUS、裁判设备及对应采样证据。 |
| 双板持续 RX 和峰值 | 裁判 `115200 8N1` 使用定序合法回放，按线端活动采样至少 60 s，连续满线理论 11520 B/s，60 s 对应 691200 B。另在双路同时输入下记录线端最大负载、各路最大 `rx_high_water`、`max_poll_interval_ms`、裁判 `drain_limit_hits` 及接收状态。DBUS 回放保留可测 IDLE 边界。 | **PARTIAL**。MC02 [诊断收发](HARDWARE_ACCEPTANCE.md#a10bbbe-115200-接收与溢出恢复)和[正式 Robot](HARDWARE_ACCEPTANCE.md#a10bbbe-正式-robot-115200-输入)已有板间回放。DBUS 同时输入、独立线速和真实裁判 **NOT TESTED**。 |
| MC02 921600 持续 RX | `8N1` 发送 251345 个合法 22 B 帧，共 5529590 B，满线理论 92160 B/s，名义活动时间约 60 s。记录实际活动时间，并按下文判据对账。 | **PARTIAL**。[板间持续输入](HARDWARE_ACCEPTANCE.md#正式-robot-高速输入)已实测。生产镜像观察运行状态。[诊断镜像](HARDWARE_ACCEPTANCE.md#a10bbbe-高速接收与溢出恢复)另行核对字节、溢出和恢复，Release 恢复窗触限一次。缺独立线侧采集和真实裁判。 |
| 缓冲边界、断流及故障恢复 | 分开采正常、触边、溢出和恢复窗口。用消费任务暂停跨过 63 槽 DBUS 或 511 槽裁判边界，记录实际暂停时长、输入事件数及水位。按 [RA-03g 矩阵](ra03g-uart-hardware.md#实板待验矩阵)分别注入线路错误和 CRC 坏帧。 | **PARTIAL**。[反向 UART 恢复](HARDWARE_ACCEPTANCE.md#2026-12-30-反向-uart-恢复)已验证坏 CRC、缓冲溢出和后续有效帧。另在 [MC02 接收端](HARDWARE_ACCEPTANCE.md#a10bbbe-真实帧错误与新流恢复)验证了单次物理 BREAK。真实设备断流、其他线路故障和独立波形仍待验。 |
| 同步 V1 互斥 | Board C 两个轮询控制台与正式 RX 共用 USART6，MC02 轮询 V1 与正式 RX 共用 USART1。两板的 V1 路径使用轮询且相应 IRQ 为弱入口，正式 RX 通过强 IRQ 收取并使用软件环形缓冲。上述候选 UART 路径均未分配 DMA 通道。 | 软件 **PASS**，六个兼容构建、四个互斥配置拒绝及三份候选向量核对见上文。 |

持续吞吐按线端已捕获的首个起始位到末尾停止位计算活动时长，报告 `捕获字节数 / 活动秒数` 及其与满线理论值的偏差。另由位间隔测实际 baud。首轮定序回放可用 `|实际 baud − 标称 baud| / 标称 baud ≤ 2%` 作为建议判据，保留采样不确定度和线端间隙。真实对端的报文间隔按实测登记。稳定窗口在开始前和结束排空后取快照，比较线端与板端 DATA 字节数，要求 GAP、溢出和物理错误增量均为 0。顺序 FNV-1a 32 以起始快照的累计哈希为初值，对本窗口线端字节续算后与最终快照比较。裁判用合法定序回放对账解析器接受帧数。无法复原的字节或帧损失保持为未知并记录触发事件。

裁判定序回放按[持续吞吐对账](../../tests/diagnostics/ra03g/README.md#裁判持续吞吐对账)提供原始波形、解码导出、前后快照 JSON 和 timing manifest。该入口绑定四份文件的 SHA-256 及声明的 trial/window 字段，但字段填写和哈希匹配不证明文件属于同一次物理试验。输出中的 `throughput.calculation_result=PASS` 只表示定量对账通过，`evidence_binding.status` 仍为 `PENDING_INDEPENDENT_REVIEW`，顶层结果为 `HARDWARE_VERIFICATION_PENDING`。独立核对原始波形、解码过程和同次快照之前，不能登记实板持续吞吐通过。`--throughput` 将位间隔测得的 baud 和整个窗口的有效 B/s 分别与标称值比较，两个指标均采用 ±2%。板端快照时钟必须有推进，并在规定时基和端点容差内包住线路活动时长。缺少时基或原始文件时仍可对账字节，持续吞吐保持 **NOT TESTED**。921600 固定工作量从序号 0 开始。其 5529590 B 在标称速率下略短于 60 秒，按固定工作量和实际速率判定。

DBUS 逐帧对账使用单帧回放。先发对齐帧，让诊断消费其 IDLE 并建立基准快照，再每次只发一个合法的 18 B 帧。用线端抓包确认每次发送只有一帧且留足 IDLE。保持核心运行，在下一帧发送前取得一致快照，确认 `polls` 已推进、`dbus.data_bytes` 增加 18、`dbus.idle_events` 增加 1，逐帧记录 `dbus_frames` 增量，预期为 1。取样超时或任一差异均保留当前帧和快照，上一帧未确认排空时停止继续发送。

连续真实输入、并发或高负载窗口以 DATA 字节数、顺序 FNV-1a 32、GAP 和驱动计数核对 DBUS 接收，并记录线端帧数、板端接收水位和有效性。生产消费器每轮只保留最新候选，诊断的 `dbus_frames` 每轮最多加 1。该字段用于记录消费轮次中的有效候选，窗口内的精确 DBUS 帧损失保持未知。

故障窗口按原因登记 GAP、线路错误、已知丢弃、未知损失及 `rx_generation`。裁判 CRC 错帧检查解析拒绝，物理线错检查对应驱动计数。恢复窗口记录重新有合法数据时的第一帧、首次重新有效的时刻及恢复延迟，并核对故障前残帧没有恢复输入有效性。对齐时钟后计量跨设备延迟；否则分别保留线上与板端时间。用[接收故障与恢复对账](../../tests/diagnostics/ra03g/README.md#接收故障与恢复对账)核对同运行代次的 GAP 或故障重启，以及恢复后的零损失新数据窗口。记录独立复核结论后再更新实板状态。

## 现场状态与交接

截至该次现场准备复核，真实对端、可验证的 UART 线序及电平、共地与供电、采样链路和执行器隔离仍缺证据。Board C 准备窗口已释放给总控。Board C 最新完整备份和心跳沿用 RA-03g 原始只读归档，候选部署前需要按 RA-03g 更新写前读回及恢复预期。MC02 烧录现按正常流程进行，Issue #18 已关闭。 [Board C 备份和恢复](ra03g-uart-hardware.md#board-c-候选与恢复准备) · [Issue #18 关闭记录](https://github.com/StKooofw/RM-EC/issues/18)

Host 与 V1 原始构建、冲突和符号输出位于忽略目录 `out/uart-bench-validation/`。RX 候选的 `*-rx-layout.log`、`*-nm.log`、`*-flash.json`、`*-sha256.csv` 和构建日志位于 `out/uart-bench-rx-checked/`。

### 2026-11-30 现场准备复核

截至 2026-11-30（北京时间），Windows PnP 在相关设备中仍只枚举到原有 ST-LINK 与 Horco 的 COM5。本轮没有现场接触记录，双板 UART 线侧均为 **NOT TESTED**。探针到目标板的接线、板卡供电及共地、执行器隔离、真实 DBUS／裁判对端和采样链路均待现场核实。Board C 准备窗口已交还总控。该历史记录中的 DM-MC02 写入 **BLOCKED** 状态已由 2026-12-10 Issue #18 关闭及后续 MC02 实板试次取代；UART 线侧仍 **NOT TESTED**。 [Issue #18 关闭记录](https://github.com/StKooofw/RM-EC/issues/18)

Board C Sector 0／1 各两份历史完整读回及恢复副本均与可信归档逐字节一致。当前组合候选覆盖两个扇区，整扇区写后预期已由候选 HEX 离线生成。以上均为归档及离线复核资料。任何新写入前，按 RA-03g 流程核实当前目标及覆盖范围，在两个独立会话中完整读回所涉扇区，核对备份和恢复预期。 [Board C 备份和恢复](ra03g-uart-hardware.md#board-c-候选与恢复准备)
