# RA-02 独立探针可用性与安全复核附录
> **状态说明 · 2026-12-10** 这份文档保留 2026-11-29 的历史检查表。Issue #18 于 2026-12-10 关闭，采用 Horco 单工具路径且取消额外独立有线探针的强制要求。下文关于等待独立探针、换接探针和“当前写入 BLOCKED”的结论是当时快照，不再构成现行前置条件。独立探针仅在 Horco 不可用、操作不兼容或有明确诊断目标时作为备用工具，并记录原因。后续每次写入按项目正常流程核实目标、供电、线束、保护、执行器隔离、涉写扇区备份、两次独立会话读回和恢复方案。历史记录不替代当次现场核验，也不会自动放行或阻止写入。

日期 2026-11-29（Asia/Shanghai）

**2026-11-29 历史结论为 BLOCKED。** 当时不能执行 DM-MC02 独立实板复核，Flash 写入门禁保持关闭。本附录是离线安全审查，不构成当时接入、复位、暂停、读写或烧录授权。Issue #18 已于 2026-12-10 关闭，此历史结论不再表示当前烧录状态。

## 当前资源与证据边界

2026-11-29 17:53:07（Asia/Shanghai）在 Windows 上作了被动 PnP 查询，没有调用 OpenOCD、CubeProgrammer 或探针控制接口。过滤出的设备为 Horco USB Composite Device `VID:PID EF1A:74E5`，实例后缀 `0340448332`，对应 HID 与 COM5 接口；以及 STMicroelectronics STM32 STLink `VID:PID 0483:3748`，实例后缀 `F`。PnP 信息没有报告 ST-LINK 固件版本，故不能据此确认其为 `V2J29S7`。该结果仅证明这些 USB 设备当前枚举在主机上，不证明它们与哪块目标板相连、目标供电或 SWD 接线状态。

`out/takeover-20261129/takeover-report.md` 的现场记录将 Horco 关联 MC02、ST-LINK `V2J29S7` 关联 Board C。对应 `c-s0.log` 记录 Board C 目标电压 3.267335 V、DPIDR `0x2BA01477`、AP0 IDR `0x24770011`、DBGMCU ID `0x100F6413`。该电压属于 Board C，不能作为 MC02 的供电证据。当前未找到能确认 MC02 线束、针脚方向、GND/VTref/NRST、板端供电或探针供电状态的现场照片或测量记录。`out/phase092v/stlink-probe-label.jpg` 只显示通用 ST-LINK V2 外壳针脚标识，不能确认序列、固件或目标接线。历史报告与本次 USB 枚举均不足以证明目前有独立探针安全接入 MC02。

| 证据层 | 已有记录 | 本轮可判定范围 |
|---|---|---|
| USB 枚举 | 2026-11-29 17:53:07 被动 PnP 查询发现 Horco `EF1A:74E5`（实例后缀 `0340448332`，HID/COM5）与 STM32 STLink `0483:3748`（实例后缀 `F`） | 仅证明两类 USB 设备枚举在主机上。PnP 未提供 ST-LINK 固件版本，也不能证明探针连到的目标、MC02 SWD 线束或电源状态 |
| 物理路径和目标连接 | 最新可见板端记录（2026-11-29）将 Horco 分配给 MC02、`V2J29S7` 接 Board C。`out/takeover-20261129/c-s0.log` 是该 ST-LINK 到 Board C 的成功样本 | 此后的主机 PnP 结果未确认目标连接。当前没有已确认独立接入 MC02 的探针或接线。把现有 `V2J29S7` 移接 MC02 不足以证明线束、供电、目标参考电压、NRST 状态及探针路径已核验 |
| 历史独立探针 | `out/phase092v/phase092v-report.md` 与 `stlink-sector0-01/02.cfg/.log/.bin` 记录 ST-LINK/V2 `V2J46S7` 曾在 Horco 断开时连到 MC02，以 AP0 `mem_ap` 各读取完整 Sector 0 一次 | 该历史会话证明当时的替代探针路径可读该目标及历史镜像。不能证明这只探针目前可用、当前接线相同、当前镜像或供电状态相同。当前 PnP 清点没有报告 `V2J46S7` |
| 目标 MCU 身份 | Horco 归档读到 DBGMCU ID `0x10016483`、DEV `0x483`、REV `0x1001`、CPUID `0x411FC272`、Flash 1024 KiB。`out/phase092v` 的 ST-LINK 目标日志也记录 H723 身份和容量 | 历史连接所访问的目标身份可比对。历史异常会话和近期 MC02 记录无 UID 值或 MCU 个体序列号。RM0468 Rev 3 §66.1 描述 96-bit UID。现场需按适用官方参考确认地址与读取宽度，再记录原始值。本轮未读取 |
| 实际运行状态 | 09.2V 的 ST-LINK 读前后检查 DHCSR、Fault 与运行计数。`out/takeover-20261129/mc02-runtime-{1,2}.log` 是 Horco 近期运行计数样本 | 只读配置的成功连接须在同次采集证明目标运行未中断。USB 枚举、`init` 成功或 DPIDR 匹配都不能代替状态证据 |
| Flash 内容 | `out/takeover-20261129/mc02-s0-{a,b}.bin` 是最新 Horco 两次 131,072 B 转储。RA-02 离线复算两者均匹配普通 RTOS Debug 完整扇区 | 这是同一 Horco 与物理路径上的重复性证据。不能替代当前独立探针读回，也不放行写入 |

