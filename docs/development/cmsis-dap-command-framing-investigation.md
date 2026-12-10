# DM-MC02 Horco CMSIS-DAP 命令错帧调查

调查日期：2026-12-10

源码基线：`develop` `d3247c5b8d3628e93592ad660337ae139936704c`

目标：DM-MC02 / STM32H723VGT6

探针：Horco `0340448332`，CMSIS-DAP FW `2.1.0`，Windows 当前映射为 COM5

已验证 Release HEX SHA-256：`2db8d269755e011d4abcaaaaa80ed239cb6a184b86406c1041b336c46b4208ee`
候选完整 S0 SHA-256：`4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`

## 结论状态

已确认并修正运行态采样流程中的一个错误：旧脚本在没有暂停目标时调用 `verify_image`，因此目标 CRC 算法报告 `target not halted` 和 `error executing cortex_m crc algorithm`。将顺序改为先 `halt`、再 `verify_image`、再读取状态和恢复运行后，当前 Release 镜像的 Verify 成功，连续 10 次核心快照完成，未出现 CMSIS-DAP 错帧。

这验证了采样脚本顺序修正，也给出了稳定的只读运行态采集流程。它没有证明历史 `CMSIS-DAP command mismatch` 的底层响应来自 Horco 固件、OpenOCD、USB 传输或主机队列。修正后尚未在 Debug 镜像上复测。历史错帧的 USB 请求与原始响应负载未被记录，因此低层物理根因仍 **UNKNOWN**。

当前 Release 的实板运行状态另有已观察到的 HardFault，不能作为运行验收 PASS。该固件问题与 CMSIS-DAP 命令错帧分别记录。

## 历史日志与复现上下文

现场归档 `mc02-robot-field-979a11db-r2.zip` SHA-256 为 `109dcf030b1da4e608b1528ca5366f6b98b8b720eb8073b53527cf2def6857f5`。ZIP 内 55 项文件的 SHA-256 与长度重新核验均通过。原始日志目录为：

