# DM-MC02 P4 RS485 台架验收

本轮从 PR #6 的实现 `d9f7efca5ff9bb2de4647fc0c7c03d08602dc6b8` 开始。2026-11-29 完成独立工装与离线验证。MC02 写入 **BLOCKED**，实板收发、DE/RE、A/B 释放及周转 **NOT TESTED**。UART 工作流持有探针，本轮没有接入板卡。 [P4 实现](../architecture/ra04-rs485-implementation.md) · [RA-02 写入门禁](https://github.com/StKooofw/RM-EC/pull/3) · [接口审阅 PR #6](https://github.com/StKooofw/RM-EC/pull/6)

## 设备与接线清单

| 设备或依据 | 状态与现场记录 |
| --- | --- |
| DM-MC02，P4，STM32H723VGT6 | 参考快照 `0ad8a919495c6da38f36b9352ca1118e490ef4c2` 的 V1.0 原理图第 1、5 页标出 P4、U5、PD4 `485_DIR2`、PD5 TX、PD6 RX。PD4 同接高有效 DE 和低有效 `/RE`。目标板序号、PCB 版本、U5 实装料号及 PD4/PD5/PD6 可接测点待现场确认。 |
| 独立 115200 8N1 半双工工装对端 | 型号、USB/串口路径、隔离、自动方向、字节与时间记录能力未确认。需能发送指定十六进制字节并捕获原始响应。 |
| 差分示波器链路 | 仪器、探头、量程、共模范围、带宽、采样率以及 GPIO 与 A/B 的通道间延迟未确认。需要同一时基采 PD4、PD5、PD6 与差分 A/B，并保留原始数据。测点不可达时单独标明缺失通道。 |
| P4 线缆、端接和偏置 | 实际极性、参考地、端接、偏置、负载和布线待确认。固定原理图画有跨 A/B 的 120 Ω，按实装及对端核对总线。要判断驱动释放，使用经台架确认且能区分驱动态和被动偏置态的阻抗或偏置条件。 |
| 调试通道 | 当前由 UART 验收占用。RA-02 放行且预约交接后，核验探针、镜像和目标身份。命令与快照通道需验证可在 CPU 运行时访问 RAM，并计入对轮询的扰动。 |
| 业务设备 | 实际设备型号、固件、协议、拓扑和接收窗口为 **UNKNOWN**。工装只使用下表固定字节。 |

参考快照的 `例程/CtrBoard-H7_RS485/Core/Src/usart.c` 第 87–112、206–239 行给出 USART2 高有效 DE、零插入位时与 AF7。共享 `USART234578SEL` 即 H723 CMSIS 的 `USART28SEL`。现有 P4 后端只读取该字段，诊断记录启动前、命令前后和发送终态的快照。Host 以 UART5 和 PD2 已配置的寄存器模型核对共享 mux、时钟门控、复位及 UART5 控制状态。P4 与真实 UART5 联合运行待装配验收。 [参考索引](../../reference/README.md) · [H7 寄存器测试](../../tests/unit/ra04_rs485/h7_test.c)

2026-11-29 的 Windows 在场 PnP 枚举只发现一个通用 USB 串行端口，匹配筛选的设备中没有已标识的 RS485 对端、USBTMC 或示波器。项目接管记录也未给出对应实物型号与测点核验结果。通用串口的电气接口仍为 **UNKNOWN**，`COM` 枚举只证明主机识别到一个端口。

## 候选入口

```powershell
cmake --preset dmmc02-debug -B out/build/rs485-validation-async-rx-debug -DRMEC_RS485_BENCH=ON -DRMEC_RS485_ASYNC_BENCH=ON -DRMEC_RS485_ECHO_BENCH=OFF
cmake --build out/build/rs485-validation-async-rx-debug
cmake --preset dmmc02-debug -B out/build/rs485-validation-async-tx-debug -DRMEC_RS485_BENCH=ON -DRMEC_RS485_ASYNC_BENCH=ON -DRMEC_RS485_ECHO_BENCH=ON
cmake --build out/build/rs485-validation-async-tx-debug
```