09.2V 的 `V2J46S7` 曾对当时运行中的初版 SPI 诊断镜像做了两次独立进程读回。这是真实历史独立物理路径证据，不能将其扩大成当前部署条件。它使用 ST-LINK `st-link` 适配器驱动，与 Horco 的 CMSIS-DAP 驱动不同，双方共用 OpenOCD 核心及目标 SWD/DAP/AP。09.2V 的该结论和 09.2W 的候选/恢复验收指向 2026-11-25 的镜像、探针和接线组合。后续普通镜像 Horco 读回及恢复状态不能自动继承该跨探针结论。

## 只读接入的阶段前置核对

以下是未来只读专项的审查步骤，不是本轮执行指令。需要有明确的只读阶段授权，且使用者能够观察目标和停止条件。

1. **确认可独立接入的物理探针。** 现场点名并记录探针型号、硬件/固件版本、USB 标识或序列号、适配器驱动及来源。确认它不是当前接入 MC02 的 Horco 路径。当前已有的 `V2J29S7` 应保持在 Board C，除非现场负责人另行核实 Board C 的安全停放、现有连接、线束和电源，并明确批准换接。单纯拔插或 Windows 枚举结果不作为物理独立性证明。09.2V 的 `V2J46S7` 只作为历史配置参考。
2. **核对电气拓扑和供电。** 现场逐线核对 MC02 SWCLK、SWDIO、GND、VTref/VDD sense 和 NRST 是否连接。标注线束两端、排针朝向、共地关系及探针是否具有目标供电或复位驱动。记录板卡供电入口、稳压来源、探针供电输出状态、上电顺序和测点。用合适仪表在 MCU I/O 电源/目标参考点和探针 VTref 处记录实测电压及测量时刻，不把 `V2J29S7` 在 Board C 记录的 3.267335 V 当作 MC02 电压，也不把历史 `V2J46S7` 会话推定成当前电气条件。任何浮地、反向供电、参考地不明、电压越界或接线不符即不接入。
3. **断开 Horco 并留存原状态。** 先保存 MC02 当前已知运行镜像、接线照片和运行日志。确认所有 Horco USB/COM 会话已关闭，确保目标同一时刻只有待审查的单只探针接入。Horco 不可同时通过 USB、无线桥或其他主机保持活跃会话。交换探针前记录两板各自供电连续性，勿意外断电或让探针反向供电。
4. **审查 OpenOCD 启动和目标配置。** 用专用 `mem_ap` 目标、AP0、`transport select swd`、`reset_config none`，禁用 GDB、Tcl、Telnet 服务。不调用 `reset halt`、`reset run`、`halt`、`resume`、`poll off`、`flash probe`、任何 `flash` 子命令或默认 H7 CPU target。核对 `examine-end`、`reset-init`、`init` 和 shutdown 钩子不会写目标寄存器、改调试时钟/冻结状态、触发复位或启动目标算法。现有参考为 `tools/debug/read-sector.cfg` 与 `out/phase092v/stlink-sector0-01.cfg`。后者的流程是 AP0 `mem_ap`、`reset_config none`、网络调试端口关闭，直接从目标读取，不设 H7 CPU Flash 工作区。须针对实际 OpenOCD build 的 `interface/stlink.cfg`、适配器后端和 USB 驱动审查，不照搬不同设备或版本的假设。
5. **区分目标寄存器读取和控制访问。** 只从 AP0 `mem_ap` 发起有界只读读取。连接仍会设置调试传输所需的 DP/AP 通信配置。日志应明确记录这一 host-side 调试链路初始化，及无目标系统总线寄存器写入、无核心算法、无目标 RAM 写入、无复位/暂停的审查结论。检查完整加载后的 target config 和实际启动 argv，而不只检查用户提供的 cfg 片段。
6. **逐项确认身份与状态。** 顺序记录 USB 探针身份、适配器初始化结果、DPIDR、AP0 IDR、目标 `DBGMCU_IDCODE`（MC02 地址 `0x5C001000`）、CPUID（`0xE000ED00`）、适用 RM0468 §66.1 的 96-bit UID 原始三字/12 B 值、Flash Size（现有记录读取 `0x1FF1E880`）、板卡型号/修订和物理标识。读取 UID 前通过 RM0468 与当前芯片订货型号核定地址及访问属性。只读当前保护状态，至少记录 `OPTSR_CUR`、`BOOT_CUR`、WRP、PCROP/Secure Area 相关值、`OPTSR2_CUR` 及技能要求的保护快照。近期普通读回历史值为 `OPTSR_CUR=0x0306AAD0`、`BOOT_CUR=0x1FF00800`、WRP/PRAR/SCAR 相关值 `0xFF`、`OPTSR2_CUR=0`，它们是核对参考，不是当前实测期望的替代品。读前、读后采样 DHCSR、CFSR/HFSR、Error Manager、FreeRTOS/HAL 和任务计数。身份、保护值、运行态任何一项不匹配或读取本身不确定即停止。

