# RM-EC 执行日志

2027-01-02 · [#398 已合入，#399](../development/pr-dependencies.md#2027-01-02-双板输入与外置应用)移除了六个示例对具体 MCU 宏和板级私有头的依赖。原 SPI 任务脱离 H723 宏后编译失败。改用 BSP 绑定后，Host 和双板外置应用均可构建。新绑定复用原总线与片选，器件专用 I2C 装配继续由应用选择。

2027-01-02 · [#397 已合入，#398](../development/pr-dependencies.md#2027-01-02-双板输入与外置应用) 复现三项现场验收会遇到的故障。CAN 停机最后一次观察到 Bus-Off 时保留故障和旧请求终态。P4 V1 不再跨长间隔续接请求。外置诊断任务在串口恢复可写前先检查进展期限，跨行和 tick 回绕同样适用。另在 `a10bbbe` 上完成 [MC02 正式 Robot 115200](../development/HARDWARE_ACCEPTANCE.md#a10bbbe-正式-robot-115200-输入) 四个窗口，离线延迟 500–502 ms，跨时钟计时差超过 30 ms。[UART、CAN 和 RS485](../development/BLOCKERS.md) 的剩余缺口分别验收。

2027-01-02 · [#396 已合入，#397](../development/pr-dependencies.md#2027-01-02-双板输入与外置应用) 缩短批量接收路径，锁内逐事件复查所有权。诊断任务改在取数后计算 DBUS 帧年龄，跨毫秒及回绕对照中 9 例的误判从 5 降至 0。另在冻结版 `a10bbbe` 上[验证真实帧错误与恢复](../development/HARDWARE_ACCEPTANCE.md#a10bbbe-真实帧错误与新流恢复)。MC02 115200 恢复正常，高速 Debug 额外恢复流触限一次。无真实 DBUS 或裁判设备结论。

2027-01-02 · [#395 已集成，#396 任务故障恢复](../development/pr-dependencies.md#2027-01-02-双板输入与外置应用)。原任务头在 Host、M4、M7 均缺少恢复声明。修复后任务消费者无需链接中断队列对象，保留旧头和首次恢复时刻。Host 228/228，双板外置控制台、Robot、INFRA 及 H7 高速 Robot 共 14/14。四份发送 HEX 与 #395、六份 Robot HEX 与 `a10bbbe` 逐字节一致。四份 INFRA 无旧版对照。[RA-03g 高速溢出试次](../development/HARDWARE_ACCEPTANCE.md#a10bbbe-高速接收与溢出恢复) 绑定现场版本，未计入 #396 实板结果。

2027-01-02 · [#393、#394](../development/pr-dependencies.md#2027-01-02-双板输入与外置应用) 已并入 `a10bbbe`。外置发送示例随后改用 BSP 轮询控制台指针，接收示例增加跨时钟回绕的事件年龄回归。Host 228/228，树外收发应用双板 Debug/Release 共 8/8，两个同口冲突配置均拒绝。新发送示例实板待验。`a10bbbe` 正式 Robot 的[MC02 高速板间实测](../development/HARDWARE_ACCEPTANCE.md#a10bbbe-正式-robot-高速输入)覆盖两档共四窗和两次 CRC 故障隔离，未见触限。[旧版 Debug 与插桩结果](../development/HARDWARE_ACCEPTANCE.md#同一版本的-debug-与插桩对照)单列。

2027-01-02 · [#390–#392](../development/pr-dependencies.md#2027-01-02-双板输入与外置应用) 把 MC02 P4 轮询接收、晚到 GAP 处理和公共逆运动学合入 `develop`。#392 的两套几何配置分别由树外任务与参考底盘调用。集成树 `d852198` 的 [CI](https://github.com/StKooofw/RM-EC/actions/runs/53233117051) 为 46/46，未推进 `main`。

2027-01-02 · [#391 MC02 高速实测](../development/HARDWARE_ACCEPTANCE.md#正式-robot-高速输入) 中，Release 板间 CRC 隔离与恢复通过。两窗连续输入发现一次 384 字节触限。后续缩短公共 RX 单槽临界区，保留 IRQ、GAP、时钟和控制预算。源码改进与本次已测镜像分别验收。

2027-01-01 · [#383](https://github.com/StKooofw/RM-EC/pull/383) 经独立技术复核，[push](https://github.com/StKooofw/RM-EC/actions/runs/53138857830) 与 [PR](https://github.com/StKooofw/RM-EC/actions/runs/53138863150) 在 `ab3cfb9ce5a31417a3ec5047a951a29f8886036e` 上各 46/46，同树合入 `ed3af524a0300ba3c2be0059634df2ab574a4b38`。[MC02 恢复](../development/HARDWARE_ACCEPTANCE.md#2027-01-01-mc02-原程序补写)后实测[两个方向的 UART 通信](../development/HARDWARE_ACCEPTANCE.md#2027-01-01-双板-uart-诊断收发)。反向 Release 暂停后复位运行出现额外前缀，改为入口核对后单次放行，3/3 收到预期记录。保留失败样本，示例说明已更正。

2027-01-01 · [#366 实板记录](../development/HARDWARE_ACCEPTANCE.md#2027-01-01-启动就绪与恢复中断)按候选运行与原程序恢复分别判定。[#382](https://github.com/StKooofw/RM-EC/pull/382) 已集成至 [e419ddb 软件候选](../development/project-status.md)。在该基线上，#14 轮询适配器丢失 GPIO 复用时仍可能报告字节进度。原版 Board C 和 MC02 裸机、RTOS 共三个 Host 用例复现，修复后 Host 226/226，双板外置诊断 4/4、MC02 裸机和 RTOS 诊断 4/4。独立复审另发现配置失败后 Board C 两个诊断入口遗留 UART 占用，已补清理和占用保护，传感器与 CAN 采集构建 4/4。全部 12 份固件已核对 ELF 重导 HEX。此时尚未开展新镜像实测，后续结果按上方具体配置判定。

2026-12-30 · [反向 UART 恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-30-反向-uart-恢复) 已完成并恢复原程序。#319 在故障实例仍占用 PWM 时拒绝重复申请，避免其他调用方释放资源。独立技术复审通过于 `9c3763026e1f14e64a21a0b3a69e96e7230cd611`，未登记 GitHub 正式 Review。[分支](https://github.com/StKooofw/RM-EC/actions/runs/52570632867)、[PR](https://github.com/StKooofw/RM-EC/actions/runs/52570641464)、[合入](https://github.com/StKooofw/RM-EC/actions/runs/52571975911) 各 46/46。

2026-12-29 · #314、#315 完成任务统计及模板接入。复核后更正 MC02 恢复记录的采集次数。最终补写前两遍，写后独立整区读回一遍。 [现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-29-mc02-robot-release-原程序恢复与持续运行)

2026-12-29 · #308 的 `517ab5b7372d4bf83392f6b58af9399d19a53e41` 经独立技术复审合入 `86ad10aa861b21213b5ef523c565de330771f9c9`，两树相同。三套 Host 夹具分别复现过期前缀拼接、静默时残帧不清理。修复后 Host 208/208，双板 Robot 与 MC02 高速配置 Debug/Release 六套通过，[push](https://github.com/StKooofw/RM-EC/actions/runs/52510048575) 和 [PR](https://github.com/StKooofw/RM-EC/actions/runs/52510060349) 各 46/46。[合并检查](https://github.com/StKooofw/RM-EC/actions/runs/52511749260)单列。无新增实板结论。

2026-12-29 · #307 实现 `b43e1579e0f73e8af06dab797c0757fcc4e74059`。首次重获端口时共享时钟仍有偏离，原逻辑将 NOT_SUPPORTED 当作永久错误，115200 和 921600 在第二次恢复断言均失败。记录本次启动是否成功，已运行端口沿用 100 ms 间隔，首次配置不支持仍不重试。Host 208/208，双板 Robot 及 MC02 921600 Debug/Release 共 6 套通过。板端待测。原镜像补写中断与此代码无关，见[现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-29-mc02-免擦除恢复中断)。

2026-12-29 · #14 基线 a26a55a。Host 保持 REACK 与时钟门控有效，仅切换 D2CCIP2R 的本组选择，修复前 IRQ 仍开启。sample_rx 复用 BSP 掩码，另一组改变仍可收数，不改写共享选择。MC02 Robot 普通与 921600 两种配置 Debug/Release 均通过，未实测。

2026-12-29 · 6827913 外置示例在 Board C 验证[反馈过期边界](../development/HARDWARE_ACCEPTANCE.md#2026-12-29-board-c-反馈过期边界)，两版均实测 49 tick 接受、50 tick 拒绝，原程序已恢复。

2026-12-29 · 61a9df7 外置示例完成[Board C 电机反馈年龄](../development/HARDWARE_ACCEPTANCE.md#2026-12-29-board-c-电机反馈年龄)实测。两版各三轮均为 58 ms，停止及释放成功，原程序均已恢复。

2026-12-29 · 37b4d24 上复核 #296–298。Board C CAN1 静默失钟采用真实门控，启动异常采用外置注入。Debug/Release 均已恢复，见[板内实测](../development/HARDWARE_ACCEPTANCE.md#2026-12-29-board-c-can1-静默失钟)。

2026-12-29 · [#299](https://github.com/StKooofw/RM-EC/pull/299) 基线 63956a5。Host 跨回绕注入 125 ms，原实现计入过期首帧且可在无新数据时使能。3ed710b 改用采集起点，Board C 首测发现解除延迟后集中补采。54c1c8d 跳过过期周期，Host 208/208，双板外置正常及注入构建各 4/4，独立技术复审通过。[板端证据](../development/HARDWARE_ACCEPTANCE.md#2026-12-29-adc-采集延迟与-pwm-失能)。

2026-12-29 · #15 换用新的 CAN 实例后，Board C 在 APB1 频率不符、MC02 在 HSE 未就绪时均可能沿用上次启动标志，误改 PD1 并拒绝释放。ed17751 两个 Host 后端均复现。c28d580 在每次启动前清标志，开钟后仍执行原隔离流程。Host 207/207，双板 Robot、CAN 台架、外置内环回与 C 板内部测试 Debug/Release 共 14 个构建成功。证据在 H:/rm27/worktrees/RM-EC/out/can-reclaim-ed17751/。未操作实板。

2026-12-29 · #15 在 02f35c9 上注入 HAL_CAN_Start / HAL_FDCAN_Start 失败，两板均在 tx_touched && tx_isolated 断言失败。1706f32 修复并覆盖重启提前失败、再启动和 RX-only 引脚所有权。Host 207/207，双板 Robot、CAN bench、外置电机内环回及 C 板内部测试 Debug/Release 共 14 个构建通过。证据目录 H:/rm27/worktrees/RM-EC/out/can-start-02f35c9/。未作实板故障注入。

2026-12-29 · #14 C 板发送、MC02 接收 Debug 实测 60 ms 消费暂停。56,320 B 中交付 55,808 B，记录丢弃 512 B，后续 22 B 帧有效。两板恢复后换向，MC02 写入首块错帧，另案核对。[原始记录索引](../development/HARDWARE_ACCEPTANCE.md#2026-12-29-uart-115200-恢复试次)

2026-12-29 · L6 传感器示例的 ADC 启动错误原先只写入观测值，监控任务一直等待首样本。现用临界区传递持久的启动失败标志，由 PWM 所有者处理故障。保留转换失败后的恢复与重新使能流程。

2026-12-29 · #16 在 H723 替身中保留 RXNE 和 0x41，令 PD4 为高。原同步接收在 RX-only 与 Echo 都返回成功，修复后返回硬件错误，调用者字节保留 0x93。端口重新启动后仅接收新字节。异步接收和先推进发送两种顺序均验证未装载请求按原票据报告 TX_FAULT。首字节保护修复前同步与异步两例失败，修复后 Host 204/204，保留在途高电平和尾部释放超时覆盖。#14 组合树 `56fa489` 另测 C 板 DBUS 单独丢失 IDLEIE，重启一次，裁判端零次。

2026-12-29 · #14 在已上线的双路输入完成解析后，关闭 DBUS 中断和裁判串口 APB 时钟，不注入后续 IRQ。旧版仍发布输入。现于提交前用零容量读取触发硬件检查，再核对代次。Board C、MC02 默认及 921600 的 Host 替身均验证撤销、失能、双路重启和新到帧留给下一周期。

2026-12-29 · #14 双板外置 UART 诊断应用在写完后原本持续占用 USART，MC02 还持有 TIM5。现在写入成功或失败都收尾，初始化冲突不释放其他所有者的端口。Host 覆盖延迟释放、持续 BUSY、启动失败和传输异常。真实接收文本仍需与发送端记录核对。

2026-12-28 · #14 在 `5630df7` 保留方向使能和数据就绪位，清除硬件应答位。H723 裸机和 RTOS 的同步发送均未拒绝字节，异步 USART1 接收中断未隔离。同步路径现按方向核验应答，异步 USART1 / UART5 在中断和前台检查 REACK，失败时报告硬件间断。此前双板 115200 实测不覆盖此变更，线侧持续吞吐与故障注入仍待测。

2026-12-28 · #15 在 `94f4451` 的两个 HAL 替身中关闭 CAN 门控并保留发送完成标志，两板均未报告硬件错误。修复后检查发送终态、TX 隔离、停机失败时保留占用和重启后清空旧帧。仅验证软件路径。

#285 的独立技术复审在合入后完成。提交 `bf7f52e` 与 `94f4451` 同树 `67b839f5fd1fa9a6a3262b9b8343b6f92678163d`。复核启动测试 6/6、隔离宏替身 4/4 及 Board C 11 组构建摘要。宏替身复用 Topic 回调，未运行 INFRA 或 BMI088 任务体。真实抢占、HAL tick 精度和独立 V1 首次派发仍待测。

2026-12-27 · #17 的 Host 启动替身在 `5da4bda` 复现诊断首次让出时 TIM7 UIE=0、延时 21 tick。注入回调成功后跳过暂停自检，普通 RTOS 保留对照。启动回归 6/6，另用 INFRA、BMI088 隔离宏分别运行回调成功和失败替身。实板启动时序待采集。

2026-12-27 · #281 默认裸机配置与 #282 USART1/TIM5 所有权合至 [07c9e45](https://github.com/StKooofw/RM-EC/commit/07c9e459dde5066e32439b4a3494567222794629)，干净复建 Host 203/203、ARM 16/16，另有裸机和外置应用各 4/4。#283 诊断停滞保护合至 [fffae61](https://github.com/StKooofw/RM-EC/actions/runs/52126039367)，#284 P4 高有效 DE 检查合至 [5da4bda](https://github.com/StKooofw/RM-EC/actions/runs/52128516493)。后两项独立技术复审通过，合入 CI 各 46/46。实板注入未测。

2026-12-27 · [双板 UART 115200 分方向实测](../development/HARDWARE_ACCEPTANCE.md#2026-12-27-双板-uart-互连) Debug/Release 4/4。MC02 Release 24 字节短写由 #279 修复，保留 Debug 一次计时超限。#277 P4 使能保护、#278 异步中断失效隔离为软件验证。

2026-12-27 · #273、#275 [双板 CAN 标准 ID 实测](../development/HARDWARE_ACCEPTANCE.md#2026-12-27-双板-can-标准-id-过滤)完成 4 个 Flash 工况、12 次发送与 36 份报告独立复核。#275 合入 `fb07209`，push、PR、合入各 42/42，异常 DLC 仅有软件证据。

2026-12-27 · #274 `64b8151` 修复 L6 内环回出队时重置反馈年龄，50 ms 延迟负例由失败转通过。独立技术复审通过，合入 `0affd5f`，push、PR、develop、候选 CI 各 42/42。源码包 SHA-256 `e72d35f05c0c31c391b951a3705703f33440a19b02d5c99e9d43a0458862f053`，干净复建 Host 203/203、ARM 16/16、外置示例 4/4。独立换手未完成。

2026-12-27 · [#270 双板 FIFO](../development/HARDWARE_ACCEPTANCE.md#2026-12-27-双板-can-fifo) 排除首轮跨发布读数，补测 4/4，独立核对 12 份活动期一致快照。

2026-12-27 · [#268 双板 CAN 互联](../development/HARDWARE_ACCEPTANCE.md#2026-12-27-双板-can-互联)完成 12 试次。原镜像恢复并核对，MC02 无应答终态保留为 UNCONFIRMED。

2026-12-26 · #16 [P4 接收启动顺序](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-p4-接收启动顺序)在异步 Flash 实测中消除了无对端时观察到的 RXNE，24 项终态重启通过。V1 双配置 Flash 另完成 24 次启停及互斥检查，真实对端仍待测。

2026-12-26 · 阶段 5 [MC02 P4 发送终态 Flash 验证](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-p4-发送终态-flash-验证)完成 24 个场景和重启。#16 对端和方向波形待测。

2026-12-26 · 阶段 5 [标准 Robot 静默 Flash 故障恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-robot-静默-flash-故障恢复)覆盖双板 Debug/Release，双串口 12 个注入场景、CAN 12 次初始化恢复。#14、#15 线侧验收仍缺对端。

2026-12-26 · 阶段 4 L6 [公共电机服务与 CAN 内环回](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-电机内环回从-flash-启动)在 9845c07 双板 Flash Debug/Release 完成 12 轮反馈及超时失能。#15 真实对端独立验收。

2026-12-26 · 阶段 4 L6 双任务外置应用已完成[双板 Debug/Release Flash 启动](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-topic-与-daemon-从-flash-启动)，34 次完整超时恢复，原镜像已恢复。独立换手仍待本人操作。

2026-12-26 · L6 sensor_guard [ADC 转换失败保护](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-adc-转换失败保护)（15bef68）双板 Debug/Release Flash 实测通过，12 次恢复均须重新使能，4 次 PWM 故障锁定。原镜像均已恢复，外部波形与负载待测。

2026-12-26，b12eb97 将 DMA 入口的 SPI2 失钟从不支持改为可恢复硬件故障。ClangCL 负控复现，修复后通过。[MC02 DMA 失钟恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-mc02-dma-失钟恢复)共 6/6，成对快照 32/32。

2026-12-26，21eaadc 修复 Board C SPI1 失钟仍报告清理成功的问题。Host 负控先失败，修复后 SPI 和 BMI088 相关测试 22/22。[BMI088 失钟恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-bmi088-失钟恢复)覆盖真实板载传感器。

2026-12-26，982db3a 修复[运行中 PWM 失效](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-运行中-pwm-失效)后仍保留许可的问题。Host 定向用例先失败后通过，双板四套 SRAM 实测后已恢复。

2026-12-26，989c277 修复[PWM 输出路径失效](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-pwm-输出路径失效)误报。Board C Host 负控复现，修复后 Host 202/202，四套 ARM 通过。MC02 和 Board C 各 12/12，Board C 基线错帧后已分段取回结果并确认恢复。

2026-12-26，8fb7ba4 完成[双板电机示例内环回](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-双板电机示例内环回)，Debug 与 Release 合计 12 轮，已恢复两板原程序。

2026-12-26，8fb7ba4 在 MC02 上完成[P4 异步发送终态与重启](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-p4-异步发送终态与重启)，Debug、Release 各 12 个场景，均恢复原 Robot。

2026-12-26，284019d 修复[P4 发送失效保护](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-p4-发送失效保护)。V1 和异步两项 Host 负控复现，修复后 Host 202/202，实板 12/12，原程序恢复。

2026-12-26，0367d62 的[Robot CAN 自动恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-robot-can-自动恢复)通过 12 次注入及 64 组后续采样，已恢复两板原程序。

2026-12-26，0367d62 的[Robot 双串口自动恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-robot-双串口自动恢复)通过 18 个故障场景和 96 组后续采样。MC02 921600 Release 首轮错帧另计失败，完整补测通过，原程序均已恢复。

2026-12-26，3a94b41 在取首个接收事件前检查硬件状态。两板 Host 旧版失败，修复后 202/202。[双板 SRAM 实测](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-无中断时读取接收队列)确认故障、释放与重启，MC02 首轮错帧单列。

2026-12-26，77ebace 的双板异步 UART 中断丢失回归由两例失败转为通过，Host 202/202。双板 SRAM Release 各一次故障注入并恢复原程序，见[实测](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-异步-uart-接收中断丢失)。

2026-12-26，fcfa670 的四套 SRAM Robot 完成[32 位请求补测](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-静默模式清除使能请求)，8 次清除，后续 64 组静默失能。两板原程序已恢复。

2026-12-26，#248 合入 0952059，组合 Host 202/202。[双板 Topic 运行恢复](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-双板-topic-运行恢复)捕获 40 次完整恢复，249/256 组双读一致，两板均已恢复原程序。

2026-12-26，#245 合入 18fe718，#246 合入 fcfa670，主线构建各 42/42。后者双板 Robot 在 SRAM 中完成四套静默启动，64 组均保持失能。Board C 首轮读回错误与采样字段宽度限制见[实测记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-26-双板-robot-静默启动)。

2026-12-26，5a29dcf 在 MC02 异步接收中检查时间基准。两个 Robot 配置在旧实现均未进入 FAULTED，修复后含 Board C 对照的相关回归 30/30，MC02 Robot 默认与 921600 Debug/Release 4/4。独立技术复核通过。

2026-12-26，b03bf49 修复残留 RXNE 被接收。两板 Host 定向先失败后通过，双板 RTOS Debug/Release 外置应用构建通过，合入 #243 基线后相关回归 27/27。

2026-12-25，3ce00d6 拒绝 UART 失去方向后的字节传输，8e42f20 修复失效状态下释放与重配置。两轮 Host 定向均由 3 项失败到 3/3 通过，关联回归 27/27。外置应用双板 ARM Debug/Release 4/4。

2026-12-25，c19f480 新增[电机反馈示例](../development/HARDWARE_ACCEPTANCE.md#2026-12-25-公共输入与电机反馈)。Host 3/3 覆盖正常退出、未完成发送的终态领取和隔离失败保留所有权。双板 ARM Debug/Release 4/4。

2026-12-25，9b127f3 修复[ADC 短暂停](../development/HARDWARE_ACCEPTANCE.md#2026-12-25-adc-短暂停与使能)仍接受启动请求。Host 先失败后 2/2，外置应用双板 Debug/Release 4/4。

2026-12-25，6346e14 修复[CAN 意外初始化](../development/HARDWARE_ACCEPTANCE.md#2026-12-25-can-意外进入初始化模式)误报运行中。双板各 3/3，Host 定向 44/44，双板 Robot Debug/Release 构建 4/4。

2026-12-25，[CAN1 内部环回与发送确认](../development/HARDWARE_ACCEPTANCE.md#2026-12-25-can1-内部环回与发送确认)后核查 L6，发现收割迟到结果会掩盖每组 20 ms 超时。96f9b36 在刷新前核对确认时限，安全帧分组重新确认。Host 定向 32/32、双板 Robot Debug/Release 4/4。

2026-12-25，9a0ca19 修复 [Topic 到期失能](../development/HARDWARE_ACCEPTANCE.md#2026-12-25-topic-到期失能)。Host 复现第 99 tick 空通知重新等待 100 tick，修复后仅等 1 tick，已超期直接检查。双板外置 Debug/Release 构建通过。

2026-12-24，[P4 失效实测](../development/HARDWARE_ACCEPTANCE.md#2026-12-24-p4-接收器丢失与双板-uart-故障注入)发现 REACK 消失后仍交付数据。a2a2988 在消费 RX 及装载 TX 前隔离故障，保留票据和最后可信发送前缀，Release SRAM 复测通过。

## 2026-12-24 #234 双板组合应用

Board C 两套停核窗口各通过 7 项，独立算法应用验证 499/500 ms 边界。MC02 两套通过 AXI SRAM 运行及原镜像恢复，三次 S0 全区匹配。[实测范围](../development/HARDWARE_ACCEPTANCE.md#2026-12-24-双板倾角失效修复实测)

## 2026-12-24 双板组合应用

#232 集成后从 6fc0eb2 源码包复建。双板 Robot + BMI088 Debug/Release 各观察 12 组。MC02 Release 回退中断后补写缺失尾段，完整读回再复位，16/16 组恢复运行。[范围与异常记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-24-pid-降额与组合应用)

## 2026-12-24 MC02 双接收口

外置应用 `0b0e2d0f` 完成 6 个观察点及原镜像回退。候选 `dc38525` 干净复建相同 HEX。[共存实测](../development/HARDWARE_ACCEPTANCE.md#2026-12-24-mc02-uart5-与-p4-接收共存)

## 2026-12-24 外置应用换手演练

源码包 `0423315`，外置源 `8c22db25`，双板四配置实测。[实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-24-双板外置应用-20-ms)

## 2026-12-24 MC02 缓存开启实测

#228 合入 `0a69c51`。独立台架 `a55bc1a` 完成两次 S0 写入及恢复。普通 H723 BMI088 Debug HEX 保持不变。[原始结果与限制](../development/HARDWARE_ACCEPTANCE.md#2026-12-24-mc02-dma-开启缓存)

## 2026-12-15 DMA 发布快照

MC02 原实时结构跨周期读取会混入不同代次。`6d82e83` 在 DMA 示例中按请求保存一次发布，实时采样继续。Debug/Release 共 32 组一致，原镜像已恢复。 [实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-15-mc02-dma-不停机快照)

## 2026-12-15 双板首样本检查

旧示例会在首次收到 ADC 数据时执行预先排队的请求。修复后两板在生产任务首次进入时注入请求，均保持关闭至下一次显式使能。两板已回退。 [实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-15-首个-adc-样本与提前使能)

## 2026-12-15 MC02 DMA 复测

两种采样方式各有一次会话因错帧中断，两份日志各记录两条命令不匹配。完整 S0 与候选一致，运行 PARTIAL。回退前只读连接失败，重连后逆序和正序各完成整扇区核验。原镜像恢复通过，Robot 运行 16/16。双板整扇区读取增加 Horco 序列号检查，防止误选另一块板。 [现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-15-mc02-dma-release-复测)

## 2026-12-15 PR #224 双板 SPI ID 实板闭环

PR #224 的 `852720b1a15c38947560e96bb26d65d2c2d3cc0e` 已合入 `develop` 的 `860e70228ec36cab40ef15794db4df833d75e69f`，合并 Actions 41/41。Host CTest 195/195，双板 RTOS Debug/Release ARM 4/4。Release 外置 SPI ID 候选在 Board C 与 DM-MC02 均完成写前双读、HEX Verify、32/32 次 `0x0f` 读取、tick 推进和零核心故障检查。两板随后恢复原镜像并通过完整读回。Board C 核心运行且 SysTick 变化，MC02 16 组 Robot 静默检查通过。 [集中验收](../development/HARDWARE_ACCEPTANCE.md#2026-12-15-pr-224-双板-spi-资源所有权实板验收)

## 2026-12-14 DM-MC02 当前 DMA 候选与回退

`fc9fc11` DMA Release Verify 和完整 S0 读回通过，运行采样因 Horco 错帧为 PARTIAL。恢复前用独立的 16 KiB 窗口正序和逆序完成两份整扇区比较。原镜像已 Verify、完整读回匹配并恢复运行 16/16。 [实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-14-dm-mc02-当前-dma-release-与原镜像恢复)

## 2026-12-14 当前 RC 的 ADC Topic PWM 运行验收

`fc9fc11` 包含双板 ADC 超时恢复修复。本轮两板当前外置 Release 各完成七个安全链检查点，确认超时失能、旧请求清除、新数据恢复后保持失能及独立重新使能。原镜像完整恢复。MC02 写前一次读回出现局部差异，已保留原始文件，新的单包双读全 S0 一致后才开始候选写入，来源仍 UNKNOWN。 [实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-14-rc-fc9fc11-adc-topic-pwm-安全链)

## 2026-12-14 RC fc9fc11 双板实板和集中交付

当前 Robot＋BMI088 Debug/Release 四套实际烧录并运行。两板各配置均通过 12 组静默、零输出、无核心故障检查，板载 IMU 数据和任务计数持续推进。两板原镜像全扇区恢复。精确源码包空目录复建 Host 194/194、标准及组合 ARM 16/16，另有专项和外置应用 ARM 50/50。#14–#16 的 11 份候选和配对符号与本 RC 构建作逐字节核对。 [实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-14-rc-fc9fc11-双板-robot-与-bmi088)

## 2026-12-14 双板外置通信示例实板

PR #201 的双板 UART RX Debug/Release 实测正常生命周期和原镜像回退。`develop` `80f781fb42e89c228fbfaae1d031ed2c16c4a485` 的 MC02 P4 RS485 Release 实测 RX-only 启停，释放后 DE 为低，USART2 时钟关闭。 [现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-14-双板外置-uart-rx-与-dm-mc02-p4-rs485-启停)

## 2026-12-14 Board C INFRA 实板故障链

RC `5a46dad` 的 Board C INFRA Release 已验证计算负载引发超预算、撤负载后计数停止增长、TIM7 ISR 积压清空后记录恢复，以及一次真实 IWDG 复位后诊断任务恢复。原 S0 已完整恢复。 [现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-14-board-c-rc-5a46dad-诊断负载isr-积压与看门狗复位)

## 2026-12-14 DM-MC02 INFRA 诊断负载

同 RC 的 DM-MC02 INFRA Release 验证了任务超预算与撤除负载后的稳定恢复，并在 TIM23 ISR 注入停止后确认积压排空、故障恢复计数推进。原镜像完整恢复。 [MC02 现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-14-dm-mc02-rc-5a46dad-诊断负载与-isr-积压)

## 2026-12-14 DM-MC02 IWDG 实板复位

当前 RC `5a46dad` 的 INFRA Release 在一次明确注入后观察到 `IWDG1RSTF`，系统自动重启且诊断任务继续推进。原镜像已完整恢复。 [现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-14-dm-mc02-rc-5a46dad-独立看门狗复位与诊断恢复)

## 2026-12-14 Board C 当前候选 Robot BMI088

`5a46dad` 的 Robot＋BMI088 Debug/Release 均完成 Flash 启动、整 S0–S2 对账及各 12/12 组静默运行快照。两次试次分别回退，完整读回与写前镜像一致，复位后核心运行且故障寄存器为零。 [现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-14-board-c-rc-5a46dad-robot-bmi088-debugrelease-实板复验)

## 2026-12-14 DM-MC02 RC Release 运行与回退

`5a46dad544eb0301681f8e62a43d09e1158c5430` 的 Robot＋BMI088 Release 完成 S0 写前双读、HEX Verify、写后两次整 S0 对账以及 12/12 非停机快照。试次结束恢复驻板原镜像，Verify、独立整 S0 对账、复位及 16/16 组运行采样通过。Debug 复建 HEX 与已测镜像逐字节一致。 [板端证据](../development/HARDWARE_ACCEPTANCE.md#2026-12-14-dm-mc02-rc-5a46dad-robot-bmi088-release-与回退)

## 2026-12-13 DM-MC02 SPI2 Release 复位时序修复

旧 DMA Release 从 Flash 启动后在 SPI2 配置读回阶段失败。通过同镜像复位后断点对照定位到首笔 CFG1 写入。修复源码 `a4fe4db4b588446eabbbc43bd4ce4f341183a290` 通过 Host DMA 专项、ARM Debug/Release，Release 三次无断点实板启动均得到稳定新鲜样本。原镜像已完整恢复并验证运行。 [现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-13-dm-mc02-spi2-dma-release-复位时序复验)

## 2026-12-11 Board C 外置应用公共输入组件

`8d423a4714446422a4f92b4cb1265992db566a46` 的 Board C Release 在实际 RTOS 任务中调用公共 DBUS、裁判和 PID，5/5 组非停机样本达到预期。使用固件内置输入向量，真实通信和物理输出仍待验。原镜像回退、完整 S0 读回和复位通过。 [现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-11-board-c-外置-l6-公共输入组件)

## 2026-12-11 双板外置 L6 I2C 启停实测

`03260e5167d87a138ed944be55f7c4a598d9cd4e` 的 Board C I2C3 Release 和 DM-MC02 I2C1 Release 各取得 5/5 组正常的初始化、释放及 RTOS 运行观察。两板原镜像均经完整扇区读回验证后恢复运行。线侧传输和故障恢复待验。 [现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-11-双板外置-l6-i2c-启停)

## 2026-12-11 双板 L6 现场执行

PR #168 `dbe1fa55fee039b64d1ae4de7d69701000630c53` 的双板 Debug/Release 均完成板端启动、周期发布、11 轮合成输入超时与显式恢复。RC `8335026` 的双板标准 Robot Debug/Release 静默启动已采证。Board C 首次同名镜像误写 S2、DM-MC02 首次回退时 Horco 失联均已保留为失败试次，两板原镜像已完整读回验证并恢复运行。Board C 外置 L6 应用 `49d1246` Release 另取得实际 BMI088 采样推进和新鲜度证据，并恢复原镜像。各试次的镜像哈希、限制与原始路径见[集中验收](../development/HARDWARE_ACCEPTANCE.md#2026-12-11-双板-l6-周期应用运行及恢复)。

## 2026-12-11 Robot 活动 deadline 故障摘要

Host 集成测试表明 Robot deadline fault 在 1000 ms 限频窗口中重复发生时，首次故障行已输出，slot 继续累计 `first_ms`、`last_ms` 和 `count`；但恢复分支只输出 `recover` 事件，最终次数和末次故障时刻没有进入诊断 UART 记录。`record_recovery()` 现于多次故障 episode 恢复时先输出最终六字段汇总，再输出恢复事件。首次只发生一次的记录保持原有输出顺序和数量。集成回归验证了恢复行内容、时间戳、计数以及 summary-before-recover 顺序。

实现分支 `codex/robot-diagnostic-recovery-summary` 从远端 `develop` `5b60e91458a1a5f8153419b25c6ace1184ca678a` 创建。Host CTest **184/184**。Board C 与 DM-MC02 Robot Debug/Release System Core prelink/postlink **4/4**；四份 ELF/MAP/HEX 已生成且无构建警告。该工作只影响通用 Robot 诊断输出及 Host 集成测试，不改变公共 API、任务调度、控制输出、固件存储布局或硬件外设绑定。实板故障日志导出 **NOT TESTED**。

## 2026-12-10 develop `ff268f5` 精确源码包复建

当前远端 `develop` `ff268f527799ede79ef214f540b9319da2c0d3b6` 的源码包 `RM-EC-develop-ff268f5.zip` 已通过 `tools/team/release.py verify --check-commit`。归档含 533 个源码文件和 manifest，共 534 项，ZIP SHA-256 `b2ea487e78667856aa9117818545fe575bd0228683d4f3d620dfc9d775427abe`。H 盘空目录复建 Host CTest 184/184，标准双板 ARM 10/10，Robot/BMI088 Debug/Release 与 Release 符号配置 6/6。16 个 ELF/MAP/HEX 通过 System Core prelink/postlink 和 ELF 重导 HEX 对账，构建警告为 0。归档、空目录和日志位于 `H:\rm27\worktrees\RM-EC\out\rebuild-source-ff268f5\`。该记录为当前 develop 的 **SOFTWARE VERIFIED** 证据，尚未 **RELEASED**，也不提升实板状态。

## 2026-12-10 develop `4ceeee4` 固定源码包复建

远端 `develop` `4ceeee4da261bfd8d25e2fbe2c8da770f5fcefb1` 的源码包 `RM-EC-develop-4ceeee4.zip` 已按提交对象生成并通过 `tools/team/release.py verify --check-commit`。包内 533 个源码文件加 manifest 共 534 项，ZIP SHA-256 `24aa315938f355a23fff8d0490f77b6f1515d91452679940822846716cda06c3`。H 盘空目录复建 Host CTest 184/184，标准双板 ARM 10/10，Robot/BMI088 双板 Debug/Release 与 Release 符号配置 6/6。合计 16 个 ELF/MAP/HEX 均生成，System Core prelink/postlink 检查通过，HEX 与 ELF 重导一致，构建日志未发现警告。归档、空目录和日志位于 `H:\rm27\worktrees\RM-EC\out\rebuild-source-4ceeee4\`。本记录为 **SOFTWARE VERIFIED**，不表示实板验收、独立审查或正式发布。

## 2026-12-10 远端基线与 CMSIS-DAP 换线复测核对

实时远端 `main` 为 `93ec76f6d7b449d34475d98623d6636725d0ed80`，`develop` 为 `c2d56111d972ca4684504f4859f93ba795564100`，develop Actions 48529056269 成功 41/41。PR #138 只更新项目台账中的 develop SHA 行，当前 L6 runtime 源码与 Host 回归仍存在于 develop。

唯一开放 PR #134 为草稿，当前 head `a804adb966c803a9f8364d552e124ba5c07a3099`，base SHA `d3247c5b8d3628e93592ad660337ae139936704c`，Actions 48538276192 成功 41/41，GitHub merge state 为 DIRTY。MC02 Horco 序列号 `0340448332`、数据线更换后，零工作区、HID、250 kHz 的五个独立 halt/采样/resume 会话共 50/50 轮通过，RTOS/Robot 计数推进、CFSR/HFSR 为零。早先同类错帧仍被复现，故本次不判定根因修复。原始日志与 SHA-256 索引位于 H 盘 `out/cmsis-dap-investigation-20261210/`。未执行 Flash 写入、擦除、Verify 或复位。

## 2026-12-10 develop `c2d5611` 固定源码包复建

源码包 `RM-EC-develop-c2d5611.zip` 精确绑定 Git 提交 `c2d56111d972ca4684504f4859f93ba795564100`。包内 533 个源码文件与 `RMEC-MANIFEST.json` 共 534 个成员，ZIP SHA-256 为 `cf13f9a1c2c06a99d91b89ddb9aa4c8c6bf69db3a117e6bfd37a8d9ea7c9b23`，manifest SHA-256 为 `2b740e59fe90d5a770a3bd778973c81615d1bd98e442dfbe9cca042b4f19c684`。在 H 盘全新目录经仓库 `tools/team/release.py verify --check-commit` 复建，Host CTest 184/184，标准双板 ARM 10/10。所有构建的 System Core prelink/postlink 检查通过，十份构建均生成 ELF/MAP/HEX 且通过 ELF 重导 HEX 对账。工具链为 MSVC 19.44.35223.0、GNU Arm 13.3.1 和 FreeRTOS 11.3.3。30 个产物的 SHA-256 索引及复建摘要位于 `out/team/rebuild-c2d5611/`，构建和依赖树在 H 盘 `H:\rm27\outputs\rmec-source-rebuild-c2d5611-msvc/`。此证据达到该提交的 **SOFTWARE VERIFIED**，不表示实板功能或正式发布通过。

## 2026-12-10 Issue #18 关闭与 MC02 Topic/Daemon 实板验证

GitHub Issue [#18](https://github.com/StKooofw/RM-EC/issues/18) 已于 2026-12-09 22:35:19 UTC 关闭。最终说明确认 Horco 为主用工具、ST-LINK 为备用，取消额外独立有线探针要求，历史备份和恢复材料继续保留。关闭 Issue 不会把尚未执行的实板项目升级为 PASS。

远端 `develop` `979a11dbfd4776182532ef697893c1106048e01f` 上重新构建 MC02 Topic/Daemon Debug/Release。Horco `0340448332`、FW 2.1.0、250 kHz，OpenOCD xPack `0.12.0+dev-02228-ge5888bda3-dirty`。只写 Sector 0。Debug HEX Verify 12,804 B、Release 15,456 B 均通过。两次独立的写后完整 S0 读取分别与候选 131,072 B 预期逐字节一致。Debug 与 Release 的 ELF/MAP/HEX SHA、整扇区读回和运行结果见[硬件验收记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-10-mc02-topicdaemon-debugrelease-实板试次)及 H 盘 `out/team/mc02-topic-develop-979a11db-20261210/`。两配置均观察到两个消费者读到 11、Topic 状态转为 STALE、恢复到 29，错误计数为零，完成标志为 1。结果 **PASS WITH CONDITIONS**，本轮沿用 2026-12-08 的 3.29 V 供电记录，未重新测量。

Issue #18 关闭后，既有日志中带日期的 BLOCKED 结论保留为当时状态。当前状态以项目台账及本节为准。

## 2026-12-10 MC02 Robot Debug 启动与 Release 写入异常

在独立工作树以 `develop` `979a11dbfd4776182532ef697893c1106048e01f` 构建 `dmmc02-robot-debug` / `dmmc02-robot-release`。Host CTest **183/183**，MSVC `19.44.35223.0`。两板 Robot ARM 构建中的 MC02 Debug 和 Release 均通过编译、六层依赖检查及 post-link gate。完整 ELF/MAP/HEX SHA 和日志路径见[硬件验收](../development/HARDWARE_ACCEPTANCE.md#2026-12-10-mc02-robot-debugrelease-启动试次)。

Debug 镜像仅写 Sector 0，`verify_image` 34,509 B 通过，独立 131,072 B 整扇区读回与候选预期一致。复位运行后，Robot 任务推进 383 周期，stack high-water 370 words，CAN 为 RUNNING/SILENT、RX overrun 为零。无 DBUS/referee 对端时，机器人保持 WAITING、inhibit 且 arm=0。referee RX 的 58 个 gap 和末次 framing reason 与零分类计数不一致，登记 UNKNOWN，需真实输入和独立仪器条件下复核。

Release 写前双读匹配 Debug Robot 镜像。完成身份、容量、保护检查后只擦 Sector 0。OpenOCD 在 Flash algorithm 阶段报 `cannot read IDR` 和写入错误，Verify 未运行。之后只读重连和 Horco USB 重新枚举后只读均在 `CMD_INFO` 失败，未继续写入。故当前 Flash S0 内容及核心状态 UNKNOWN，Release 实板 **NOT TESTED**，具体恢复工作包 **BLOCKED** 于 Horco 只读链路失效。完整现场包 `mc02-robot-field-979a11db-r1.zip` SHA-256 `73efd8fb4b936a3d5390d6d8fd5a96beebf2ddcc6735231c71436db40cea18ab`，解包后 35 项清单哈希均已复算通过。该异常不改变 Issue #18 CLOSED 状态，也不阻断不依赖该 Flash 操作的软件开发。

## 2026-12-09 双板 Flash 扇区离线预检

PR [#121](https://github.com/StKooofw/RM-EC/pull/121) 合入 `develop` 的 merge SHA `b75f302e578141f30024f9fa987a8e4367f363ef`。功能提交 `90d69afd543696f3cafde51f3a4bb1e656f6198d` 新增 `tests/diagnostics/ra03g/firmware_images.py`，在离线核对可信完整扇区与两次独立读取逐字节相等后，按 HEX 生成写后完整扇区预期及原扇区恢复件。涵盖 F407 与 H723 擦除布局。新增正反向用例后工程 Python 测试 87/87，历史 Board C/DM-MC02 Debug/Release 镜像扇区预检回放 4/4。PR 和 push 同 head Actions 各 41/41，合并 SHA 的 develop Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48318588300)。该离线工具本身不连接硬件或烧录；本次 MC02 实板流程另见 2026-12-10 记录。

PR [#122](https://github.com/StKooofw/RM-EC/pull/122) 登记了 Topic/Daemon 双任务参考应用现场包，#123/#124 按当时集成状态修订记录，#125 将源码包复建证据纳入当前 develop。现场执行改用 `003c171` r3 包。四项板端运行仍 **NOT TESTED**；MC02 两项准入 **BLOCKED**；Board C 可独立执行且仍 **NOT TESTED**。

## 2026-12-09 `develop` 4ed1fa9 源码包独立复建

远端 `develop` 固定提交 `4ed1fa9ac9894456896ee5e0d8f532c8be68a81d`，`main` 为 `93ec76f6d7b449d34475d98623d6636725d0ed80`。按固定提交打包源码 529 项，包 SHA-256 `97e19a482c685dc307a51efb149af947118f7c942f2c116574e14b60555edf91`，提交绑定、文件集合和摘要校验通过。复建在 H 盘空目录完成，Host CTest 183/183，标准双板 ARM 10/10，30 份 ELF/MAP/HEX 产物均生成并单独记录 SHA-256。固定 SHA 的 GitHub Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48256698895) 成功。复建包、CTest 原始日志、产物哈希表和摘要位于 H 盘仓库 `out/team/rebuild-4ed1fa9/`。

初次从 C 盘工作树启动复建时没有 Visual Studio 编译器环境，Host 配置失败且未产生构建产物。随后将复建工作放到 H 盘，并在 Visual Studio 2022 Developer 环境中从头完成。该软件复建不构成实板验收或正式发布。当前 Board C/DM-MC02 实板状态继续按集中验收表记录。

## 2026-12-10 PR #127 现场包说明纠偏集成

PR #127 的 head `38ad2502f52ea05c678c56f7d5a70f892641d30d` 以 merge commit `e528724e870afb0ba7725442c4c767b4dc7c929b` 进入 `develop`。Push Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48368545936)、PR Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48368659448) 和合并后 `develop` Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48370129812) 均绑定对应准确 SHA。变更仅更新项目状态、现场验收和执行记录，并将 r5 外层 ZIP 与内层固定源码 ZIP 的解包步骤分开。r5 候选仍绑定源码 `4ca7d1b544d7295d0deff9aa1fc443d64d767b52`，不含新固件。Board C 实测 NOT TESTED，DM-MC02 写入按 Issue #18 保持 BLOCKED。
## 2026-12-10 PR #128 依赖台账与 PR #3 门禁说明集成

PR #128 的 head `7f62a029a59fd9126f6fac2acf3f3882d0f1f75b` 以 merge commit `1649330043076593fcd5a064af408c840c7fee07` 进入 `develop`，push/PR Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48372865558) / [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48372950182)，合并后 Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48374752962)。

PR #3 的 head `0bc95f2682d4cd786fb5f2128c573cd05dcf5726` 以 merge commit `bfa4518ab01c6c107933ff26187e3054a9a519c5` 进入 `develop`，push/PR Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48375265295) / [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48375277207)，合并后 Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48376436973)。分支合并前同步到准确 base `1649330043076593fcd5a064af408c840c7fee07`，最终 PR diff 仅含两份 RA-02 历史说明。新说明保留 2026-11-29 的证据结论，明确 2026-12-04 Issue #18 决策取消独立有线探针强制要求。实际写入安全门禁仍逐次执行，Issue #18 保持 OPEN。

## 2026-12-10 PR #129 PR #115 过期候选状态更新

PR #129 的 head `c738768ac60f897071bbdd1026566fad2fc4d784` 以 merge commit `bacbd7ee2ae1ee96aa9f3938a31a3025b73df1f8` 进入 `develop`，push/PR Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48378250915) / [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48378334125)，合并后 Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48379219870)。更新是状态台账。

PR #115 `dbb5efc5d2299df4b50a3fb357dc3bd84542c77b` 对比当前 develop 后确认不适合作为集成分支。它的 Starter README 回退已集成的双任务 Topic/Daemon 示例，CI 改回从单任务 starter 取应用，System Core gate 与当前版本有差异，发布清单还移除了 `firmware_images.py`。关闭 PR #115 但保留其分支及原始 Actions，便于回溯历史候选。未修改其代码，也未将其内容合入 develop。
## 2026-12-10 `ba2d995` 固定源码复建与 Board C Topic/Daemon 现场试次

远端 `develop` `ba2d99593add0a4d67a05ca207e43360fedd4465` 的固定源码 ZIP `RM-EC-develop-ba2d995.zip` SHA-256 `aed47ab8bbd9adf5184bfb12ce0380fca23fb1d8172d4611cfac017e1cac49a0`，530 项提交绑定通过。H 盘短路径清洁复建 Host CTest 183/183、标准 ARM 10/10；Board C/DM-MC02 BMI088、Robot、RTOS、CAN bench 十套 ELF/MAP/HEX 均生成并通过 System Core postlink 与 ELF 重导 HEX 核对。双板外置 Topic/Daemon Debug/Release 应用 4/4，构建日志未见警告，四份固件绑定当前提交。源码包、复建目录及产物均位于 H 盘 `out/`。

Board C Topic/Daemon 现场试次使用 Horco `8147221232`、FW 2.1.0、250 kHz，F407 MCU ID `0x100f6413`。Debug 与 Release 各两份独立完整 Sector 0 写前读回，与可信原件 `cff1d96b102cba48a6b2b31412eb8e2817f981d7485fce158f2ecca3f68fc239` 逐字节一致。两种 HEX 均只影响 Sector 0。工具写入与 Verify 退出码 0；新会话整扇区读回和候选完整 Sector 0 预期一致。每个运行窗口 16 次 GDB 样本覆盖 ONLINE/OFFLINE 状态，tick、samples、timeouts、recoveries 均前进。两次配置结束后恢复原始 Sector 0，恢复读回再次与可信基线匹配。

两项结果均为 **PASS WITH CONDITIONS**，现场未记录数值供电电压。Debug GDB 采样遇到一次 CMSIS-DAP `expected 2, got 54`，OpenOCD 重新检查后继续，未观察到重启或数据不一致。Release 首次 GDB 连接因本机调试服务未启动超时；该次随后恢复并核验原始 S0，第二次完整预检、写入、运行、读回和恢复试次完成。现场 ZIP r2 SHA-256 `aa2c640494afe525edfb533128d33e7ae007077563d2a5ad84b88973641c9989`，162 项文件摘要及 163 个 ZIP 成员已校验。MC02 本批未写入，Issue #18 仍逐次控制其破坏性 Flash 操作。UART/CAN/RS485、传感器和整车行为不属于此试次。

## PR #131 当前交付台账同步

PR #131 文档 head `878d8184a923b54a95aab3c946a3a85f06318e90` 的 push/PR Actions 分别 [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48406851018) 和 [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48406990951)，merge commit `979a11dbfd4776182532ef697893c1106048e01f` 的 develop Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48410733832) 成功。此 PR 更新路线、能力矩阵、当前依赖和 Board C Topic/Daemon 现场记录，不含固件代码。

## 2026-12-10 Board C CAN instance internal silent-loopback

使用当前固定源码 `ba2d99593add0a4d67a05ca207e43360fedd4465` 构建 Board C `f407-can-bench-debug`，设置 `RMEC_CAN_INSTANCE_VALIDATION=ON`、`RMEC_CAN_BENCH_ACTIVE=OFF`，clean-first 编译通过、警告 0，HEX `a2c0cf090b4c30a3eb6cfd887cfea2e03dc16e153d62d1d71871090c215cb9e8` 与同 ELF 独立重导相同。两份 S0/S1 写前全扇区读回逐字节一致；S0 符合可信基线，S1 来源 UNKNOWN，保留现场读取作为恢复基线。离线预检只覆盖完整 S0/S1。

Horco `8147221232`、FW 2.1.0、250 kHz、F407 ID `0x100f6413`。CAN 验证应用默认启动 SILENT。GDB command 2 调用 public CAN instance internal silent-loopback，16/16 发收顺序一致，错误与 Bus-Off 为零，调用结束重新运行 SILENT；未连接外部 CAN 对端，未发 normal-active 命令。两份写后 full-sector 读回均匹配候选 S0/S1。

随后恢复 S0/S1 的擦写及工具 Verify 退出码 0。恢复后独立 readback 在 S0 遇到 Horco CMSIS-DAP/DAP count mismatch，只生成 4096 B 部分文件；新建 125 kHz 只读配置再次因 DP IDR 传输错误失败。ST-LINK 未连接，未继续重试或执行更多写入。恢复的独立全扇区读回 **BLOCKED**，故硬件记录为 internal-loopback functional subtest PASS、完整现场操作 PARTIAL。证据包 `BOARD-C-CAN-INTERNAL-ba2d995-r1.zip` SHA-256 `355d21d3fd35e1902208e399603863c32c9bb4d739beb26f7ef44064b810be0a`。物理 CAN、ACK 和对端验收仍 NOT TESTED。

## 2026-12-10 `develop` 4ca7d1b 固定源码复建

远端 `develop` 固定提交 `4ca7d1b544d7295d0deff9aa1fc443d64d767b52`，其 Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48353742109) 成功。固定源码包 SHA-256 `b4608a49dd0ba57602e4d5725fdd666acaac8f96e107e4aacafc5e2313fc150d`，530 项提交绑定通过。H 盘空目录完整复建 Host CTest 183/183、标准双板 ARM 10/10。Topic/Daemon 外置应用四套双板 Debug/Release 4/4，零 warning，HEX 与上一份已审候选逐字节一致。r4 的 SHA 清单和 ZIP 已复核，但 `FIELD.md` 解包路径仍引用旧目录，故 r4 不作为现场操作包。已修正为 r5，固定固件与源码未变，现场包 SHA-256 `3b98036d299517e16d5ecaec7d297f7be03eb55026965b7aa9bcff9ffca9106f`，51 项清单与 52 个 ZIP 成员逐项匹配。实板均未执行，Board C **NOT TESTED**，MC02 当前准入 **BLOCKED**，未解除 Issue #18。

## 2026-12-10 `develop` 003c171 最终候选复建

固定源码 SHA `003c171cd9e218909fbf3ea99f421bb6456ebebc` 的 H 盘清洁复建通过 Host 183/183、双板 ARM 10/10。r3 是该 SHA 的现场包历史版本。

## 2026-12-09 双任务 Topic/Daemon 外置应用集成

PR [#118](https://github.com/StKooofw/RM-EC/pull/118) 将双任务应用示例并入 `develop`。基线为 `f28a59d6da969dd9c1c1e839b8e6aa320ffb6eac`，分支 head `d254626c2e09b07c2fdbe1bb04b0fdd0a02cc496`，合并提交 `f88a8acd0d92eaa123a9d23fd7221ace2bc463ac`。PR head Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48254286326) 与合并后 `develop` Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48254789935) 均成功。Board C 与 DM-MC02 外置 Debug/Release 本地验证 4/4，零警告，HEX 与先前现场候选一致。示例展示独立发布和订阅任务、Topic 通知、Daemon 超时及恢复计数。实际双板任务调度保持 **HARDWARE VERIFICATION PENDING**。Issue #13、#17 保持开放。

本地 Git 在 fetch/检出期间报告已有对象索引损坏导致自动 GC 失败。远端分支、提交对象、PR head、合并 SHA 与 Actions 均已通过 GitHub 和 `git ls-remote` 核验。未执行仓库清理，也未触碰其他检出。

## 2026-12-08 路线与 L6 执行校正

远端基线 `develop` `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71`、`main` `93ec76f6d7b449d34475d98623d6636725d0ed80`。develop 比 main 多 255 个提交。GitHub 返回 49 个开放 PR。逐项核对 PR head/base、Actions 和正式 review 后，确认当前积压来自大量 develop 直连 PR 与 BMI088、CAN/Robot、源码包 stacked 链同时开放。PR #108 push workflow 启动失败但 PR workflow 成功；#77 正式 Review 首次查询失败，重查返回 0 条。已查询的开放 PR 未见正式 APPROVED 或 CHANGES_REQUESTED。完整分组与安全集成原则见[PR 依赖快照](../development/pr-dependencies.md#2026-12-08-远端核验历史快照)。

六层核对以 `develop` 源码为准。L1 F407/H723 启动与链接已有构建和历史板端证据；L2 有 System Core 生命周期、FreeRTOS、静态任务和时基；L3 两板 BSP/HAL 接口存在，外设线侧按各验收项待测；L4 Motor、BMI088、DBUS、Referee 等有真实软件消费者；L5 算法、Topic、Daemon、Diagnostics 和 Supervision 有 Host/ARM 回归及应用调用；L6 已有双板轮式参考应用，PR #113 定义框架/应用责任，PR #114 增加双板自定义应用 starter。#113/#114 的 Actions 各自对当前 head 成功，但尚未合并。本次路线图新增 L6 按层状态盘点及其证据边界。当前 starter 的实际双板启动、不同板上外设组合运行及队员独立换手仍 **HARDWARE VERIFICATION PENDING**。

Issue #18 现行原文采用 Horco 单工具逐次写入准入。2026-12-08 的 MC02 S0/S1 两次完整只读和双盘归档已 PASS，3.29 V 与执行器断开已有记录。新镜像写入仍需对具体候选核对目标、线束、保护、涉写扇区备份和恢复载荷。此局部 Flash 操作门禁不限制现有镜像非破坏性验证、Board C 实测或无关软件工作。

同期复核硬件验收入口时发现较早的 S0 只读记录仍将电压和执行器状态列为未确认，并将 MC02 通信批次写成等待现场供电/隔离后才可开展。已保留该早期试次的历史边界，引用后续 S0/S1 归档的 3.29 V 与执行器断开记录，并将候选写入条件改为按每次操作核验。现有镜像非破坏性验证继续开放，候选烧录和运行保持 **NOT TESTED**。

## 2026-12-03 CAN command 3 ACK 证据关联

Issue #15 另增只读后处理工具，用同一 32 位试次序号核对板端 command 3 ticket、normal-mode 控制器终态、逐笔线路 TX/ACK 槽记录和指定对端 RX。command 3 支持由调试器在命令启动前设置序号，默认仍从零开始，既有静默与内部环回工装语义不变。8 个独立 Host 用例覆盖 ACK、重试、listen-only 负对照、缺帧/错序号、错误票据和窗口。

工具实现通过真实硬件试次仍 **NOT TESTED**。分析仪/对端导出格式须在物理台架上核实后才可接受线侧结论。Issue #18 已关闭，当前不构成 MC02 烧录阻塞；协议对端验收仍单独待测。

## 2026-12-04 双板运行与 Flash 复核

- 以 USB 父节点和指定探针的 SWD 会话确认 COM11 为 Board C，COM5 为 DM-MC02。两板均使用 FW 2.1.0 的 Horco 和 xPack OpenOCD，SWD 250 kHz。MC02 使用 MEM-AP，只读探测和采样期间未请求停核或复位。
- Board C 三份 `303b77c` 候选通过 S0–S2 预检。现场分别使用静默 Release 和同源码静默 Debug，各自重新锁定写前双读后，依次完成写入 Verify、三扇区独立会话读回、复位、运行采样、原镜像回退和回退后重新采样。第一次运行脚本用了错误的任务统计偏移，保留原日志。按 ARM 结构布局修正后 Robot 周期计数持续推进。
- MC02 S0/S1 分别两轮双读，S0 与 Phase 09.2W 普通镜像完整归档匹配，并使用该 ELF 对应符号观察运行。一次读到 Bootstrap 工作阶段，其余样本为等待阶段，System Core 与两条时基持续运行。两板最新实测不改变真实通信与外设验收状态。 [集中硬件验收](../development/HARDWARE_ACCEPTANCE.md#2026-12-04-双板运行与-flash-复核)

## 2026-11-28 基线

- 基线在 `out/architecture-audit-20261128-203805/`，包含 355 个项目文件的快照、SHA-256、Git 状态和 83 份历史报告索引。
- 新目录 Host CTest 88/88。现有 ARM presets 中，15 个直接编译通过；两个达妙监听需要提供显式 ID、量程和时限。
- 原始硬件结论及当前架构见[能力矩阵](capability-matrix.md)。软件基线之后按[路线图](roadmap.md)实施。

## 双板正式应用与 MC02 RS485

- 将轮式装配及 CMake 集成移到 `robots/wheeled/`。两板 RTOS 调用 `rmec_wheeled_robot_create_task`。正式 Robot、CAN 台架和达妙监听各自选择构建入口，Robot 保持默认 CAN 静默。同步更新 VS Code 调试路径、源码包和 CI 配置。
- 独立入口初次编译暴露两个同名 `robot_serial.h` 被 include 目录混用。启动入口改为由 `robots/wheeled/assembly.h` 的唯一相对路径引入，BSP 继续解析平台串口头。`final-*-robot-debug.log` 保留首次失败，`verified-*-robot-debug.log` 为修复后结果。
- MC02 沿用原厂 USART2、PD4/PD5/PD6 配置。新增公共 RS485 端口、接收字节预算和断流回调。默认接收候选连续采样，记录收到的字节和错误。真实对端协议待型号和接线确定。[API 与候选用法](../modules/adc_rs485.md)
- **Host PASS 88/88，ARM BUILD PASS 25/25**。ARM 覆盖 21 个 preset、两板合成装配和 MC02 RS485 Debug/Release。达妙静默构建使用源包原有合成量程及 ID。Robot 的 USART1 冲突、达妙监听冲突及 C 板内部 CAN 诊断冲突三项配置均按预期拒绝。生成装配复核和两项 Python 工程测试通过。
- `elf-audit.log` 记录 Robot、CAN 台架、达妙监听、RS485 的入口符号、大小和 ELF/MAP/HEX 哈希。台架保留原入口，Robot 带独立装配符号，达妙监听镜像通过发送入口检查。

## Classic CAN 台架接收收敛

- DJI 台架原先用取队时刻更新时间。批次中途发生错误时，前半批已经被端口交付给设备状态。改为复用 Robot 和达妙监听的 `rmec_can_rx_collect`，按真实 FIFO 深度有界采集。恢复后的首轮读空用来重建时间边界，后续批次才更新状态。
- 用现有 Host 台架用例新增序列，覆盖启动积压、批次中途报错、故障后读空和首个可信帧时间。最终 Host 88/88。两板 CAN 台架 Debug/Release 与 Chassis Debug 均编译通过，计入此前已验证配置共 27 项。新候选加负载实物测试受下面的调试链路阻塞。
- 最终源码包按清单校验并从独立解包目录使用已固定的 SDK 缓存复建。日志见 `source-rebuild-final.log`。

## 板端证据

| 对象 | 本轮条件和结果 | 状态 |
|---|---|---|
| DM-MC02 普通 RTOS Debug | Horco 250 kHz，OpenOCD xPack `0.12.0+dev-02228`，只读 MEM-AP。H723 `0x10016483`、1024 KiB。两次独立进程各读 131072 B，逐字节匹配历史普通固件 SHA-256 `5e141bdeb51c463b441a63bec420aef7aa444d4b4328ea4498e1ef57d166f0ec`。HAL Tick `0xad4ff1 → 0xb48a39`，RTOS Tick `0xad4ff4 → 0xb48a3b`。两次 CFSR/HFSR 均为零 | 只读身份、镜像和时基 PASS |
| DM-MC02 新固件 | 本轮两次采集共用同一物理探针和 SWD 路径。历史 `expected 4, got 54` 及编程 RAM 读取错误仍缺独立探针复核，沿用 `rmec-flash-readback` 门禁 | 新固件实板 BLOCKED |
| Board C | ST-LINK `V2J29S7`，探针 VID/PID `0483:3748`，电压约 3.26 V。xPack 240 kHz 和 OpenOCD 0.12.0 的 100/240/1000 kHz，只读 MEM-AP 均停在 `init mode failed`，未得到目标 MCU ID | 连接及新固件实板 BLOCKED |

原始记录为 `mc02-read*.log` 和 `board-c-read*.log`。实物本轮只读，没有 Flash 写入。RS485 对端及协议、MC02 CAN 外部通信、双板真实 DBUS/裁判和整车验收仍缺相应实物或接线条件。 [剩余差距](architecture-gap-analysis.md)

## 双板实板验收阶段 · 2026-11-28

原始证据统一置于 `out/dual-board-20261128/`。

| 验收项 | 结论与证据 |
|---|---|
| C 板 SWD | **BLOCKED**。Windows 和 CubeProgrammer 2.22.0 识别 ST-Link `V2J29S7`、序列号 `F`，目标电压 3.26 V。Hot Plug、100 kHz 硬件复位连接以及独立 OpenOCD MEM-AP 都无法读取 Core ID。复位线是否实际有效待现场核验。故障定位在探针与目标之间的 SWD 握手，具体针脚、线束、探针或 MCU 原因未定。见 `cube-*.log`、`board-c-memap.log` |
| MC02 普通固件 | **只读 PASS**。Horco 250 kHz，DAP `0x6ba02477`、AP `0x84770001`、MCU `0x10016483`，1024 KiB。三次完整首扇区读回与可信普通固件逐字节一致。保护快照一致，读前后 CFSR/HFSR 为零。`mc02-horco-compare.json` 和读回日志附档 |
| MC02 独立探针 | **BLOCKED**。目前只枚举到一只 ST-Link，仍接 C 板。当前 Horco 三次读回共享探针及物理路径。历史 `V2J46S7` 记录用于建立方法，当前固件仍缺新的独立实物复核。本轮未写 Flash |
| 正常镜像与基础外设 | Board C/MC02 Robot、BMI088、CAN 台架及 MC02 两种 RS485 候选共 16 个 ARM Debug/Release 构建通过，另有 16 份 HEX 地址清点。C 板 Robot 两构建涉及 Sector 0/1，MC02 均在 Sector 0。C 板 BMI088 和 CAN 的独立 Release 候选在 Sector 0。新镜像实测受调试链路阻塞 |
| CAN | 将 C 板既有接收候选使用的 RX 预复用和显式退出休眠顺序接入普通 CAN，Host 替身验证初始化顺序。隔离总线收发、ACK 和故障恢复仍需实际对端。现有缺 ACK 与 bus-off 分别取证，暂未宣称自动恢复 |
| RS485 | 显式编译选项开启应答工装。Host 验证完整帧、重叠帧头、断流清半帧和 TX 超时。电气及 DE 时序需 RS485 对端与波形，真实协议需最终设备型号和资料 |
| Components、Middleware 与 Applications | 双板 BMI088 示例统一由设备组件管理 SPI、配置、采样与释放。Host 覆盖总线占用、初始化异常后的重新开始、机体坐标和时效。现有 DBUS、裁判、CAN 和装配回归随 Host 全量通过。真实输入与整车尚缺现场连接和数据 |

最终 Host CTest 89/89，Python 工程测试 5/5。首次 BMI088 新用例使用了左手机体变换，接口按既有合同拒绝。改用合法的右手变换后通过，失败与通过日志分别保留为 `host-final.log` 和 `host-verified.log`。 [正式验收流程](../development/dual-board-validation.md)

## C 板链路恢复与当前固件验收 · 2026-11-28

原始证据在 `out/dual-board-live-20261128-232222/`。板端使用 `out/dual-board-20261128/build/` 对应候选及本轮独立构建。候选 HEX 地址、哈希、写入脚本、退出码、Verify 和读回对照随日志保留。

| 验收项 | 结论与证据 |
|---|---|
| C 板 SWD | **PASS**。现场核对并重插后，ST-Link `V2J29S7` 以 240 kHz 读取 DPIDR `0x2ba01477`、AP `0x24770011`、MCU `0x100f6413`、Flash 1024 KiB、OPTCR `0x0fffaaed`。重插前工具停在 SWD 握手，具体故障点尚未隔离。见 `board-c-memap.log` |
| C 板原镜像 | **PASS**。Sector 0 的两次读回匹配归档普通镜像。Sector 1 有 16,299 个非 `0xff` 字节，三次完整读回匹配，其中一次使用 OpenOCD 0.12.0 `dapdirect_swd`。Sector 1 的历史构建来源未知，使用现场核实的完整原始字节作恢复镜像。涉及该扇区的候选分别读回核对。最后两扇区恢复且逐字节匹配，普通心跳 `0xb3 → 0xbd`。见 `board-c-sector1-compare.json`、`sensors-restored-*.json` 和 `board-c-final-runtime-*.log` |
| C 板正式 Robot | **Debug / Release 启动 PASS**。两版均在静默模式且 `arm=0`，CAN 初始化状态为 OK，RTOS 和 HAL 时基持续走动，CFSR/HFSR 为零。Debug 任务运行数 `8718 → 8783`，剩余栈 421 words。Release `15315 → 15354`，剩余栈 414 words。无应用负载或真实 UART 对端。见 `board-c-robot-*-observe-*.log` |
| C 板设备与外设 | **BMI088/SPI PASS**。独立正常示例有效样本 `3040 → 3045`。**ADC 候选 PASS**。32 轮结束，PF10、内部温度、VREFINT 原始值分别为 2889、941、1478，使用设定参考值计算的输入电压为 2328、758、1191 mV。**IST8310/I2C3 PASS**。21 个有效样本、0 个读错误，注入地址 NACK 后读回正确 ID 并释放 I2C。GPIO 仅记录 PA0 为高，UART 和 PWM 记录固件完成状态，外部波形与 UART RX 待测。见 `board-c-bmi-observe-3.log`、`board-c-bmi-observe-4.log`、`adc-observe.log` 和 `sensors-observe.log` |
| C 板 Classic CAN | **bxCAN 静默内环回 PASS**。128/128 帧的 ID、DLC 和数据均匹配，DLC 9 返回 `INVALID_PARAM`，PD1 保持输入。真实总线收发、ACK 和 bus-off 恢复需隔离对端。见 `board-c-can-observe-corrected.log` |
| MC02 普通 RTOS 固件 | **只读 PASS**。按现场确认用 Horco 250 kHz 采集，完整 131072 B 与历史可信镜像逐字节一致。保护值匹配，HAL Tick `0xad36a → 0xad3f2`、RTOS Tick `0xad36d → 0xad3f5`，CFSR/HFSR 为零。新镜像、独立探针复核和写入路径复核仍 **BLOCKED**。见 `mc02-horco-compare.json`、`mc02-runtime-*.log` |

首次 CAN 观测把紧邻的窄枚举按 32 位字段解释，首次 Robot 观测取错任务计数偏移，两项判据均按 ELF 和结构定义修正后重读。联合传感器脚本在 IST8310 已退出、后续 BMI088 长采样仍运行时读到了 phase 2，并以等待 phase 3 的条件退出。IST8310 结论使用当次已完成的独立字段，BMI088 结论引用正常示例的连续样本。

本轮在新目录重新运行 Host，CTest **89/89 PASS**。C 板额外构建内环回、ADC 和联合传感器三个 Release 候选，均通过。`host.log` 和对应的 `*-build.log` 保留原始输出。

目前没有第二只可用于 MC02 的探针、独立 CAN/RS485 对端或实际遥控和裁判设备。MC02 的方向控制和协议、两板实际 CAN 及异常恢复、整车应用验收仍 **BLOCKED**。本轮新增板端证据和限制已回填[路线图](roadmap.md)、[能力矩阵](capability-matrix.md)及[正式验收流程](../development/dual-board-validation.md)。

## 2026-12-01 develop 软件集成

- #27 合并 `660f2b7109e86f55532991589e6959d0d52dcb2a`，Host 90/90。两板 Robot Debug/Release 及 Board C Sensor PWM Debug/Release 6/6，18 个 ELF/MAP/HEX。[develop Actions 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46561671945)
- #4 合并 `5fcde1a2458792ccc25e1834d24b95a308238214`，Host 103/103。两板 Robot Debug/Release 及 MC02 裁判 921600 Debug 5/5，15 个 ELF/MAP/HEX。Board C 的 TIM7 启动修复随 UART 合入。[develop Actions 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46561953594)
- #25 合并 `34ffb2c1c67189138d4698ad633c761414988dba`，Host 105/105。两板 Robot Debug/Release 4/4，12 个 ELF/MAP/HEX。Host 列表包含 MC02 裸机与 RTOS 的 I2C1 组合读超时恢复回归。[develop Actions 9/9](https://github.com/StKooofw/RM-EC/actions/runs/46562207113)
- #7 合并 `af8d0573a7f63b2e821c633c9fcc49482a89c056`，Host 110/110，两板 Robot Debug/Release 和 CAN Debug 6/6，18 个 ELF/MAP/HEX。保留 #5/#6 原始祖先。[develop Actions 10/10](https://github.com/StKooofw/RM-EC/actions/runs/46562822113)
- #20 合并 `b6386d680e035b9098827121c873a87d563a47b7`，Host 110/110、ClangCL DMA 1/1，两板 Robot Debug/Release 和 MC02 BMI088 DMA 5/5，15 个 ELF/MAP/HEX。[develop Actions 10/10](https://github.com/StKooofw/RM-EC/actions/runs/46563126517)
- #9 合并 `edb64797afef529c65ed5db61185a53d0e083590`，Host 110/110，两板 Robot Debug/Release 和三份 UART RX 工装 7/7。RX 工装核验 ISR 向量、缓冲区布局和 ELF 重导 HEX。[develop Actions 10/10](https://github.com/StKooofw/RM-EC/actions/runs/46563483985)
- Board C PWM 波形和 UART 输入、MC02 UART 921600 及 I2C 线侧本批 **NOT TESTED**。MC02 Flash 写入 **BLOCKED**。[PR 依赖与现场前置](../development/pr-dependencies.md)

- #10 合并 `2613f623a3d2a0881b5d96c4df0350ac9ae6ecbc`，Host 111/111、两板 Robot Debug/Release 和 CAN Debug 6/6。[develop Actions 10/10](https://github.com/StKooofw/RM-EC/actions/runs/46564347540)
- #11 合并 `c08597a8092ea1932c99d622c3ab8788ab76b2b1`，Host 114/114、两板 Robot Debug/Release 4/4。合并树等同离线候选，候选两板 CAN 和 MC02 P4 工装 Debug/Release 8/8。[develop Actions 10/10](https://github.com/StKooofw/RM-EC/actions/runs/46564567977)
- #32 合并 `b62c7d666d0d1aa0d1b5e439ffb3dfd84b5435fa`，更新 UART 现场准备，Host 114/114、两板 Robot Debug/Release 4/4。[develop Actions 10/10](https://github.com/StKooofw/RM-EC/actions/runs/46564769545)
- #26 合并 `6f2c151ae718802095268b0be07afec02ecfd6fc`，Host 119/119、两板 Robot Debug/Release 4/4。[develop Actions 10/10](https://github.com/StKooofw/RM-EC/actions/runs/46576787675)
- #8 合并 `bbc3d91ebba5bd0b42679aaa3300230e20aae41c`，Host 119/119，源码包解包 Host 清单与 checkout 一致，治理 PR Actions 10/10。[develop Actions](https://github.com/StKooofw/RM-EC/actions/runs/46578739599)
- #33 审查快照 `4852ba89552ad10f03f979628ca925eda5e43659`，Host 121/121、四个直接目标构建及 post-link 检查通过，同 SHA PR/push Actions 各 10/10。独立复审为 **REQUEST CHANGES**，Release 优化选项换序改变了镜像，但当时的门禁仍放行。


## System Core、RS485 和源码交付归集

| PR | `develop` 合并 SHA | 软件证据 | 同 SHA Actions |
| --- | --- | --- | --- |
| [#19](https://github.com/StKooofw/RM-EC/pull/19) | `fb948a986f78381ce14de94badd8be87ac5cefd8` | System Core 启动与依赖方向设计 | [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46591639922) |
| [#28](https://github.com/StKooofw/RM-EC/pull/28) | `852351e0ef29d05b0e358f83b497644269ccde2a` | Motor Supervision 接口设计 | [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46591864116) |
| [#29](https://github.com/StKooofw/RM-EC/pull/29) | `56d7342e7b1f4234f607511f389585ca04d94188` | 独立监督模块，检出与源码包 Host 各 123/123，两板独立链接 Debug/Release 共 4/4 | [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46592082280) |
| [#31](https://github.com/StKooofw/RM-EC/pull/31) | `4fecea7626f18f6e45d2dc5ce1d113d48288e1f2` | 台账与验收记录 | [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46592964800) |
| [#33](https://github.com/StKooofw/RM-EC/pull/33) | `3f8aa576f32f4fa816813a0642c6fb50cb420496` | 实际合并 SHA 本地 Host 125/125，十套 ARM 预设和 30 个产物，十份 HEX 与 ELF 重导出相同。CI 的 ZIP 与检出均为 Host 125/125，DMA 1/1 | [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46594088635) |
| [#34](https://github.com/StKooofw/RM-EC/pull/34) | `7922605151408d0502c07ae0e5c8af539b5f7ee8` | 通用双板验收指南。该 SHA 的三份 UART RX 专用候选已完成离线构建和布局校验 | [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46595652331) |
| [#35](https://github.com/StKooofw/RM-EC/pull/35) | `d2c8e5b90c0e23c971017ad41e35d59766d5f684` | 合并 SHA Host 127/127。同树离线候选通过源码包与检出测试名对账及八套 MC02 RS485 工装构建和对象符号检查 | [10/10](https://github.com/StKooofw/RM-EC/actions/runs/46596895974) |

#33 独立复审覆盖实际 Ninja 与编译数据库的 GCC 参数顺序负控、Topic 任务启动顺序和创建失败处理。#35 独立复审覆盖 P4 的 V1/异步互斥、TC 超时清理及 UART5/PD2 保全。对应 head、日志和产物校验索引见团队外置 `2026-12-01-target-integration` 证据目录。


### 源码包与线侧验收候选

正式 `develop` `67e0e6be260584c5f05c047dbb40dc14f0712ebd` 的源码包已从空目录解包复建。Host 127/127。使用上一轮核对的 Board C 参考仓与 MC02 SDK、FreeRTOS 依赖，从解包源码构建发布 ARM 预设 10/10，生成 30 个 ELF/MAP/HEX，十份 HEX 均与对应 ELF 重导出逐字节相同。源码包 `develop-67e0e6b-source.zip` 的 SHA-256 为 `e004d093f00cb56d8f5f7a455d2acb7a2e2a1e46426e5fef7aaf185934896220`。 [同 SHA Actions 10/10](https://github.com/StKooofw/RM-EC/actions/runs/46598745073)

同基线另生成七个 Debug 候选用于 #14–#16，已归档符号、Flash 扇区和产物摘要。实板 **NOT TESTED**，#18 **BLOCKED**。 [集中硬件验收](../development/HARDWARE_ACCEPTANCE.md#2026-12-01-验收候选)

### Board C Horco 与当前验收基线

[#44](https://github.com/StKooofw/RM-EC/pull/44) 在独立复审 `e41e07096ac8173561a2bfff390fcc4b9487cf53` 后合入 `develop`。合并 SHA `97845a44687864395ee0101ae9c9d7f06b13ed2c`，实际合并树与预演一致。本地 Host 139/139，双板 Robot ARM Debug/Release 4/4，ELF/MAP/HEX 齐备。[目标 Actions 12/12](https://github.com/StKooofw/RM-EC/actions/runs/46616889111)

Board C 已通过 COM11 对应 Horco 的只读链路核验。Sector 0/1 新读回匹配原始归档，Sector 2 两份新读回匹配归档的官方 Board C 二进制 `0x8000` 起 16384 字节。外置 `2026-12-01-target-integration/board-c-robot-sector2/expectations.json` 登记 Sector 2 归档交叉比对结论及两份 Robot 候选的六组写后和恢复预期。同目录 `sector2-comparison.json` 保留初次采集时的记录，`HistoricalReference=UNVERIFIED` 对应归档对比前的状态。板端 UART、CAN、RS485 与 Robot 线侧均为 **NOT TESTED**。#18 独立只读和写入均为 **BLOCKED**。

[#43](https://github.com/StKooofw/RM-EC/pull/43) 的独立复审覆盖未参与链接的 BSP 库、实际链接的违规归档及缺失 Ninja 依赖记录。合入 `de334f55b7c876bb49aa26f984ffece9d3644b91`，Host 139/139，双板 Robot Debug/Release 4/4，实际链接前后检查均通过，[目标 Actions 12/12](https://github.com/StKooofw/RM-EC/actions/runs/46618153821)。#17 继续核对旧配置及不产生符号引用的 CMake 依赖边。

### `develop` 源码包复建

固定 `develop` `21abaafb2a1ace936274269024b3389577b04457` 的干净检出生成 `develop-21abaaf.zip`。SHA-256 为 `b1a4dd424e4ea80d586116c542c8f689dadd035774d36bcad3f760e2c7ed8805`。归档 484 项（483 份源码文件及清单），核对了全部成员及摘要。空目录解包 Host 139/139。使用固定版本依赖和 CMake 3.21.4，十个发布 ARM 预设通过，另有八个双板 Topic、INFRA、Board C Sensor、MC02 裸机和 RTOS UART 及 RS485 诊断配置通过。十八份 HEX 均与对应 ELF 重导出逐字节一致。团队外置 `2026-12-01-target-integration/release-21abaaf/` 保存归档、Host 日志和 54 个产物的哈希索引。该快照用于软件交付验证，双板线侧 **NOT TESTED**，MC02 #18 **BLOCKED**。 [同 SHA Actions 12/12](https://github.com/StKooofw/RM-EC/actions/runs/46620780297)

### 2026-12-01 CAN 与 RS485 离线证据工具

[#55](https://github.com/StKooofw/RM-EC/pull/55) 的已审提交 `ebdecac5a5f7a49672772f836700166a1c43c80c` 合入 `ddf41942cf68692e235a1f532a579340e1cea423`，Release NDEBUG 装配通过正向及错误波特率负控。[合并 Actions 27/27](https://github.com/StKooofw/RM-EC/actions/runs/46651826016)

[#56](https://github.com/StKooofw/RM-EC/pull/56) 的已审提交 `de970c0f410202f9250162dec180503663243a98` 合入 `3a59d151455eef480512d1583f2ed184ff787362`。静默过滤对账修复序号和类别判定，CAN ACK 与 Bus-Off 仍须物理采证。[合并 Actions 27/27](https://github.com/StKooofw/RM-EC/actions/runs/46652274309)

[#57](https://github.com/StKooofw/RM-EC/pull/57) 的已审提交 `c4eb8ead791c0dbd40bd71b97a668c6d48da1ff8` 合入 `8a2677f4cc0e151066ec8ec8ba629683877a9520`。P4 软件审计严格关联原始数据顺序、票据与恢复检查点。物理方向、电气释放和现场应答仍为 **NOT_ASSESSED / NOT TESTED**。[合并 Actions 27/27](https://github.com/StKooofw/RM-EC/actions/runs/46677397114)

### 2026-12-01 P4 证据与集成台账

PR #57 通过独立审查后合入 `8a2677f4cc0e151066ec8ec8ba629683877a9520`，完整审查、原始双读顺序、终态及恢复约束详见前项。本地合并后 Host 150/150、工程 Python 28/28、P4 专项 10/10。#58 将 #55–#57 的审查和合并关系更新到权威台账，head `3b2b6794a71040c61027432ab350adf77923b33e`，合并 `5860a01ae68a778dd6cffb2ab535bfc17667de88`。目标 Actions [27/27](https://github.com/StKooofw/RM-EC/actions/runs/46682650485)。现场 P4 电气方向、TC 同步和对端仍为 **NOT TESTED / NOT ASSESSED**。#18 **BLOCKED**。

## 2026-12-02 System Core 外设后端依赖收敛

`develop` 基线 `ea7afd6e343f742e29456325bbc92bfe609529e1` 上，#17 的 Robot 构建门禁已检查 System Core、BSP 与 L6 依赖，但未检查 MCU 外设后端是否反向引用 BSP 导出符号。PR [#60](https://github.com/StKooofw/RM-EC/pull/60) 的实现提交 `90eff9072f06ec4edad4a869127d33ac11f8cc9a` 将 Ninja 链接输入和链接静态库成员中的 `platform/stm32*/firmware/stm32*.c` 后端对象未定义符号与同镜像 BSP 导出集合对比。此门禁检查直接 BSP 符号引用，不拒绝头文件依赖，L2 RTOS 运行时和入口仍可使用注入的 BSP 配置。

实现提交的 Host CTest **150/150**、团队 Python 检查 **30/30**，增量 LLVM 格式和 Clang 静态分析通过。两板 Robot ARM Debug/Release **4/4**，每个镜像的 pre-link/post-link 依赖门禁均通过，并生成 ELF/MAP/HEX。该实现提交的 Push Actions [27/27](https://github.com/StKooofw/RM-EC/actions/runs/46696333507) 与 PR Actions [27/27](https://github.com/StKooofw/RM-EC/actions/runs/46696426377) 对应 head `90eff9072f06ec4edad4a869127d33ac11f8cc9a`。

证据记录提交 `29242cfdf23a2b9c0ff246f4fa2385a0ba8f649f` 只更新本日志。其 Push Actions [27/27](https://github.com/StKooofw/RM-EC/actions/runs/46697401718) 与 PR Actions [27/27](https://github.com/StKooofw/RM-EC/actions/runs/46697417823) 均对应该 SHA。独立复审对该快照提出三项 P3 修订，涉及外设后端筛选精确性、完整对象检查路径测试和矩阵表述。后续提交 `ba6648d78dc486f72bcb4dd580eae5bf0dec6987` 修复全部问题，经独立复审 APPROVE 后合入 `develop`，merge commit `08f95631f59f723bf907ef20c90ca60fadc518c9`。PR/push Actions `46700248877` / `46700237171` 均 27/27；合并后 Actions [27/27](https://github.com/StKooofw/RM-EC/actions/runs/46701547066)。Issue #17 在该次软件验收后关闭，随后按既定 `main` 发布核验条件重新开放。新候选板端状态仍 **NOT TESTED**，Issue #18 的 MC02 Flash 写入门禁继续 **BLOCKED**。

### `develop` `08f9563` 干净源码包复建

从 `develop` `08f95631f59f723bf907ef20c90ca60fadc518c9` 制作源码包并在空目录解包复建。包内 494 个源文件及清单均通过摘要核验，源码包 SHA-256 为 `1efabf187f70beb25b0dd260d9daa50ebb7792db927c94a272b33d947904e06e`。Host CTest **150/150**，清单中的 ARM 预设 **10/10** 构建通过，产生 10 个 ELF、10 个 MAP 和 10 个 HEX。每份 HEX 均与独立 `arm-none-eabi-objcopy` 从同一 ELF 导出的字节完全一致。原构建及哈希索引见打包工作树的 `out/release-20261202/`。此包登记为 `08f9563` 的源码复建快照。板端验收 **NOT TESTED**，MC02 Flash 写入 **BLOCKED**。

### `develop` `dc47030` 合并后复建

PR #61 以总控审查合入 `dc4703067b30e30a527b8a4fa23f8556b974f2eb`。独立审查在合并后执行，确认了远端提交及源码包证据，并提出阶段退出条件、历史板测与台账时间标记三项文档修订。该合并提交的 [Actions 27/27](https://github.com/StKooofw/RM-EC/actions/runs/46708955546) 通过。

从 `dc47030` 制作的源码包 SHA-256 为 `3ba48ab589342186e1c7e6c78e1d89a235e90af519f4889a31d691fa439144fe`。核验了 494 个源文件及清单，空目录重建 Host **150/150**、ARM **10/10**、ELF/MAP/HEX 共 **30** 份，十份 HEX 均与同一 ELF 独立重导出的字节一致。另从同包构建三个 UART RX 工装、两个 CAN 实例工装和两个 MC02 P4 RS485 工装。七份工装均核对 ELF 符号、HEX 和涉写扇区。标签、产物哈希和原始构建日志保存在团队外置证据目录 `2026-12-02-system-convergence/` 的 `sha256.csv` 和 `wire-candidates.csv` 所列路径。此版本是软件候选。新镜像和线侧 **NOT TESTED**，#18 **BLOCKED**。

### Issue #13 ADC 观察入口恢复

基线 `2d6ebf94898d92a7de7d58ff24061ae8c92515dc`。两板 Tick、UART 和 PWM 的 Timer 所有权各自明确。Board C 的 UART V1 读 HAL TIM7 时基，RGB PWM 使用 TIM5 三个通道。MC02 的 UART V1 私有 TIM5、HAL TIM23 与 PWM TIM12 具有各自的配置和释放约束。本包使用已注册的 `RMEC_ADC_BENCH` 诊断入口。

旧 MC02 ADC 观察入口在第一次启动超时后返回，实际调用方无法使用 ADC12 回退。修订后记录第一次启动结果，并在 H723 启动超时时重试一次。Host 经真实观察入口、BSP 和平台 ADC 后端验证一次失败后回退和 64 次采样、两次超时后退出、外部占用时保持资源。两板 ADC Debug/Release 构建 **4/4**。候选实板 **NOT TESTED**，#18 Flash **BLOCKED**。

### Issue #13 Board C 独立 RGB 观察

基线 `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71`。独立裸机 RGB 镜像和原 Sensor RTOS 镜像共用 `board_c_rgb_observe()`。Host 在真实 PWM V1、BSP 绑定与寄存器替身上核对三路寄存器、100 ms 延时请求、外部占用和部分资源释放。裸机 RGB 与 Sensor 各构建 Debug/Release。板级计时器所有权见[资源审计](timer-resource-audit.md#时钟与系统所有权)。示波器采集仍待验。既有板端预检见[实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-04-board-c-rgb-pwm-台架预检)。

### Issue #13 Robot DJI 组适配候选

基线 `develop` `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71`，独立工作分支 `feature/robot-dji-group-adapter`。L4 `components/dji_motor` 新增调用方静态配置的组适配器，校验逻辑键、物理电机 ID、型号和组归属，按逻辑键路由反馈并生成 C610/C620 分组命令及协议安全帧。L6 Robot 按轮序维护状态和请求，L6 TX 调度只发送上层提供的已编码命令或安全帧，不再直接解释 DJI CAN ID、组 ID 或固定八字节零帧。

Host CTest **155/155**，工程 Python 检查 **32/32**，RA-03g UART 证据回归 **8/8**，配置生成与 System Core profile 核验通过，修改行 LLVM 格式及 `git diff --check` 通过。Board C Robot Debug/Release、DM-MC02 Robot Debug/Release 和 DM-MC02 921600 Robot Release ARM 构建 **5/5**。五份 HEX 均由同一 ELF 独立重导出并逐字节匹配。实现提交 `24f75c2ccf79a6c7f4e6616de54aab4c633d3aad` 已推送至 `feature/robot-dji-group-adapter` 并进入 [PR #69](https://github.com/StKooofw/RM-EC/pull/69)。Push Actions [29/29](https://github.com/StKooofw/RM-EC/actions/runs/46760080092) 与 PR Actions [29/29](https://github.com/StKooofw/RM-EC/actions/runs/46760203087) 均对应该实现 SHA；PR 首次 ARM 依赖下载遇到 GitHub Raw SSL 临时错误，重跑失败作业后通过。独立实现审查 **APPROVE**。PR 仍 OPEN，未合并。实板 **NOT TESTED**。MC02 Flash Issue #18 **BLOCKED**。

### 2026-12-02 `develop` `ec2c37f` 干净源码包复建

从 GitHub 当前远端 `develop` `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71` 制作源码包，并在本轮新建的独立检出中读取同一包复建。ZIP `RM-EC-develop-ec2c37f.zip` SHA-256 为 `51d35bea4afae4a47a8f56fdaae9a07c7adb85a52f893d06e9674f74a0b62ac0`，清单有 499 个源码条目，加 `RMEC-MANIFEST.json` 共 500 个归档成员。包内摘要验证通过。

解包 Host 使用 Visual Studio 2022 x64 Developer Shell，MSVC 19.44 默认 `/MDd` 运行库，CTest **155/155**。此前误用 x86 Host 工具链时，系统缺少 x86 Debug CRT 里的 `VCRUNTIME140_THREADSD.dll`，运行返回 `0xc0000135`。尝试把 x64 Debug CRT 放入 x86 搜索路径会返回 `0xc000007b`。未改系统运行库和源码包。修正为 x64 工具链后默认 `/MDd` 的空目录测试通过。

使用 xPack ARM GCC 13.3.1 从该解包源码构建清单登记的 10 个发布预设，Debug/Release 与双板配置 **10/10**。产生 10 个 ELF、10 个 MAP 和 10 个 HEX。对每份 ELF 独立重导 HEX 并计算 SHA-256，均与构建 HEX 一致。`firmware_evidence.py inspect` 返回的板卡身份和 HEX SHA 与索引相符，十份 ARM 构建日志无 warning/error。产物表、构建日志和外置证据索引见证据包 `2026-12-02-develop-ec2c37f-source-package/`。

该记录证明 `ec2c37f` 的源码包在当前 Windows 环境可复建，不代表更晚的 PR 候选已集成或硬件功能通过。Board C/DM-MC02 当前通信与 Robot 现场验收仍 **NOT TESTED**，Issue #18 的 MC02 Flash 写入继续 **BLOCKED**。

## 2026-12-03 双板现场窗口

Board C 由 COM11 Horco 2.1.0 在 250 kHz 读到 DPIDR `0x2ba01477`、AP `0x24770011`、MCU `0x100f6413`、Flash 1024 KiB 与 OPTCR `0x0fffaaed`，六份完整写前读回匹配可信归档。`f407-robot-release` 源码为 `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71`，HEX SHA-256 为 `db77a98bc53f9c991d696068112439fa8752888be7f14ab92d470ccd837c86d4`，装载 32137 字节，涉及 S0/S1。写入会话记录传输计数 `expected 2, got 54`、轮询重新检查及目标 CRC 算法错误，随后仍发出程序校验哨兵。因此分别登记工具会话异常及内容比对。另起六个 MEM-AP 会话的读回均无原生错误，S0/S1 逐字节匹配整扇区候选，S2 匹配原备份。读回期间核心处于暂停态。

独立复核按镜像段补齐日志和命令顺序，将异常定位在写入操作之前的预校验阶段，具体命令和根因未知。另从 HEX 重算 S0/S1 全扇区后写预期，并确认 S1 未被 HEX 覆盖的 624 个非擦除原始字节均可从现有完整恢复件取回。恢复还依赖实板验证。后续写前优先用 MEM-AP 采集整扇区并在主机比较，避免把目标侧 CRC 算法回退误认作无错误的写入会话。

保持执行器与外设物理隔离。基于两轮实际写后内容核对，独立会话只执行 `reset run`，并用 MEM-AP 采集三份运行端点。HAL `1471 → 2560`，RTOS `1471 → 2561`，Robot 任务 `482 → 846`，剩余栈 370 words，`arm=0`，CAN、DBUS 和裁判 UART 初始化状态为 OK，CFSR/HFSR 均为零。后续时基超过 128 秒时再次确认 `silent_mode=1` 与 CAN `monitor_only=1`，Robot 任务继续推进到 43445。静默启动 **PASS**，此步骤未擦写 Flash。Debug、真实数据链、故障恢复、实车和原镜像恢复仍待验。

DM-MC02 由 COM5 Horco 2.1.0 在 250 kHz 核对 DPIDR `0x6ba02477`、AP `0x84770001`、MCU `0x10016483`、Flash 1024 KiB，以及历史保护状态。完整 S0 131072 B 与普通 RTOS Debug 恢复归档相同，SHA-256 为 `5e141bdeb51c463b441a63bec420aef7aa444d4b4328ea4498e1ef57d166f0ec`。HAL tick `36205986 → 36206248`，RTOS tick `36205989 → 36206251`，采样 CFSR/HFSR 为零。未执行复位、暂停、新镜像写入或独立路径读回。Issue #18 保持 **BLOCKED**。

离线复建 BMI088 DMA Debug/Release、P4 RX Debug 与 P4 Echo Release，四份 MC02 HEX 均限制在 S0，并与相应 ELF 独立重导一致。原始日志及恢复件存放于受控外置目录 `2026-12-03-dual-board-live-20261203-103454`。 [集中硬件验收](../development/HARDWARE_ACCEPTANCE.md#2026-12-03-双板现场窗口)

## 2026-12-03 Board C CAN 控制器内环回

基线与来源：

- 当前 `develop`：`ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71`。
- 板端 CAN Debug/Release 固件源码：`151eb6d9b9280b7207611f55700011abea9b2f7e`。
- 试验与 ACK 证据工具：PR #87 head `7ca816e862b37aac756839668f501588e25f6a94`，base `develop`，PR 仍 OPEN。
- 探针：Board C Horco 序列号 `8147221232`（Windows 设备父节点核验为 COM11）、CMSIS-DAP FW 2.1.0、250 kHz。板卡身份 STM32F407、1 MiB，现场执行器和外设断开。另一个 Horco 序列号 `0340448332` 经 Windows 设备父节点核验为 COM5，SWD 只读检测为 Cortex-M7/H7。

CAN Debug HEX SHA-256 为 `4ddbcf4a48268ea4cfcbb3fe8a10d8e0cec72eb3ed5eda0a37316dab335701da`，Release HEX 为 `6a7a8ae86dd3f8c7ed27b65fcfc312dd4bef9f0a5a0476819ade244b67c023e8`。两候选仅覆盖 Sector 0/1。写前先对照逐扇区恢复镜像；Debug 写入后的两轮全量 S0/S1 读回均与 Debug 候选逐字节一致，S2 与保全副本一致。Robot Release 恢复会话内 S0/S1 整扇区 Verify 通过，随后一轮完整 S0–S2 原始转储匹配 Robot Release 预期及 S2 保全副本。另完成 1.2 s 静默运行采样。

Debug 和 Release 两个 CAN 候选分别执行板端 command 2 内环回，每项 16/16 TX accepted/enqueued/controller-terminal/sent 和 16/16 RX。报告均为 `command_status=OK`、`restore_status=OK`、零 TX error/failure/unconfirmed/cancelled/fault，无 Bus-Off，并回到 silent。板端报告 SHA-256：Debug `1d3feaaf3944efe21b6b46cde5921c3979be8e30a61b4718928ed9a95c1e34ad`，Release `075e14f88abb314fd2d4cf6ac1194246d11a0c4b220196158f0c2e4cc190c49a`。

CAN Release 写后的首轮读回完整匹配。第二轮遇到 CMSIS-DAP transfer count/command mismatch，在 S0 中断。重连后复读逐字节匹配预期 S0/S1 及保全的 S2，原始失败日志和短读备查，根因 **UNKNOWN**。收尾用三个独立的非停机 MEM-AP 会话复查 S0/S1/S2，结果一致。运行时 HAL 和 RTOS 时基各推进 648 ms，CAN1_BTR 为 `0x80290002`，CFSR/HFSR 为零。Board C 当前运行 CAN bench Release 静默镜像。

此项只验证 MCU bxCAN 控制器内环回，不是外部 CAN 线路、物理 ACK 或真实设备验收。Board C 外部 CAN **HARDWARE VERIFICATION PENDING**，MC02 新镜像写入仍按 Issue #18 **BLOCKED**。所有原始日志、候选 ELF/MAP/HEX、完整扇区读回、比较 JSON、报告快照及命令配置位于外置 `D:/RM-EC-evidence/2026-12-03-dual-board-live-20261203-103454/` 和 `D:/RM-EC-evidence/2026-12-03-can-active-tx-audit/`。

## 2026-12-04 Board C 静默 Robot／BMI088 Release

现场时间 UTC+08:00。Horco COM11 重连后完成 `216eed9c6555194a9fb50f4925da9713d35fd75c` Release 的写前双读、部署、整扇区读回、实板运行和回退。V3 证据记录 11.264 秒内 3,755 个 Robot 周期、536 个新增 BMI088 有效样本，超预算次数增量为零。回退到 CAN bench Release 后，S0/S1/S2 全量匹配写前数据，静默运行核验通过。 [原始证据索引](../development/HARDWARE_ACCEPTANCE.md#2026-12-04-board-c-静默-robotbmi088-release-实板复测)

同一源码的 Debug 配置随后完成同样的写入、逐扇区核验和回退。V3 实板记录为 11.267 秒内 3,755 个 Robot 周期、536 个新增 BMI088 有效样本，超预算次数增量为零。再次回到 CAN bench Release 静默运行。 [Debug 原始证据索引](../development/HARDWARE_ACCEPTANCE.md#2026-12-04-board-c-静默-robotbmi088-debug-实板补测)

同一 Release 镜像完成三姿态响应采证，水平至竖直变化 89.57°，放回水平与首次水平相差 1.56°。已通过候选写后整扇区核验及 CAN bench Release 完整回退。 [三姿态实板记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-04-board-c-bmi088-三姿态响应)

## 2026-12-04 Board C 独立 RGB PWM

组合源码 `9ab49cad94bf81e38622bb6659bb4402d110a79c` 的 Debug/Release 均采得 TIM5 三路配置与引脚释放快照。每次只擦写 S0，候选读回和回退后 S0–S2 均按对应预期逐字节一致。末次回退后 Board C 运行 CAN bench Release 静默镜像。实际频率、占空比及启停波形留待集中示波器验收。 [候选、原始证据索引与验收卡](../development/HARDWARE_ACCEPTANCE.md#2026-12-04-board-c-rgb-pwm-台架预检)

### Issue #13 DM listen consumer supervision

基线为 `develop` `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71`。两板只收达妙监听路径接入通用 Motor Supervision。一个监听任务拥有 `rmec_dm_motor_t`、CAN RX 时效收集器和监督实例。普通、可信 FIFO 空边界不清除在线状态。超时与接收错误使用监督原因和恢复屏障。反馈先在静态 motor 副本中解码，只有监督服务接受可信 FIFO 时标后才提交状态。该目标不具备 CAN 发送端口，监听路径仍静默。

Host CTest **155/155**。`rmec_can_filter_board_c_dm` 与 `rmec_can_filter_dmmc02_dm` **2/2** 通过，覆盖静默精确过滤、启动/监督初始化失败清理、在线反馈、普通空 FIFO、反馈超时、接收错误、旧批次拒绝及恢复后新样本。两板 DM-listen Debug/Release ARM 镜像构建 **4/4**，并对账 ELF/MAP/HEX 及监督符号。profile 与 preset 显式采用参数为 `49/25`、量程 `12.5/45/18`、超时 20 ms 的软件测试夹具，该值不代表实际达妙设备配置。GNU Arm 13.3.1 的 hard-float 目标选项从对应固件继承到 supervision 静态库。实板 **NOT TESTED**，Issue #18 Flash **BLOCKED**。实现提交 `2cd4d7cba3ccb1298399bca1dcc4826d8eb5ac50` 经两个独立证据提交后，首次推送到 `feature/dm-listen-supervision` 的 head 为 `e3eb24ad111ad7b408edac1dae9d4e456e8ed987`。关联 [PR #70](https://github.com/StKooofw/RM-EC/pull/70)、Issue #13。该 head Push Actions [31/31](https://github.com/StKooofw/RM-EC/actions/runs/46815326113) 与 PR Actions [31/31](https://github.com/StKooofw/RM-EC/actions/runs/46815426859) 均通过。独立复审待完成。干净源码包以实现提交为基准，SHA-256 `4ac0b8a12673099793c4af9a6827096a7c2a606dc9f2e579ef2b301ca2d334a5`，500 archive members，Host 155/155、标准 ARM release matrix 10/10。 |

针对独立审查发现的 P2，`rmec_can_bench_create_task` 现在先创建静态 listener 任务，再在应用创建回调、调度器启动之前同步初始化监听。初始化错误返回 false，沿用 System Core 应用创建失败出口；RTOS 启动失败路径不会启动调度器，listener 循环不会运行。CAN 任务创建失败时不会调用 listener 初始化。修复提交 `b1c7edec6dc972f6e1357fff7cf52b6b88f2c443` 新增应用回调 Host 用例覆盖任务创建失败、CAN listener 硬件启动失败及成功启动。Host CTest **156/156**，工程 Python **32/32**，RA-03g UART 证据回归 **8/8**，生成配置及 628 个 System Core profile 检查通过。两板 DM-listener Debug/Release ARM clean build **4/4**，warnings **0**；四份 ELF/MAP/HEX 通过板卡地址/扇区检查，HEX 与 ELF 独立重导字节一致。原始构建日志和产物摘要保存在外置证据目录 `rmec-pr70-listener-start-arm`。

该修复 SHA 的 Push Actions [46897812115](https://github.com/StKooofw/RM-EC/actions/runs/46897812115) 与 PR Actions [46897827683](https://github.com/StKooofw/RM-EC/actions/runs/46897827683) 均在 runner 分配前终止，30 个作业零步骤，远端 CI **未运行**，不能判为通过。修复后的独立审查待完成。PR #70 仍 OPEN，未合并。实板 **NOT TESTED**，Issue #18 Flash **BLOCKED**。

独立复审发现上述同步方案会在调度器启动前屏蔽 H7 TIM23 中断，HSE 等待因 HAL Tick 停滞而无法超时。该方案已由 `324d750e02d20d7eb53074c75dcdf92f1c12c6aa` 替代。后续修订保留任务内初始化，并将自动重试限制到 H7 在配置 FDCAN 前返回的 HSE 就绪超时，退避 100 ms。其他失败保留 `start_status`，任务进入长延时休眠。Host 回归在同一次任务派发中观察超时、退避和恢复后首次接收，并验证部分初始化可能发生的硬件错误不会触发重试。H7 CAN 后端替身验证了 HSE 超时在控制器初始化前返回。新增测试已纳入源码包清单。最终候选同 SHA 的远端验证以 PR #70 检查为准，实板 **HARDWARE VERIFICATION PENDING**，Issue #18 写入 **BLOCKED**。

## 2026-12-10 L6 应用状态和安全恢复服务

基线为远端 `develop` `d3247c5b8d3628e93592ad660337ae139936704c`，实现分支 `codex/application-runtime-safety`，跟踪 Issue #135。新增 `robots/framework/rmec_application_runtime.{h,c}`，由应用所有者管理初始化、就绪、运行、安全停止、故障和恢复。安全输出动作由应用回调实现。软件许可撤销与硬件回调状态分开记录。动作失败保留原触发原因，当前活动原因标为 `OUTPUT_ACTION_FAILED`，状态锁存到 FAULT。恢复后只进入 READY，重新启动必须由应用显式调用。

独立双任务 Topic/Daemon 应用作为 L6 API 消费者。输入超时会调用安全停止，恢复后等待 Daemon 有效样本并显式启动。正常输出只采纳运行期间的新 Topic 样本。未增加机器人业务依赖或改变 System Core 所有权。

Host CTest **184/184**。F407/H723 的外置应用 Debug/Release **4/4**，包含 `sc-*` System Core prelink/postlink 门禁。四份 ELF/MAP/HEX 均生成，HEX 与同 ELF 的独立 `arm-none-eabi-objcopy` 重导逐字节一致。固定源码包 SHA-256 `9220abde5a1a5b1260616c8fd8168b0d989cfbff03d7cfa40c4bfc04edbfeb77` 从 H 盘短路径空目录再次复建，Host **184/184**、发布 ARM **10/10**、外置应用 **4/4**；产物摘要与 `60bc168a49a4a5145642c153982fa9630c7da236` 同一工作树构建一致。换手包已加入 L6 参考消费者操作及回执模板；示例副本的 100 ms→150 ms 参数修改在两板 Debug 重新构建通过，外置源文件及 HEX 哈希变化。PR #136 对应该实现 SHA，Push/PR Actions 均 41/41。工作树和现场材料在 H 盘。实板和未参与实现者的换手回执仍 **HARDWARE VERIFICATION PENDING / NOT TESTED**。

后续优先完成该通用 API 的 PR 与 CI 核验，再依据 [Issue #13](https://github.com/StKooofw/RM-EC/issues/13) 继续 L6 新应用换手资料，并保持 UART、CAN、RS485 的现场对端验收独立排队。


2026-12-29 · Board C and DM-MC02 completed the ADC startup-fault field package for PR #293. Each tested configuration used Horco, bounded S0/S1 scope, exact restore payloads, full post-write readback, and runtime recovery. MC02 normal Debug/Release and Busy Debug/Release all restored to Robot Release with 16/16 runtime samples. No external load or waveform was attached, so electrical-output acceptance remains pending.
