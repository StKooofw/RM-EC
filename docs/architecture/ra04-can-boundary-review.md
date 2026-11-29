# RA-04a Classic CAN 现状与公共边界审查

审查日期为 2026-11-29。审查基线为 `30b03aa03253b3f5f053920ebf5438ed544f69f0`，分支为 `codex/ra-04a-can-boundary-review`。交付范围为 Classic CAN 现状、公共设计边界与验收建议。

## 审查范围与结论

审查覆盖 `components/can`、两板后端、正式 Robot、独立诊断入口、Host 测试及历史验收。代码行号对应审查基线。参考克隆与历史 `out/` 文件均从维护者主工作区 `H:/rm27/RM-EC` 只读核对。A02 源于 `out/takeover-20261129/takeover-report.md:54`，原状态为 **P1 / IN PROGRESS**。`coordination.md:16–19,34` 记录基线已集成 RA-03b/c/d/e，正式 Robot 的 UART RX 消费切换由 RA-03f 独立完成。

两板当前交付范围为 Classic 标准数据帧，Robot、DJI bench 和 DM listen 各在独立镜像占用一个静态控制器。A02 保持 **IN PROGRESS**。多实例所有权、可恢复的生命周期和多个消费者的分发语义留待 RA-03f 收尾及 CAN/RS485 联合评审。

## 已证实