把 preset 和输出目录后缀换为 `release` 可构建 Release。`RMEC_RS485_ASYNC_BENCH` 默认关闭，选用已有的 V1 工装。异步 RX 候选只支持接收与显式重启。异步 TX 候选也从 RX-only 启动，命令 `2` 才允许发送。两个异步版本都由现有裸机 RS485 入口调用真实 P4 BSP。

从本轮 ELF 确认 `rmec_rs485_bench_command` 与 `rmec_rs485_bench_observation` 的地址和结构。调试器向命令变量写一个对齐的 32 位值，等待命令清零且 `commands` 加一，再读取 `command_status`。`run_status` 记录当前端口结果。每次发送独立保存 `tx_accepted`、`terminals` 的增量及 `terminal` 结构。允许周转的终态随后记录同代首个交付 RX 字节 `first_rx`、软件读取时标，以及首字节前在本等待期内收到的 GAP。下一次提交或重启结束本次首字节等待，下一终态替换配对记录。稳定后读取两次，确认计数及内容一致，再发下一组刺激。传输期间以示波器和对端采集为主，调试器访问安排在发出命令或事务间。

| 值 | 行为 |
| --- | --- |
| `1` | 停止并释放端口，重新领取并启动 RX-only。故障情况下先显式确认隔离。恢复后再次执行 `2` 才可发送。 |
| `2` | 仅异步 TX 候选接受。显式启用自动 DE 和 TX。启用后对 `A5 5A 52 <seq>` 返回 `A5 5A 72 <seq>`。 |
| `3` | 仅已武装的 TX 候选接受。尝试装载 `C3` 并立即提交取消，撤销剩余 `69 96`。 |
| `4` | 仅已武装的 TX 候选接受。尝试装载 `3C`，暂停供数直至 2 ms 请求期限，撤销剩余 `69 96`。 |

命令 `3` 和 `4` 的有效台架样本要求 `terminal.loaded == 1`。若首轮 TDR 不可写，保留零字节结果并复查条件。`tx_started_ms` 是提交时标，`tx_terminal_ms` 是工装取走终态的时标。两者为毫秒级诊断，微秒级方向时序由波形取证。 [工装源码](../../tests/hardware/dmmc02_rs485_validation.c) · [观测字段与指令](../../tests/hardware/dmmc02_rs485_validation.h)

## 实板放行后的验收矩阵

| 场景 | 刺激与记录 | 判据 |
| --- | --- | --- |
| RX-only 和 TX opt-in | 两版本分别从上电或复位开始采集。对端发送已知字节与工装帧。异步 TX 候选武装前后各做一次。 | RX-only 时 PD4 持低，观察到匹配的接收字节，工装没有回复。武装后每个请求最多返回一次同序号回复。用 `terminals`、序号和原始波形配对。 |
| DE/RE、TC 与 A/B 释放 | 正常回显及两个部分发送用例同时采 PD4、PD5、PD6 和差分 A/B。记录首个 TX 起始位、尾部停止位、PD4 撤销、A/B 转为经标定的被动状态，以及对端首个回送字节。 | 正常回显 `loaded=4`、`tc_prefix=4`、`DE_LOW` 且 MCU RX 周转已观察。保留停止位到 PD4 下降、PD4 下降到 A/B 释放的时间及测量不确定度。精确的内部 TC 到 A/B 时间需要经同步校验的 TC 观测链路，当前链路未选定。无可辨识的被动电气状态时，A/B 释放保持 **UNKNOWN**。 |
| 部分取消和部分超时 | 命令 `3` 和 `4` 各自采集。保存 `loaded`、`tc_prefix`、`end_requested`、终态、PD4 和线侧字节。 | 已排空的情况为 `INTERRUPTED`、装载及确认前缀各 1 字节，原因分别为 `CANCEL` 和 `TIMEOUT`。线侧逐一核对 `C3` 或 `3C`，随后保持静默直至新刺激。 |
| TC 缺失与强制隔离 | Host 寄存器模型故意保持 TC 清零，检查强制退出。实板缺少已确认的故障注入方法。 | Host 预期 `FAULT`，分开记录已确认前缀、未知尾部、DE 与隔离确认。实板结果保持 **NOT TESTED**，正常部分超时单独登记。 |
| RX 周转与显式恢复 | 对端在可控制的延迟下送已知字节，保留原始过渡时间与首字节。执行命令 `1` 后重复接收，再主动执行 `2` 并用新序号回显。 | 记录恢复前后的代次、GAP、收发字节和终态计数。新请求前无重复发送。最小接收窗口按实测逐档记录，设备协议窗口待真实对端。 |
| 共享时钟选择 | 记录启动、武装、回显、两类中止及恢复的 `rcc_mux_initial`、`rcc_mux_last` 与 `rcc_mux_changed`。 | 候选期望两快照为 `0` 且变化标记为假。源代码和 Host 证明诊断仅采读且不会改变已建模的 UART5 状态，现场快照提供所采时点的值。 |

