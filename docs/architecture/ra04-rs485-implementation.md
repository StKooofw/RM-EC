# RA-04d DM-MC02 P4 RS485 实现

Issue #18 已于 2026-12-10 关闭，P4 候选可按项目正常 Horco 流程部署。下文早期的 MC02 写入 BLOCKED 状态为历史记录；方向波形、A/B 释放和真实对端仍需独立验收。

实现基线为 `bb52238eb13ce37431548afe45b84869cf0d4640`。板级证据沿用 RA-04b `daad375fa0087d65eb888dddc234f6184a65ed97`，并对照厂商固定快照 `0ad8a919495c6da38f36b9352ca1118e490ef4c2`。 [冻结合同](ra04-shared-contract.md) · [参考索引](../../reference/README.md)

## 固定参考和板级绑定

| 依据 | 实现 |
| --- | --- |
| 厂商 V1.0 原理图 `2D图纸/原理图/CtrBoard-H7_V1.0-240124.pdf` 第 1、5 页，DS13313 Rev 4，以及 `例程/CtrBoard-H7_RS485/Core/Src/usart.c` 第 87–112、206–239 行 | 整板使用 STM32H723VGT6。P4 的 PD4/PD5/PD6 分别为 USART2 DE/TX/RX，AF7。PD4 同时控制 U5 的高有效 DE 和低有效 `/RE`。TX 显式 opt-in 后配置自动 DE，高有效，DEAT/DEDT 为零。首期沿用 RM-EC 的 115200、8N1、16 倍采样和关闭 FIFO。 |
| RM0468 Rev 3 §8.7.20，厂商例程随附 `stm32h723xx.h` 第 14996–15001、15421–15431 行 | 读取 `USART28SEL` 校验 `USART234578SEL = 0`，使用组合层提供的 PCLK1。只切换 USART2 门控和复位。GPIO 只配置 PD4–6，GPIOD 时钟保持启用。V1 与新 API 共享一个 USART2 claim。已有 UART 候选分别绑定 UART5、USART1，正式组合仍由主控审查。 |
| RM0468 Rev 3 §53.5.20、§53.8，随附 `stm32h723xx.h` 第 21171–21246 行，ES0491 Rev 9 §2.19 | 观察 TC、TEACK 和 REACK，TDR 写入启动新的 TC 观察周期，RQR/ICR 清理 RX 数据和错误。ES0491 的 TC 提前条目适用于 SPI 从机模式，RX 噪声条目仍需电气和协议验收。 |

`dmmc02_rs485_p4_init()` 把调用者的静态实例绑定到真实 P4。成功领取后处于 `STOPPED`，`start(false)` 保持 PD4 输出低、PD5 输入和 PD6 RX。`start(true)` 先钳位 PD4 低，等待 TEACK/REACK，接好 TX/RX，再接自动 DE 并采样 PD4。停机和强制故障退出先切回 PD4 推挽低及 PD5/PD6 输入，再关闭 USART。隔离验证检查 GPIO 模式、电平、USART 控制位、应答位及门控。H723 使用短临界区更新 claim、RCC 门控和 GPIOD 的共享寄存器。发送期间 V1 在每次等待 TXE 或 TC 时、异步后端在推进待发请求时均检查 TEACK 和自动方向控制 DEM。任一缺失即按硬件故障隔离，V1 停止并在隔离确认后释放，异步保留已有装载量及此前确认的前缀，返回 TX_FAULT。此时即使读到 TC 也不追加确认。纯接收无需发送使能。V1 和异步后端在读取接收数据前及装载首个发送字节前均检查 PD4。发送过程中允许自动 DE 拉高，后续字节不重复要求低电平。若引脚未处于低电平，即使 RXNE 已置位也不交付字节，V1 返回硬件错误并停止端口。异步路径进入 FAULTED，未装载的待发请求以 TX_FAULT 结束。再次确认隔离后才可释放并重启。V1 启动时确认 PD4 低，发送末尾在原有整次调用预算内同时确认 TC 和 PD4 低。方向未释放时超时停机，不能据此断言外部收发器已高阻或对端已收到。

V1 台架继续通过 `rmec_rs485_port_t` 运行原同步 RX-only/Echo，两个候选镜像都链接新 API 和实际后端以供审查与后续接入。 [BSP 接口](../../bsp/dmmc02/rmec_rs485.h) · [H7 后端](../../platform/stm32h7/firmware/stm32h7_rs485.async.c)