| 项目 | 现状及证据 |
| --- | --- |
| 公共帧表示 | `rmec_can_frame_t` 只包含 11 位标准 ID 的承载类型、长度和 8 字节数据数组。发送后端拒绝大于 `0x7ff` 的 ID 或大于 8 的长度。当前帧结构表达 Classic CAN，不表达扩展 ID、远程帧、FD 格式、BRS、ESI 或 FD 64 字节载荷。[rmec_can.h](../../components/can/rmec_can.h#L7) · [F407 backend](../../platform/stm32f407/firmware/stm32f407_can.c#L81) · [H7 backend](../../platform/stm32h7/firmware/stm32h7_can.c#L68) |
| 两板控制器能力与当前模式 | Board C 使用 bxCAN CAN1。DM-MC02 后端使用 FDCAN1，但 `FrameFormat` 明确为 `FDCAN_FRAME_CLASSIC`，TX 也设为 Classic 且关闭 BRS。因而本实现的 DM-MC02 CAN 路径是 FDCAN 硬件运行 Classic CAN，并不代表当前公共接口支持 CAN FD。[F407 backend](../../platform/stm32f407/firmware/stm32f407_can.c#L5) · [H7 backend](../../platform/stm32h7/firmware/stm32h7_can.c#L19) · [平台能力对照](../hardware/platform_comparison.md#L14) |
| 时钟、引脚和过滤 | BSP 固定绑定两板各自 CAN1/FDCAN1 的 GPIOD PD0/PD1 AF9。Robot/bench 使用标准数据 ID 掩码 `0x200/0x7f0`，实际覆盖 `0x200–0x20f`，设备层继续筛选。DM listen 使用 `0x7ff` 精确匹配反馈 ID，并只复用 RX 引脚。F407 用低位掩码约束 IDE/RTR，H7 的全局过滤拒绝未匹配帧和远程帧，取帧另检格式和 DLC。[Board C BSP](../../bsp/board_c/board_c_can.c#L10) · [DM-MC02 BSP](../../bsp/dmmc02/dmmc02_can.c#L10) · [H7 filter](../../platform/stm32h7/firmware/stm32h7_can.c#L25) |
| 端口实例与生命周期 | 公共端口不带控制器实例参数，注释明确为静态单所有者。两个 Platform 后端各有一个文件静态控制器句柄。BSP 通过构建宏选择 Robot 或 bench 符号；同一镜像没有公开的 stop/deinit/release。任务只在启动时调用一次 `start`，初始化失败后停留在延时循环，没有应用级重启入口。[rmec_can.h](../../components/can/rmec_can.h#L13) · [F407 handle](../../platform/stm32f407/firmware/stm32f407_can.c#L5) · [H7 handle](../../platform/stm32h7/firmware/stm32h7_can.c#L5) · [Robot task](../../application/chassis/robot_task.c#L29) |
| RX FIFO 所有权与消费者 | FIFO 由一个任务轮询读取。正式 Robot、DJI bench、DM listen 都各自在自身任务状态中调用同一个 `rmec_can_rx_collect`，每轮最多接收 8 帧再额外检查是否读空。构建目标用互斥应用选择约束入口，没有共享运行时 RX dispatcher 或多个消费者订阅同一控制器的实现。[collector](../../components/can/rmec_can_rx.h#L19) · [Robot call](../../application/chassis/robot_task.c#L61) · [DJI bench call](../../application/can_bench/can_bench.c#L72) · [DM listen call](../../application/can_bench/dm_listen.c#L17) |
| FIFO 深度、错误和积压 | Board C FIFO0 深 3，读 `RF0R.FOVR0` 与 `ESR.BOFF`。释放邮箱只写 `RFOM0`，保留同时锁存的 W1C 溢出。MC02 FIFO0 配 8 项，清 `IR.RF0L/BO` 并检查 `PSR.BO`，空分支再检查一次错误。两边在取帧前后检查故障并合并为 `HARDWARE`，错误可能已经消费一帧。第九次读取若拿到帧，该帧被消费且整批返回 `TIMEOUT`，此轮无帧交付。持续无法读空时反馈保持离线。[F407 RX](../../platform/stm32f407/firmware/stm32f407_can.c#L49) · [H7 RX](../../platform/stm32h7/firmware/stm32h7_can.c#L38) · [collector](../../components/can/rmec_can_rx.h#L25) |
| 时标与 freshness | collector 使用前一轮开始采集前的本地毫秒时刻作为下一批共同的保守入队时间下界。首次启动、故障、采集超预算或 `uint32_t` 毫秒差达到时限后，首次成功读空仅重建边界，返回 `NOT_INITIALIZED` 且交付数为零。Robot 与 DJI bench 使用 50 ms，DM 使用实例反馈时限。端口未提供逐帧硬件到达时间或发送端时间。[collector](../../components/can/rmec_can_rx.h#L19) · [CAN freshness](../modules/can_bench.md#can-rx-freshness) |
| TX、取消与 ACK | `send` 的 `OK` 代表 HAL 接收入队，不代表总线上发送完成、收到 ACK 或设备执行。F407 要求三个 mailbox 全空才接纳新帧，H7 FDCAN FIFO 配置一个元素。Robot watchdog 以 20 ms 未成功入队触发故障、调用 `cancel_tx`，并轮转重试零命令；bench 也在撤销使能后取消并尝试零命令。两后端忽略 HAL abort 返回值，端口没有 TX completion/ACK 结果。实际 ACK、无 ACK 与 bus-off 的区分需对端和控制器状态采证。[F407 TX](../../platform/stm32f407/firmware/stm32f407_can.c#L81) · [H7 TX](../../platform/stm32h7/firmware/stm32h7_can.c#L68) · [Robot TX](../../application/chassis/robot_tx.h#L25) |
| 静默与整车安全 | 两板正式 Robot 默认以 silent 启动，DM listen 使用 bus-monitor/silent 且只接收。Robot 执行器使能还受显式 arm、遥控/反馈在线状态、TX watchdog 与零命令恢复扫组约束。静默模式不发 ACK，故测试接收需要总线上另有活动节点。主动模式刷写与真实停车仍须隔离台架验证，固件安全逻辑不能证明电调最终停止。[assembly](../../robots/wheeled/assembly.c#L25) · [Robot task](../../application/chassis/robot_task.c#L32) · [bench guide](../modules/can_bench.md#L20) |
| 资源冲突与构建门禁 | 根入口拒绝 Robot + DM listen，DM 台架拒绝主动发送或 Chassis 组合，F407 内环回、接收候选和单电机候选各有冲突拒绝。普通 Robot 与普通 CAN bench 同时设为 ON 时，板级分支优先选 Robot。运行时同一物理 FIFO 没有 claim。H723 CAN 为 PD0/PD1，RS485 为 PD4/5/6、USART2，两者共享 GPIOD 时钟门控，当前引脚互不重叠。CMake 将 RS485 工装限制为独立裸机候选，明确拒绝与 CAN/Robot 组合。[根 CMake](../../CMakeLists.txt#L50) · [F407 CMake](../../platform/stm32f407/firmware/CMakeLists.txt#L101) · [H7 CMake](../../platform/stm32h7/firmware/CMakeLists.txt#L232) · [台架 CMake](../../application/can_bench/firmware.cmake#L3) · [RS485 BSP](../../bsp/dmmc02/dmmc02_rs485.c#L6) |
| V1 初始化兼容性 | `start_listen` 位于末尾。BSP 和 Host 替身使用指定成员或 `{0}`，可选字段缺省为空。较短的位置初始化器会将新增尾成员置零，但缺项诊断可导致严格编译失败。添加成员可能改变 `sizeof`，旧对象、数组步长与跨编译单元布局须单独审计。改变已有回调签名会破坏旧调用和替身。DM listen 直接调用 `start_listen`，Robot 直接调用 `start/send/cancel_tx`，必须维持各入口的操作表最小能力集。[公共表](../../components/can/rmec_can.h#L15) · [BSP](../../bsp/board_c/board_c_can.c#L30) · [替身](../../tests/unit/rmec_robot_tx_test.c#L19) |

### 正常入口与消费者

| 入口 | 所有者、启停与恢复 |
| --- | --- |
| 正式 Robot | 两板 `main` 经 L2 启动回调调用 `rmec_wheeled_robot_create_task`，注入 `rmec_board_robot_ports`，其 CAN 表为 `rmec_robot_can`。控制任务先启动串口输入再启动 CAN，失败停留在延时循环，未见串口回滚或 CAN 重连。任务登记周期 3 ms、预算 2 ms、循环尾延时 2 ms，实际周期需测。`rmec_robot_read_can` 向 DJI Motor Service 分发，`rmec_motor_receive` 接受已配置 ID；该服务维护反馈、命令和分组帧，控制器与 FIFO 所有权仍在 Robot 任务。RX fault 的软件恢复可由一个可信的空批次触发，电机反馈及重新使能有独立判据。[Board C main](../../platform/stm32f407/firmware/main.c#L11) · [MC02 main](../../platform/stm32h7/firmware/rtos/main.c#L15) · [装配](../../robots/wheeled/assembly.c#L18) · [控制任务](../../application/chassis/robot_task.c#L29) · [反馈分发](../../application/chassis/robot_control.c#L59) · [Motor Service](../../middleware/rmec_services.c#L84) |
| DJI CAN bench / Chassis demo | 静态任务是 `rmec_bench_can` 唯一读取者，失去可信反馈时置离线，主动版本撤销 arm，必要时请求取消旧非零命令。四路 PID 只使用 ID 1–4，并尝试向 `0x200` 发送，每轮计入队/BUSY/错误。ID 5–8 可观察。启动失败停留在延时循环。Chassis 变体共用 bench 入口，历史 `RMEC_WHEELED_ROBOT` 分支在正常台架构建不可达。[台架任务](../../application/can_bench/can_bench.c#L41) · [台架反馈](../../application/can_bench/bench_control.c#L3) · [台架构建](../../application/can_bench/firmware.cmake#L32) |
| DM listen / DM Motor | DM listen 独占 FIFO 并通过精确 ID 过滤启动，按配置检查 DLC 8、解码及判断超时。启动失败时后续 step 直接返回，无重试。监听操作表无 send，设备在该入口始终未使能，`rmec_dm_poll` 因无待禁用请求而不进入发送分支。主动 DM Motor 库可经调用者传入的可发送端口入队使能、禁用、力矩帧，反馈过期会撤销本地使能并保留待禁用请求直到入队成功。它不启动控制器、不读取 FIFO，也不拥有全总线取消。当前正式 Robot 使用 DJI 服务，主动达妙没有板级业务入口。[监听任务](../../application/can_bench/dm_listen_task.c#L19) · [监听 step](../../application/can_bench/dm_listen.c#L3) · [达妙协议](../../components/dm_motor/rmec_dm_motor.c#L38) |
| Board C 专用候选 | `RMEC_CAN_INTERNAL_TEST` 以静默内环回发送，PD1 保持输入。`RMEC_CAN_CAPTURE` 以正常模式接收，表中无发送、取消，控制器可参与 ACK。`RMEC_M3508_ONCE` 为独立单电机回路。历史 capture/one-shot 直接读端口，其结果按各自采集逻辑适用。正式镜像使用 `*_rtos_robot`，CAN bench、Chassis demo 与 DM listen 共享 `*_rtos_can_bench` 文件名，需按 preset、构建目录、符号及哈希识别。[CMake](../../platform/stm32f407/firmware/CMakeLists.txt#L101) · [capture](../../tests/hardware/board_c_can_capture.c#L106) · [内环回](../../tests/hardware/board_c_can_internal.c#L16) · [presets](../../CMakePresets.json#L55) |

### 固定参考与适配

| 板卡 | 固定源与当前取舍 |
| --- | --- |
| Board C · `59d12b1adcd321dbf1f9e9166aef5eb95ab657bf` | `14.CAN/Src/can.c:31–48,75–136,147–189` 核对 CAN1 的 PD0/PD1 AF9、`3 × (1+10+3)` 与 CAN2 的 PB5/PB6 AF9、两个实例共同依赖 CAN1 门控。当前沿用 CAN1 时序与绑定，APB1 必须为 42 MHz，改用 FIFO0 polling、启动前先复用 RX 和固定过滤 bank 0，分界 bank 14。`20.standard_robot/application/CAN_receive.c:64–92` 与其同目录头文件用于核对 DJI 反馈分发，正式端口不含设备协议。候选 CAN2 需重新审查共享时钟、filter bank 划分、引脚及释放互不干扰。 |
| DM-MC02 · `0ad8a919495c6da38f36b9352ca1118e490ef4c2` | `例程/CtrBoard-H7_CAN/Core/Src/fdcan.c:41–68,191–221` 核对 FDCAN1 Classic、PD0/PD1 AF9 与 PLL 时钟，`例程/CtrBoard-H7_ALL/Core/Src/fdcan.c:41–172,190–304` 核对三实例及 Message RAM 偏移 `0/0x406/0x812`，`例程/CtrBoard-H7_FDCAN/Core/Src/fdcan.c:41–66` 的独立例程启用 FD+BRS。当前保持 HSI 系统时钟，独立以 24 MHz HSE 供 FDCAN，使用 `1 × (1+17+6)`、offset 0、8 字节元素与 polling，不复制示例的 PLL、RAM、IRQ 或自动重发策略。`2D图纸/原理图/CtrBoard-H7_V1.0-240124.pdf` 的板载 5 V 收发器及终端支路见既有板级分析。实装终端、供电和 FD 线侧能力待验，多实例还需审查共享 kernel clock、RAM 区间和 IRQ。 |

两个后端均将未指定的 HAL 初始化成员置零。Board C 的自动 bus-off 和自动重发关闭，MC02 的自动重发关闭。Board C 固定 HAL 的 `stm32f4xx_hal_can.c:386–415,1358–1395` 与锁定 H7 HAL 的 `stm32h7xx_hal_fdcan.c:442–450,2879–2903` 可复核设置和取消流程。固定资源的存在仅提供候选能力，板级启用需结合当前装配。 [官方参考索引](../../reference/README.md) · [板级能力](../hardware/platform_comparison.md#L14)

## 设计推断

| 问题 | 判断 |
| --- | --- |
| 与六层原稿的关系 | 原稿明确提出 CAN 端口实例、上层隐藏 MCU/外设差异、硬件特性通过 capability/扩展表达，以及板级组合显式匹配。当前隐式单静态控制器、固定过滤和编译期入口选择适用于已知台架路径，但不足以支持多个控制器或同一进程中并存的独立 CAN 消费者。应优先守住 Components 不依赖 HAL、BSP 绑定真实资源、Robot 组合做装配的方向。[原始方案](original-proposal.txt) · [overview](overview.md#源码目录与依赖) |
| 单静态控制器的扩展成本 | 若出现 CAN1 与 CAN2/FDCAN2 并行，当前后端静态句柄、BSP 单一符号及无实例身份的帧读写无法表达归属。跨控制器资源占用也无法由公共端口本身检测。多实例应作为是否纳入 V1 的明确范围决策，而不是假定同一端口自然可复用。 |
| 复用一个 RX collector 的影响 | collector 只提供“单读取者、有限批次、可信时标边界”。若多个上层组件直接轮询同一 FIFO，谁先读到帧就决定谁消费数据，造成丢帧、状态分裂或不一致时标。将来若设单一读取所有者，需要明确未知 ID、设备私有过滤、计数、缓存容量与慢消费者背压语义。不能把“共用采集逻辑”误解为“共用数据分发完成”。 |
| overrun/backpressure 与离线策略 | 静默丢弃不可信批次是保守的 freshness 策略，但系统在持续超负载时只会保持离线，当前没有容量估算或持续拥塞降级/告警合同。FIFO 深度差异使相同轮询周期不保证跨板相同丢失率。后续需通过实际峰值设备帧率、任务抖动与错误注入确定接收预算。 |
| bus-off 与恢复 | 后端可检测 bus-off 并返回硬件错误，应用可以隔离 RX 并停发，但没有公共状态查询、stop/reinit 合同，也没有已验证的 bus-off 自动恢复时序。重调 `start` 可能重新配置静态控制器，但是否可重复调用及 HAL 状态清理未由接口定义或实测确认。 |
| ACK 的可观察边界 | FDCAN/bxCAN 入队成功与 ACK 不等价。仅靠当前 `send` 返回值不能判断单节点缺 ACK、仲裁延迟、真实物理断路或对端接收。硬件错误计数与 bus-off 可提供有限控制器诊断，当前公开端口未交付这些诊断量。 |
| TX 取消边界 | watchdog 报告的 TX timeout 是“超过周期未入队”，不是控制器完成超时或 ACK timeout。abort 调用返回被忽略，且 abort 与正在发送帧、待发送队列、之后的零帧之间的硬件竞态没有板端证据。安全判断应把零帧成功入队、线路上 ACK/帧完成和执行器停止作为不同判据。 |
| 静默模式边界 | 静默模式适合作为 Robot 默认启动和被动监听的防护，但它也不能向发送节点 ACK。整车静默镜像的接收验收必须明确外部活动 ACK 节点条件，主动诊断必须使用独立隔离配置。默认 arm=0 与反馈门控降低误动作机会，仍需审查启动失败、RX 持续过载和 bus-off 下的整车停车策略。 |
| 接口兼容策略 | C 表结构可获得的有限源兼容不等于稳定 ABI。若 V1 要支持跨版本库或多模块独立编译，需明确结构体初始化方式、版本演进规则和可选能力的探测/拒绝策略，并验证旧源包在实际编译告警策略下的结果。 |

## 未知与证据矩阵

| 审查问题 | 源码/文档证据 | 状态 |
| --- | --- | --- |
| 两板当前运行模式、帧宽和过滤 | Platform 初始化与 BSP 配置，见上表引用 | **已证实**为 Classic 标准数据帧路径 |
| 实际端口是否可观测单节点无 ACK、ACK 错误计数与控制器自动恢复 | 后端未公开相关状态；验收流程要求单节点缺 ACK 与 bus-off 分别采证 | **UNKNOWN**。当前无有效现场采集 |
| 实际物理总线反馈、控制命令、帧负载及峰值 overrun | `docs/modules/can_bench.md` 和 `docs/development/dual-board-validation.md` 规定的隔离对端验收 | **NOT TESTED**于本轮 |
| 当前 Robot 版本的外部 CAN 与执行器停车 | `execution-log.md` 记载 C 板静默启动以及旧版/指定工况单电机屏蔽反馈行为，且明确物理断线另验 | 历史证据仅适用于报告所指镜像和工况；本轮镜像未上板，新的外部 CAN/整车行为 **NOT TESTED** |
| C 板 CAN 实板内环回 | `out/dual-board-live-20261128-232222/board-c-can-observe-corrected.log` 记录 ID、`0xc0000000` 模式、128 成功/0 失败。字段解释见 `tests/hardware/board_c_can_internal.c:19–48` | **历史 PASS**。内部路径与 DLC 拒绝有证据，外部 ACK 和真实负载另验 |
| C 板真实 C620 与旧单电机闭环 | `out/board-c-swd-review/fixed/observation.log` 的 `CAPTURE` 及同阶段报告核对 5000 ms、5067 个有效 `0x201`、最大软件读间隔 2 ms、记录 0 个溢出。`out/m3508-drop/drop-result.log`、`samples.csv`、`report.md` 核对最后控制反馈后 20 ms 零命令入队，再过 497 ms 确认静止。真实 CAN 接收一直持续 | **历史 PASS**，范围为指定镜像和单个对端。ACK 由正常模式可参与，缺独立线侧 ACK 轨迹。软件遮蔽结果不覆盖断线、多设备负载或当前 Robot |
| DM-MC02 实板 CAN 外部通信 | 历史报告明确待真实对端及外部通信 | **NOT TESTED** |
| 过载、bus-off 注入和自动恢复 | 源码错误检测；验收流程区分 no-ACK 和 bus-off | 缺少端到端板测证据，恢复行为 **UNKNOWN** |
| CAN 多实例与多个消费者并发 | 单静态控制器和独立镜像入口源码 | 当前实现不支持已证实；目标实现范围待 RA-04 联合评审确认 |
| 当前 Host CAN 回归 | MSVC 19.44.35223.0，`host-debug`，`ctest --preset host-debug -R 'rmec_can_\|rmec_robot_(control_chain\|tx_freshness)\|rmec_dm_motor\|rmec_middleware_services'`，本地 `out/build/host-debug/Testing/Temporary/LastTest.log` | **9/9 PASS**。包括两板四种过滤替身、DJI bench、Robot 控制与 TX freshness、DM Motor 和中间件。`rmec_can_filter_test.c:105–173` 覆盖静默 ops、过滤参数、接收错误与软件重建。替身不验证 ACK、电气、取消完成或真实控制器恢复 |
| ARM 与正式镜像历史证据 | `out/can-freshness/elf-audit.log` 仍用旧 `*_can_bench` 命名。`out/takeover-20261129/coordination.md:16` 记录精确审查基线的 11 项集成 ARM 验证。`out/dual-board-live-20261128-232222/board-c-robot-*-observe-*.log` 记录历史正式 Robot 静默启动 | 本轮 ARM **NOT RUN**，板端 **NOT TESTED**。历史 C 板 Robot 启动正常，工况为静默、无真实负载 |

初次 Host 配置在普通 PowerShell 中找不到 C 编译器，加载 Visual Studio Developer PowerShell 后重新配置通过。编译存在 `rmec_dji_motor.h` 的 MSVC C4819 代码页告警，所测目标构建及测试通过。历史 Host、ARM 与板端原始日志按各自提交、镜像和工况引用。

## A02 逐问题子状态

| 子问题 | 状态 | 进入联合评审的条件 |
| --- | --- | --- |
| A02.1 帧语义及 Classic/FD 能力边界 | **源码确认，设计决策待定** | 明确首期仅 Classic 的适用入口，以及 FDCAN FD 是否留作未来独立能力 |
| A02.2 公共实例与生命周期 | **缺口确认，合同待审** | 先决定单实例边界是否可接受，再讨论多实例目标、启停/释放、重复初始化与故障后重建 |
| A02.3 RX 单所有者和消费者分发 | **风险确认，合同待审** | 以 Robot、DJI 和 DM 消费需求核验过滤、多消费者路由及慢消费者处理 |
| A02.4 FIFO、overrun 和 backpressure | **软件策略可读，物理负载未知** | 两板峰值帧率、任务周期、FIFO 丢失计数和持续拥塞的观测结果 |
| A02.5 TX 完成、ACK 与取消 | **语义缺口确认，物理状态未知** | 区分排队、控制器完成、ACK 可观测状态及取消竞态的验收指标 |
| A02.6 bus-off 检测与恢复 | **检测源码确认，恢复未知** | 在独立总线注入单节点无 ACK 与真实 bus-off，记录故障标志、恢复时延及恢复后新鲜反馈 |
| A02.7 freshness 与 timestamp | **保守批次时标已证实，精度边界已知** | 评估两板帧率/调度抖动是否满足消费者期限，必要时另审逐帧时间戳能力 |
| A02.8 静默安全、资源冲突及 UART/RS485 顺序 | **默认静默与部分编译冲突拒绝已证实，整车安全未证实** | 完成 UART 消费者集成审查和 RS485 协调后，再确定总线启用授权、消费者所有权和组合拒绝条件 |

## 分阶段建议顺序与验收门槛

以下是审查建议，不是新接口合同。

1. **固定候选和对照。** 现有 9 项 Host 用例作为软件基线。为下一阶段两板正式 Robot、DJI bench、DM listen 和负向组合保留 preset、提交、构建退出码、镜像哈希及符号，分别验收明确拒绝的组合和现有 Robot 优先分支。
2. **先定共同 Classic 语义。** 用两板 ARM Debug/Release 核对帧 ID/DLC/标准数据帧限制、silence、过滤、FIFO 深度和发送排队结果。H7 只能按当前 Classic 配置验收，不得将结果记作 CAN FD 通过。
3. **独立总线接收与 ACK。** 在断开电机的隔离 1 Mbit/s 总线接活动对端和正确终端。双侧记录定序帧、数据、时间和计数。先验静默接收，再主动未使能零帧的线路帧/ACK。单节点无 ACK 与控制器明确 bus-off 分开执行和归档。
4. **过滤、积压与时效。** 分别对 DJI 掩码和 DM 精确 ID 输入匹配、非匹配、错误帧及高于 FIFO 处理能力的流量，检查 rejected/overrun 计数、batch 边界、反馈 freshness 和恢复时是否先读空。验证停止注入后能否恢复在线。
5. **多实例与多消费者设计门。** 在任何扩展实现前，用固定配置说明一个板上可用控制器、每个实例的 BSP 资源、消费者和 FIFO 唯一读取所有者。Host 验证无串读/丢路由/饥饿，ARM 构建验证资源冲突被拒绝；当前阶段不预设必须实现多实例。
6. **故障恢复与安全闭环。** 独立触发无 ACK、接收 overrun、bus-off 和 TX 队列占满。记录取消结果、错误状态、恢复时间、零命令入队、线路 ACK/帧完成、反馈重新有效和显式重新使能。最后在正式 Robot 静默模式复核组合与整车安全策略。无物理观测不得宣称执行器停止。

## 后续联合主控审批点

- 等 UART 公共边界先行完成，再联合审查 CAN 与 RS485 的资源所有权、端口生命周期和消费者语义。
- 确认首期公共能力是否限定 Classic CAN，且 H723 FDCAN 以 Classic 模式承载；CAN FD 独立留待能力、帧表示和板级证据完整后再审。
- 对单实例限制、多实例是否首期必须、过滤配置归属与多个消费者的 RX 分发策略作出明确决策。
- 核准错误可观察范围，特别是 no-ACK、控制器错误计数、bus-off、TX 入队/完成/取消和自动恢复。
- 评审 C `rmec_can_port_t` 结构体的 V1 初始化与 ABI 约束，并确认安全静默默认、主动发送授权和构建资源冲突门禁。
- 以独立总线真实证据通过后再冻结合同；本审查没有形成可供 RS485 复用的具体公开 API 原型。

## 参考与源文件清单

- 原始六层方案：[original-proposal.txt](original-proposal.txt)。其 CAN 端口示例、跨板共同能力、特殊能力扩展和按机器人配置实例位于第四节。
- 固定板卡参考索引：[reference/README.md](../../reference/README.md)。Board C：`59d12b1adcd321dbf1f9e9166aef5eb95ab657bf`；DM-MC02：`0ad8a919495c6da38f36b9352ca1118e490ef4c2`。
- 资源和时序依据：[can_bench.md](../modules/can_bench.md)、[board_c_reference_analysis.md](../hardware/board_c_reference_analysis.md)、[dmmc02_reference_analysis.md](../hardware/dmmc02_reference_analysis.md)。
- 应用证据与限制：[dual-board-validation.md](../development/dual-board-validation.md)、[execution-log.md](execution-log.md)、[architecture-gap-analysis.md](architecture-gap-analysis.md)。
- 核心代码：[rmec_can.h](../../components/can/rmec_can.h)、[rmec_can_rx.h](../../components/can/rmec_can_rx.h)、[stm32f407_can.c](../../platform/stm32f407/firmware/stm32f407_can.c)、[stm32h7_can.c](../../platform/stm32h7/firmware/stm32h7_can.c)、[board_c_can.c](../../bsp/board_c/board_c_can.c)、[dmmc02_can.c](../../bsp/dmmc02/dmmc02_can.c)、[robot_task.c](../../application/chassis/robot_task.c)、[can_bench.c](../../application/can_bench/can_bench.c)、[dm_listen.c](../../application/can_bench/dm_listen.c)。
- 现有相关 Host 用例：[rmec_can_bench_test.c](../../tests/unit/rmec_can_bench_test.c)、[rmec_can_filter_test.c](../../tests/unit/rmec_can_filter_test.c)、[tests/unit/CMakeLists.txt](../../tests/unit/CMakeLists.txt)。