现场证据按候选 SHA、HEX SHA-256、板卡、对端、接线和仪器归档。每行记录试次、波形文件、捕获参数、字节序列、计数增量、时间差和错误。先采独立工装证据，再按实际设备协议验收。

### 现场记录字段

原始采样、接线照片、串口日志、ELF/MAP/HEX 和 RAM 快照放在仓库外的同一试次目录。将下列字段填入记录，两个时钟域分别保存原始时间。

| 记录项 | 应保存的字段 |
| --- | --- |
| 试次与接线 | 候选 SHA、HEX SHA-256、镜像模式、PCB 修订与 U5 实装、对端型号、P4 极性、实际端接与偏置、参考地、PD4/PD5/PD6 测点 |
| 同基准波形 | 通道、探头、采样率、带宽、量程、触发、通道间偏差。正常或部分发送以 PD4 上升触发并保留发送前段，RX-only 用对端接收刺激触发。保留原始波形及解码，标记尾部停止位结束、PD4 下降、A/B 被动状态和对端响应起始的相对时间。 |
| A/B 释放标定 | 先保存同接线下空闲被动偏置和发送驱动两种基线，记录区分驱动/被动态的判据、误差和试次结果。若两种状态不可辨识，记录 **UNKNOWN**。 |
| 软件与对端 | 刺激序号或命令编号，`commands`、`tx_accepted`、`terminals` 增量，完整 `terminal` 和 `first_rx`，原始收发字节与 GAP。以终态票据和已知字节配对，若首字节前有硬件错误 GAP，则记录为有错误的试次。 |
| 周转结果 | 记录对端最短可控制回送延迟及实际波形延迟，逐次核对第一个预期字节与 `first_rx`。只有同一时间基准上的事件才计算微秒差。内部 TC 的同步观察未建立时，保留 TC 确认前缀和外部停止位到 A/B 被动态的实测值。 |

## 离线结果

- Host RS485 6/6，包含异步 RX-only 禁用全部发送命令、异步 TX 显式武装、TC 在 PD4 高时继续等待、首个 RX 证据、强制中止和隔离失败后重新恢复，以及 V1 和公共回归。根 Host Debug 104/104。
- ARM GCC 13.3.1 构建异步 RX、可武装 TX、V1 RX-only、V1 Echo 四种配置的 Debug 和 Release。反汇编核对 `main` 对台架启动、轮询的实际调用，以及异步候选到 `dmmc02_rs485_p4_init` 的实际调用。镜像范围和哈希见本机离线证据目录。
- RA-02 写入 **BLOCKED**。已确认的对端、可预约的探针和测量链路是现场验收缺口。P5、DMA、Robot 组合和业务协议有各自的验收范围。