**现场才能补齐的条件。** 物理探针是否独立、探针序列号、MC02 当前线束、Board C 换线风险、供电源、目标 Vref/GND、MC02 实测电压、NRST 状态、目标个体 UID、当前 MCU 身份、保护态、运行态以及接入是否造成副作用，都要求现场观察或该目标的一次受控只读记录。文件审查不能证明这些事实。

## 两个独立只读采集会话

在同一已确认的独立探针路径上顺序创建两个全新 OpenOCD 进程和两个新输出文件。每次重新启动会话，确保第一会话正常关停且探针释放后才开始第二次。两个会话共用同一物理探针，因此能证明会话重复性，不构成两个不同物理探针的交叉复核。

- 固定并保存每次完整 argv、OpenOCD exe 与所有 target/interface 脚本版本及 SHA-256、适配器驱动/FW、USB 身份、实际 SWD 时钟、cfg 全文及 SHA-256、板卡供电/接线记录和时间戳。建议目录名含目标 UID、阶段、日期和会话编号，示例 `out/ra02-probe-read-<uid>-<UTC>-01/`、`...-02/`。UID 尚未读出时使用随机唯一会话 ID，读出后在清单中关联。不要覆盖旧归档。
- 两次都只读取 MC02 Bank 0 Sector 0 的闭区间 `0x08000000–0x0801FFFF`，长度 `0x20000`，使用原生 binary 转储并保留完整日志、命令配置、退出码、文件长度、SHA-256。现场采集前先审查范围，不通过 `flash read_bank`、CPU loader、Flash CRC 或任何需要目标算法/RAM 工作区的路径替代已审查 MEM-AP 转储。
- 比较两份新转储的逐字节内容，再各自与可信完整普通 RTOS Debug 预期和当前 Horco 结果比较。可信普通完整 Sector 0 SHA-256 `5e141bdeb51c463b441a63bec420aef7aa444d4b4328ea4498e1ef57d166f0ec`。内容不匹配即保留双方原件，输出所有绝对地址、参考字节、实测字节及 XOR。逐项对照目标身份、保护、DHCSR、运行计数、Fault 与电源读数。退出码为 0、长度相同或 hash 单独相同都不能替代逐字节复核。
- 遇到 USB/适配器异常、DP/AP/DBGMCU/UID/容量不符、保护态变化、电压或接地异常、意外复位/暂停/休眠、运行计数不推进、传输错误、短文件、任一字节差异或日志不完整时立即结束只读采集。保留原始配置、日志和二进制，不重试覆盖旧文件，不接着进行烧录或“验证性”擦写。记录最后成功步骤，门禁保持 BLOCKED，升级专项复核。

## 编程异常复现和未来写入阶段

读回重复性调查与编程 RAM 故障复现是不同阶段。**不在当前唯一受保护的现有板上为复现异常而烧录。** 只读 MEM-AP 结果通过也不证明 CPU Flash writer、RAM 工作区或 Flash 写入/恢复链路可用，更不构成写入批准。