`H:\rm27\worktrees\RM-EC\dmmc02-robot-runtime-field\out\team\mc02-robot-runtime-979a11db-20261210\`

旧 Debug 与 Release 最终运行配置都采用以下顺序：

1. `init` 后读 DPIDR、AP IDR 和 MCU ID。
2. 目标仍在运行时调用 `verify_image`。
3. `reset run`，等待约 1 秒，再 `halt` 并读取运行数据。

Debug 日志 `mc02-robot-debug-final-verify-run.log` 先后记录两次 `target not halted`、`error executing cortex_m crc algorithm`，随后报 `CMSIS-DAP transfer count mismatch: expected 41, got 47`。Release 日志 `mc02-robot-release-final-run.log` 先记录相同的目标未暂停和 CRC 算法错误，随后报 `CMSIS-DAP command mismatch. Expected 0x5 received 0xff`，再有命令 `0x3`、`0x2`、`0x1` 未实现和 `cannot read IDR`。因此错帧表现并非 Release 独有。该时序相关性支持修复采样器，但不足以证明 CRC 错误必然造成后续 CMSIS-DAP 响应错帧。

错误中的 `0x5` 是 OpenOCD 报告的预期命令 ID，`0xff` 是收到响应首字节的报告值。日志没有 CMSIS-DAP 原始 USB 包。Debug 的 transfer count 错误只记录期望 `41` 与实际 `47`，没有记录原始响应字节或对应请求列表。

运行配置为 `adapter driver cmsis-dap`，序列号 `0340448332`，SWD 250 kHz，OpenOCD 未显式锁定 `backend`。历史日志报告 Horco FW 2.1.0 和 SWD DPIDR `0x6ba02477`。历史运行态采样日志不是 USB 协议追踪，未提供发送命令 ID 流、原始响应、HID/Bulk 端到端选择证据，也没有足够日志提取错误前最后 20 条 DAP 命令。Release 写入期间另一条错误 `Error connecting DP: cannot read IDR` 出现在 Flash algorithm 阶段，发生上下文不同，不与运行态错帧合并为同一根因。

历史 Release/Debug 错帧日志没有 OpenOCD 命令级 trace，无法复原其错误前最后 20 条 DAP 命令。本轮 `xpack-default-250k-03.log` 是另一次调查只读会话，记录了 `error reading adapter response`，其前最后 20 条 OpenOCD 命令级记录另存于 `xpack-default-250k-03-last20.txt`。这份上下文不能替代历史错帧会话的请求/响应序列。

## 只读复测

OpenOCD 进程由调查脚本逐次启动，测试期间同一时刻只运行一个进程。所有新日志、配置和脚本保存在：

`H:\rm27\worktrees\RM-EC\dmmc02-robot-runtime-field\out\cmsis-dap-investigation-20261210\`

该目录 120 个原始文件及配置的清单为 `SHA256SUMS.json`，SHA-256 `d6357284ad01564755215369ca487d66cf5130c501bd18399973d68d16b4c1d0`，清单中所有文件长度和 SHA-256 均已重新复核。清单也保留了失败和配置不匹配的早期会话，正文已区分有效结果与无效对照。

| 测试 | 配置和次数 | 结果 |
|---|---|---|
| DAP Info、身份和基础核心寄存器 | OpenOCD `0.12.0`，250 kHz，1 会话 | DAP Info、DPIDR、AP IDR、MCU ID 均成功。 |
| 先暂停再读取故障现场 | OpenOCD `0.12.0`，250 kHz，1 会话 | 成功停核并读取寄存器。目标处于 Handler HardFault。 |
| 默认 xPack 连续采样 | xPack `0.12.0+dev-02228-ge5888bda3-dirty`，自动 CMSIS-DAP backend，250 kHz，1 会话 10 轮 | 10/10 快照，无命令错帧、无 transfer count mismatch。 |
| `cmsis-dap quirk enable` | 同一 xPack、250 kHz，1 会话 10 轮 | 10/10 快照，无命令错帧。此配置仅被测试，未证明其解决根因。 |
| 显式 HID backend | 同一 xPack，`cmsis-dap backend hid`，VID/PID `0xef1a:0x74e5`，250 kHz，1 会话 10 轮 | 10/10 快照，无命令错帧。和自动配置相比只切换 backend，支持当前 Horco HID 路径可稳定完成该只读采样。 |
| 同会话 SWD 速率切换 | xPack 自动 backend，单次会话依次 250→100→250 kHz，每档 10 轮 | 三档均 10/10，无错帧，退出码 0。该次单变量速率对照未复现历史错帧。 |
| 物理切换到另一 USB 端口 | 同线缆、同 Horco、同板卡与接线，xPack 自动 backend，250 kHz | 目标序列号仍为 `0340448332`，但初始化在 `CMD_INFO` 失败，0 个状态样本。 |
| 新端口显式 HID | 保持新 USB 端口，切换为 `cmsis-dap backend hid`，250 kHz | HID 写入阶段报 `hid_write/WaitForSingleObject: (0x000003E5)`，随后 `CMD_INFO` 失败，0 个状态样本。OpenOCD 使用的 HIDAPI 0.15.0 Windows 代码在该分支调用 `GetLastError` 格式化错误，却没有记录 `WaitForSingleObject` 的返回值。其 `WriteFile` overlapped 路径会先观察到 `ERROR_IO_PENDING`，该值可能残留在 `GetLastError`，因此日志中的 `0x3E5` 不能证明 wait 的返回码，也不能单独证明超时。该错误没有 DAP 请求/响应负载。 |
| 错误的快速新进程循环 | 初始五个独立会话，随后继续切换配置 | 前两次会话成功，第三次在 Halt 阶段出现 `error reading adapter response`，后续会话在 `CMD_INFO` 失败。此试法使探针进入不可用状态，不能用其后续连接失败判断各单变量配置。拔插 Horco USB 后恢复。 |
| 100 kHz 单独新会话 | 固定 OpenOCD `0.12.0` 单次会话 | 目标识别成功，但运行采样出现 `Expected 0x5 received 0xff`。该尝试改变了 OpenOCD 二进制，不能用于判断速率影响；同会话 xPack 250→100→250 kHz 对照均成功。 |
| 显式 HID backend 早期尝试 | xPack 进程尝试和固定 OpenOCD 尝试 | 探针经过连续新进程测试后在 `CMD_INFO` 阶段报无效命令，未开始有效 HID 对照。这些会话标记为无效，后续新 USB 会话完成了有效 HID 对照。 |
| USB 线缆 A/B | 原线与替换数据线 | 尚未更换线缆，标记 **NOT TESTED**。 |

一次成功不能作为可靠性结论。有效的连续会话测试在单个 OpenOCD 进程中循环执行采样，而不是关闭并快速重开 OpenOCD。

离线追查 HIDAPI 错误文本时，克隆了 tag `hidapi-0.15.0`，精确源码提交为 `d6b2a974608dec3b76fb1e36c189f22b9cf3650c`。尝试配置一个最小 DAP_Info 主机探针时，CMake 实际选择了 HIDAPI checkout 作为 source directory，未配置预期 harness。没有生成或运行探针可执行文件，也没有由这一步产生任何 USB 请求。该构建目录和源码副本只在 H 盘调查证据树中，不能作为硬件测试证据。

## 修正后的运行态采样

测试配置为 `xpack-corrected-verify-sample-250k.cfg`，原始日志为同名前缀的 `.stdout.log` 和 `.stderr.log`。只读步骤为：

1. OpenOCD 初始化，并调用 `cmsis-dap info`。
2. 读取 DPIDR `0x6ba02477`、AP IDR `0x84770001` 和 MCU ID `0x10016483`。
3. 执行 `halt`。
4. 对现有 Release HEX 执行只读 `verify_image`，成功输出 `VERIFY_IMAGE_PASS RobotRelease payload after halt`。
5. 连续 10 轮 halt/read DHCSR/CFSR/HFSR/resume。
6. OpenOCD 正常关闭。

进程退出码为 0，payload Verify 成功，10 轮状态采集完成。日志没有 `target not halted`、CRC algorithm error、command mismatch、transfer count mismatch、`cannot read IDR` 或 `CMD_INFO failed`。没有执行 Reset、Flash 写入或擦除。

这修正了采样器调用顺序，并验证 Release 上的只读采样流程。该次状态读数持续为 `DHCSR=0x00030003`、`CFSR=0x01000000`、`HFSR=0x40000000`。第二份只读日志记录 PC `0x0800065c`、模式 Handler HardFault。Release 镜像因此仍 **HARDWARE VERIFICATION PENDING**，实际应用启动验收不通过。该状态不得解释为 CMSIS-DAP 错帧造成。

离线用该 ELF 的 CMSIS 头文件定义解码，`CFSR=0x01000000` 对应 `UFSR.UNALIGNED`，`HFSR.FORCED` 表明配置故障升级为 HardFault。保存的 MSP 栈帧 stacked PC 为 `0x08006d54`，正好是 FreeRTOS `prvPortStartFirstTask` 中 `svc 0` 后的下一条指令。Release 向量表的 SVC 项指向 `SVC_Handler`，启动任务的静态栈按 `portBYTE_ALIGNMENT=8` 对齐。它把故障范围收窄到首次任务切换附近，但不能据此确认故障指令或根因。当前没有故障瞬间的 `pxCurrentTCB`、TCB 栈顶、`CCR.UNALIGN_TRP` 和 SVC/HardFault 活动寄存器，因此任务初始栈恢复、异常返回和其他未对齐访问仍无法区分。该固件 HardFault 独立于 CMSIS-DAP 帧错位判断。

FreeRTOS GCC/ARM_CM7 `SVC_Handler` 从 `pxCurrentTCB->pxTopOfStack` 恢复寄存器时执行 `ldmia r0!, {r4-r11, r14}`。该指令是首次任务切换期间一个需要核验的未对齐访问候选，但 stacked PC 记录的是触发 SVC 的线程上下文，不能证明 HardFault 就发生在该 `ldmia` 上。现有静态声明显示 bootstrap 栈数组按 8 字节对齐且深度为 256 个 32 位字。Debug 与 Release ELF 符号地址相同：`bootstrap_stack=0x20000470`、大小 `0x400`，末端 `0x20000870` 满足 8 字节对齐，`bootstrap_tcb=0x20000870`，`pxCurrentTCB` 存储位置 `0x20003944`。按 FreeRTOS `pxPortInitialiseStack` 的固定寄存器帧布局，bootstrap 初始栈顶也应保持 word 与 double-word 对齐。由此目前静态布局未显示明显的声明或链接错位，但仍不能证明运行时 `pxCurrentTCB` 指向正确的 TCB，或该 TCB 的 `pxTopOfStack` 未被改写。需要目标停在故障处理程序时读取 `pxCurrentTCB`、TCB 首字段栈顶、`CCR`、活动异常号、SP/EXC_RETURN 和完整栈帧，才能进一步判定。当前没有这些动态值。

## 仍未判定的底层因素

- Horco 内部命令或响应队列是否错误。
- OpenOCD CMSIS-DAP auto backend 与 Horco 之间的兼容性。
- HID/Bulk USB 路径及 Windows USB 端口/线缆。
- SWD 时序或复位行为对错帧的影响。
- 旧采样器调用顺序对错误响应的触发作用及其与 0xFF 响应的因果关系。

旧日志没有 USB 请求/响应追踪。新 A/B 结果显示本轮单次物理换端口后 auto 和显式 HID 初始化都未能完成，但该失败未重复，也没有足够底层数据确定具体失效组件。显式 HID 日志中的 `(0x000003E5)` 是 HIDAPI 从 `GetLastError` 读取的附带值，不是已记录的 `WaitForSingleObject` 返回值。250/100/250 kHz 速率切换和显式 HID backend 在此前端口成功时均完成连续采样，未复现历史错帧。当前仍没有稳定的 `0x05`/`0xff` 错帧复现条件，也没有原始 USB 响应可定位首个损坏层级。

## 状态

- 采样脚本顺序缺陷：**确认并已修正流程**。
- Release 安全只读 Verify 与连续状态读取：**SOFTWARE/TOOL FLOW VERIFIED**。
- CMSIS-DAP 原始错帧层级：**NOT CONCLUSIVE**。
- Debug 同样采样修正：**NOT TESTED**，因为本轮不更改已验证 Flash 内容。
- Release 应用运行：观测到 Handler HardFault，**NOT PASS**。
- Release Flash 内容：沿用前次完整 S0 和 HEX Verify 证据 **PASS WITH CONDITIONS**。本轮未写入或擦除。