V1 与异步共用同一隔离检查。若启动时 PD4 无法钳低或停止时隔离未确认，V1 立即禁止收发并保留 USART2 所有权，异步领取返回 BUSY。V1 的 stop 无返回值，故障消除后再调用 stop 可完成释放，下一次 V1 start 也会先复核隔离，仍失败则返回 HARDWARE。软件检查不证明外部 A/B 已高阻。

## 使用与证据边界

- 一个前台任务串行操作每个实例。初始化后实例保持原地址，按值复制的副本不能推进发送、接收、隔离或释放端口。实例末尾新增持有者指针，使用者需同步重编。提交时复制 1–256 字节，每个实例持有一个在途请求和一个保留终态。停止保留领取和未取终态。取消必须匹配代次及请求编号。已完成但未取走的匹配 ticket 返回 `BUSY`，旧 ticket 或已取走的 ticket 返回 `INVALID_PARAM`。相同编号票据只在原实例内使用。
- `service` 先检查硬件证据，再检查截止或中止原因，每轮最多写一个 TDR。取消、超时或停止会停止继续供数。P4 使用 2 ms 的中止窗口，超时窗口从请求截止点起算。窗口届满时先采样已到达的终态，再在仍无法收尾时强制隔离。2 ms 是轮询软件参数，实际反应延迟取决于任务调度和服务时点。
- `loaded` 是 TDR 装载量，`tc_prefix` 是采样到 TC 的完整 MCU 发送前缀，两者之差是未经 TC 确认的已装载尾部。DE 取自 PD4 输入寄存器，RX 周转标记表示末次 TDR 写入后已采到该前缀的 TC、PD4 低和 REACK。总线 A/B 高阻、收发器对首字节的实际可用窗口和对端执行结果仍为 **UNKNOWN**。
- RX 逐字节轮询。开始运行、发送方向窗口、停止和故障产生 GAP。ORE、FE、NE、PE 各有独立 GAP 位。一次读取可交付多个原因，消费者按 GAP 重置帧解析。断流丢失量未知。故障保留 claim，由所有者显式确认隔离、取回终态、释放、重新领取并启动。旧请求和旧 RX 随故障恢复失效，重发由上层明确决定。
- 115200、8N1 的标称字符间隔约 86.8 µs。连续传输时，一个可写 TDR 或可读 RDR 需要在下一个字符到来前处理。供数和收数按最坏服务间隔连同抢占抖动留出小于约 86.8 µs 的预算。1 ms 时间戳用于截止判断，轮询调用需远快于该时间粒度。供数延迟可能导致帧内空隙和自动 DE 中途释放。此候选仅适用于能约束最坏调度间隔的专用任务，真实对端的帧时序、DE 裕量和连续吞吐仍待实测。 [实例接口](../../components/rs485/rmec_rs485_async.h)

## 离线验证

| 检查 | 结果 |
| --- | --- |
| 专项 Host | 2/2。通用测试覆盖两实例隔离、同物理身份别名竞争、复制、终态唯一性、取消竞态和旧 ticket、回绕、部分发送、回滚和恢复。寄存器替身执行真实 BSP 和 H7 后端，覆盖 V1/异步独占、USART2 与 UART5 共享 mux 和状态保全、RX 错误、TC 变化、DE 隔离和首个周转后字节交付。 |
| 根 Host Debug | 102/102，包含现有 `rmec_peripheral_adc_rs485` 与 `rmec_rs485_echo_fixture`。 |
| DM-MC02 ARM GCC 13.3.1 | P4 RX-only Debug/Release、Echo Debug/Release 四套候选通过构建。 |
| 板端与扩展 | MC02 候选按正常 Horco 流程部署。实际方向波形、A/B 释放、实际周转、总线和设备协议 **NOT TESTED**。P5、DMA 和正式 Robot 合装各待专项验收。 |

Host 使用 `host-debug` preset。ARM 使用 `dmmc02-debug` 和 `dmmc02-release`，设 `RMEC_RS485_BENCH=ON`，并分别指定 `RMEC_RS485_ECHO_BENCH=OFF` 或 `ON`。构建、CTest、ELF/MAP/HEX 检查与哈希日志位于工作树 `out/ra04-rs485-evidence/`。 [专项测试](../../tests/unit/ra04_rs485/CMakeLists.txt)