未来任何编程路径复现必须先取得独立阶段授权，并优先安排同型号备用或可牺牲目标。阶段计划锁定准确候选镜像、来源、构建版本、HEX 原始哈希、有效地址/空洞/实际擦除扇区、完整预期扇区及锁定恢复 BIN/HEX 与哈希。按当前工具重新计算并记录 OpenOCD binary、`target/stm32h7x.cfg`、interface cfg、目标驱动、适配器驱动和 probe FW 指纹。复现需能关联实际工作区分配地址与大小、loader 区域、FIFO 写/读指针地址、目标算法入口和状态，以及目标 RAM 读取请求。运行高诊断级别 OpenOCD 日志（`-d3`/`-d4`）并核对日志是否确实包含 allocator 和 memory transfer 详情。若日志不显示所需字段，需在独立批准的采集装置上保留原始 CMSIS-DAP USB request/response 或可对应的 USB/SWD 抓包。不得根据 `0x20000074` 单个错误地址推断它就是读指针或故障物理位置。

在任何获批写入前，门禁核对必须逐项记录以下事实。

1. 精确目标个体身份、当前连接、供电与保护状态、阶段授权、待写镜像及写入范围。
2. 对每个受影响扇区分别保存两份独立会话的完整读回。长度、日志、退出码、SHA-256、两份相互比较及可信预期比较全部通过，字节差异为零。Sector 0 的边界是 `0x08000000–0x0801FFFF`。HEX 地址落在首扇区不代表可以忽略扇区其余 128 KiB 的恢复基线。
3. 恢复镜像在写前锁定，确认来源、覆盖边界、逐字节预期、版本和哈希。运行前再次核对恢复地址、设备身份、保护条件、预期擦除范围与授权。任何一项不确定则不开写。
4. 仅执行被授权的最窄扇区擦除及明确镜像写入。保存每项工具 Verify 的实际地址和长度。Verify 只证明其覆盖载荷。完成后在独立会话读取完整受影响扇区，和完整预期逐字节比较，并做获授权的启动、身份、运行计数和 Fault 检查。
5. 任意传输异常、身份变化、擦除范围不符、Verify 中断、全扇区不一致、运行失败或保护状态变化时，立即停止候选操作并封存原始证据。不得自动重试写入。先重核目标与受影响扇区，再依据阶段恢复授权和已锁定镜像执行恢复。若损坏范围无法界定、可信恢复基线缺失或恢复条件变化，则保持断电/安全状态由负责人决定后续，不能假定可恢复。

恢复烧录、双探针操作、Mass Erase 及 Option Bytes、Boot、RDP、WRP、PCROP 的修改均不属于本附录授权。Flash 写入门禁状态维持 **BLOCKED**。

## 本附录复核记录

- 输入证据包括工作树的 `docs/development/ra02-flash-offline-review.md`、`.agents/skills/rmec-flash-readback/SKILL.md`、`.agents/skills/rmec-development/SKILL.md`、`tools/debug/read-sector.cfg`，以及只读来源 `H:/rm27/RM-EC/out/phase092v/`、`phase092w/`、`takeover-20261129/`、`device-closeout/`、`dual-board-20261128/` 的既有记录。
- 本轮只新增被动 Windows PnP 查询及忽略目录中既有 BIN 的 SHA-256/逐字节比对。没有启动 OpenOCD、CubeProgrammer、串口或任何探针控制接口，没有读取目标 UID/保护态，没有执行 Flash、reset、halt、resume、target RAM 写入或其他板端命令。当前 PnP 命令输出保留于本机审计记录，不提交主机容器 ID 或 USB 拓扑路径。
- 外置原始 BIN 复核结果：`takeover-20261129/mc02-s0-a.bin` 与 `mc02-s0-b.bin` 各 131,072 B，哈希均为 `5e141bdeb51c463b441a63bec420aef7aa444d4b4328ea4498e1ef57d166f0ec` 且逐字节相同；历史 `phase092v/stlink-sector0-01.bin` 与 `-02.bin` 各 131,072 B，哈希均为 `0dfbe99c0ec6a1b3270e3c872de21d0832a1fe26b1c2e611c9930608da07be59` 且逐字节相同；`phase092w/restore-stlink.bin` 与 `restore/postwrite-horco.bin` 各 131,072 B，哈希均与普通 RTOS Debug Sector 0 基线一致，且逐字节相同。前两组分别是近期 Horco 当前镜像记录和旧候选镜像历史记录，不能混作同一镜像的跨探针对照。
- 离线结论为 **安全计划审查完成**。主机 PnP 枚举未确认可用的独立探针、目标连接或供电/线束。物理独立路径当前可用性 **NOT TESTED / BLOCKED**。新独立探针两次整扇区复核 **NOT TESTED / BLOCKED**。新镜像构建、写入与板端测试 **NOT TESTED**。写入门禁 **BLOCKED**。
- 此文为独立附录。它不回写或替代第一阶段报告，并不改变第一阶段关于 09.2V 曾有历史独立探针成功读取的证据结论。
