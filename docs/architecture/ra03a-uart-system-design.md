# RA-03a · UART 多实例异步收发与 System Core 分工

Issue #18 已于 2026-12-10 关闭；本设计中更早的 MC02 烧录 BLOCKED 快照已过期。UART 真实对端接收、丢包及恢复仍需现场验收。

2026-11-29，北京时间。设计提交供主控独立审核，实施待批准。审计起点为 `dec3f19a43d989d71e7ebb23f793b2b6a5302774`，专项分支 `codex/ra-03a-uart-design`。取证和构建在专项工作树完成，`H:/rm27/RM-EC` 用于读取接管索引和固定参考。板端连接、烧录、运行及真实对端均为 **NOT TESTED**。当时 DM-MC02 新镜像写入为 **BLOCKED**。Issue #18 已关闭，当前 UART 线侧仍待真实输入和采样。

建议保留同步 UART V1，设计一个支持 RX-only、TX-only 和全双工能力的实例化异步端口。首期只实现正式 DBUS、裁判所需的 RX，统一端口的异步 TX 合同在本报告定义，建议随首个实际发送消费者单独实施。首期由 MCU 后端采集字节、IDLE、错误及时间戳，由 DBUS 和裁判组件判断帧及数据有效性，由轮式 Robot 组合绑定两个 RX-only 实例。先沿用 IRQ 与已有控制任务，再用真实对端验证 921600 的 IRQ 预算。分层依据见[原案第 2–4、7–9、14–20 章](original-proposal.txt)、[六层依赖](overview.md)、[System Core](system_core.md)和 [UART V1](../modules/uart.md)。

## 1. 基线真实执行链

| 入口 | 代码与运行次序 |
| --- | --- |
| Board C 正式 Robot | 根 `CMakeLists.txt:23–56` 选择 `board_c`，`platform/stm32f407/firmware/CMakeLists.txt:37–68,90–97,169–174` 选 `_rtos_robot`、装入 CAN 和轮式组合。`platform/stm32f407/firmware/main.c:103–114` 初始化 System Core 并调用 `board_c_rtos_start`。`rtos/board_c_rtos.c:154–198` 在启动调度器前创建静态 Bootstrap 和 Robot 任务。调度后 Bootstrap 在 `:124–150` 将 System Core 切到 RUNNING，Robot 任务执行外设启动。 |
| DM-MC02 正式 Robot | 根入口选择 `dmmc02`，`platform/stm32h7/firmware/CMakeLists.txt:40–52,80–98,223–240` 选 `rtos/main.c`、`_rtos_robot`、CAN 和轮式组合。`rtos/main.c:198–255` 调 `rmec_system_init`，创建静态 Bootstrap 和 Robot 任务，再启动调度。Bootstrap 在 `:152–189` 执行 `rmec_system_start`，Robot 任务随后运行。当前两板均在 RTOS 入口按镜像宏直接调用 `rmec_wheeled_robot_create_task`。 |
| 同一轮式组合 | `robots/wheeled/firmware.cmake:1–31` 编译共享 `assembly.c`、`platform/robot_serial.c`、选定板的 `bsp/*/robot_inputs.c` 和底盘控制代码。`assembly.c:15–30` 选择 `bench.inc` 或 `RMEC_ROBOT_FIXTURE`，绑定 BSP 的 `rmec_board_robot_ports` 并创建唯一控制任务。`application/chassis/robot_task.c:29–40,114–122` 持有静态任务和端口，任务入口先 `start_input()`，再 `can->start(silent)`。默认 `silent=true`，`RMEC_CAN_BENCH_ACTIVE` 是显式 TX 选项。 |
| IRQ 到消费者 | 两板 `bsp/*/robot_inputs.c` 引入 L6 `robot_ports.h`，把平台时基、CAN、串口启动和读取合并进一张表。板级强 IRQ 符号覆盖向量表弱入口，`platform/robot_serial.c:30–114` 从寄存器取样。DBUS IRQ 按 IDLE 装入 18 字节最新帧槽，Referee IRQ 放入 512 槽环。`robot_task.c:42–66` 周期读取并行使控制超时。`robot_control.c:80–151` 用 `rmec_dbus_decode` 和 `rmec_referee_feed` 产生命令与有效状态，随后 `:153–173` 联合远控、裁判与电机反馈判定输出。 |
| 同步 V1 诊断 | H7 `firmware/CMakeLists.txt:117–129` 仅在 UART 诊断镜像链接 `components/uart/rmec_uart.c`、`bsp/dmmc02/dmmc02_uart.c`、`stm32h7_uart.c` 和诊断。RTOS `main.c:220–224` 创建 `dmmc02_uart_validation_create_task`。该任务独占 USART1，通过 V1 轮询 H7 ISR/RDR/TDR 与 TIM5，USART1 向量仍为弱入口。C 板 `bsp/board_c/board_c_diagnostics.c:24–32` 使用 `board_c_console_tx`，调用 V1，经 `stm32f407_board_io.c:42–89` 在 USART6 做诊断 TX。裸机 IST8310 另有 HAL 控制台。 |
| 独立 CAN 台架与条件支路 | 两板固件在 `RMEC_WHEELED_ROBOT` / `RMEC_CAN_BENCH` 分支中择一链接 Robot 或 `application/can_bench/firmware.cmake`，RTOS 也按此顺序择一创建任务。现有 CAN 台架用 `rmec_bench_can`、`rmec_bench_read_can`、DJI 反馈及独立控制循环，默认静默。`*-chassis-debug` 走 `RMEC_CHASSIS_EXAMPLE` 的调试器注入，`*-dm-listen-debug` 是专用只收入口。`can_bench.c:7–10,49–50,85–110,136–142` 还保留以 `RMEC_WHEELED_ROBOT` 为条件的旧串口消费者，包含最多 128 字节裁判读取、旧 `robots/wheeled/referee.c` 和 `robot_serial.h` 中旧式 `rmec_robot_serial_start()`。当前 CMake 顺序使它不可达，正式 BSP 只有内部 `start` 实现。两个独立台架 ELF 均仅有有关串口的弱向量。本次保留现行 CAN 台架路径，旧条件分支的处置另由主控决定。 |

正式 Robot 和独立 CAN 台架分别消费 `rmec_robot_can` 和 `rmec_bench_can`。`robot_control.c:59–77` 与 `application/can_bench/bench_control.c` 都经过 `components/can/rmec_can.h` 的 `rmec_can_rx_collect`。两板 CAN 后端是任务侧轮询，C 板 `stm32f407_can.c:58–78` 读 bxCAN FIFO0，H7 `stm32h7_can.c:48–65` 调 FDCAN FIFO0 取消息，CAN 消费链无需串口 IRQ 或新的 UART 端口。

现行 DBUS 需要先观察一次 IDLE 才能提交帧，长度必须恰为 18，短帧、超长或含 UART 错误的候选不提交。两个未读完整帧保留最新一个，时间戳取最后一个数据字节。`rmec_dbus_decode` 另外校验双开关和通道范围。控制应用要求遥控年龄 `<100 ms`，只有通过解码的输入才更新命令和守护时间。DBUS 串口错误当前没有独立的任务侧断流事件。

正式裁判组件使用 `0xA5`、小端长度、CRC8/CRC16 和命令 ID 重同步，支持最大总长 137 字节。其中 `0x0201` 的有效载荷 13 字节，`0x0202` 为 16 字节，解码使用该帧最后一字节的接收时间，包括扫描出嵌套候选时。未完成帧遇到下一字节间隔 `>=30 ms` 重置，应用侧两个有效状态各自以 `500 ms` 为失效门槛。串口错误或满环会清空待取字节并记录断流，任务先重置裁判解析和两个守护状态，再处理断点之后的字节。每次最多取 384 字节，保留积压供下次，有调度间隔 `>=50 ms` 时丢弃当次读取的数据。证据见[输入控制](../../application/chassis/robot_control.c)、[裁判解析](../../components/referee/rmec_referee.c)和[现行 IRQ 回放](../../tests/unit/rmec_robot_serial_test.c)。

## 2. 固定板级资源与差异

以下均为当前正式 RX 配置，PCLK、BRR 和线路速率为静态推导。DBUS 使用 8 数据位加偶校验，MCU 字长位计入校验位，因而设置为 9。所有正式 RX 的 GPIO 采用 AF、无内部上下拉。IRQ 数值来自构建所用 CMSIS，当前 NVIC 抢占优先级均为 5、子优先级 0。

| 板卡与用途 | 资源与寄存器 | 线路、所有权及固定参考 |
| --- | --- | --- |
| Board C DBUS | USART3 RX · PC11 AF7 · APB1 42 MHz · BRR 420 · `USART3_IRQn=39` | 100000 8E1，启用 RXNE、IDLE、PE、错误中断。官方固定 C 板 `20.standard_robot/Src/usart.c:55–69,150–189`、`application/remote_control.c:148` 佐证 PC11、偶校验、1 停止位和该 IRQ，但该例配置 `UART_WORDLENGTH_8B` 且优先级 4。例程用 DMA 双缓冲处理 DBUS，另见 `bsp/boards/bsp_rc.c:20–42`。RM-EC 保留现有 9 位硬件字长和优先级 5，实物输入需核实。 |
| Board C 裁判 | USART6 RX · PG9 AF8 · APB2 84 MHz · BRR 729 · `USART6_IRQn=71` | 115200 8N1，启用 RXNE 和错误中断。官方固定 C 板 `20.standard_robot/Src/usart.c:74–88,195–251` 的 USART6 为 PG14/PG9 115200 8N1，使用 DMA。PG14 是 V1 `board_c_console_tx` 及旧 IST8310 控制台 TX。即使引脚分离，两者共用 USART6、RCC/reset/BRR 和串口配置。正式 RX 与控制台须独占 USART6，`RMEC_BOARD_C_RTOS` 与旧裸机 IST8310 已有互斥，后续需检查所有启用 USART6 的实际路径并为新增组合保留所有权拒绝证据。 |
| DM-MC02 DBUS | UART5 RX · PD2 AF8 · D2PCLK1 64 MHz · BRR 640 · `UART5_IRQn=53` | 100000 8E2，启用 RXFNE、IDLE、PE、错误中断。固定 MC02 `例程/CtrBoard-H7_DBUS/Core/Src/usart.c:39–57,126–185` 为 UART5/PD2/9B/偶校验/2 停止位、IRQ 优先级 0。该例 `Core/Src/main.c:94–96` 启动 UART5 ReceiveToIdle DMA，`User/uart_bsp.c:40–56` 重启接收。V1.0 图纸 `2D图纸/原理图/CtrBoard-H7_V1.0-240124.pdf` 的反相电路输出为 `UART5_RX(PD02)`，与管脚图和代码相符，手册 SBUS 表另列 PC02。正式实现沿用现有板端物理映射、优先级 5 与 IRQ 接收。 |
| DM-MC02 裁判 | USART1 RX · PA10 AF7 · D2PCLK2 64 MHz · BRR 556 或 69 · `USART1_IRQn=37` | 默认 115200 8N1，`RMEC_DMMC02_REFEREE_921600` 选择 921600 8N1，启用 RXFNE 和错误中断。MC02 固定 `例程/CtrBoard-H7_ALL/Core/Src/usart.c:84–100,302–327` 佐证 PA9/PA10 与 921600 8N1，DBUS 例程 USART1 配 115200。RM-EC 只拥有 PA10 的正式 RX，V1 诊断拥有 USART1、PA9/PA10 AF7 和 APB1 `/1` 下的 1 MHz TIM5。`firmware/CMakeLists.txt:40–42` 已明确拒绝同镜像，优先保留此防线。 |

固定参考以主工作树本地 Git HEAD 核对，Board C 为 `59d12b1adcd321dbf1f9e9166aef5eb95ab657bf`，MC02 为 `0ad8a919495c6da38f36b9352ca1118e490ef4c2`。使用上述路径在固定提交取证。C 板现行时钟树见 `platform/stm32f407/firmware/main.c:64–82`。MC02 当前 HSI 64 MHz、复位分频与两个 USART kernel mux 的 APB 默认值有别于厂商 ALL 工程的 120 MHz，编程前须读取或校验实际 mux、预分频与 oversampling。按 PCLK、预分频 1 和 BRR 推得三种裁判波特率分别约为 115226、115108、927536，较配置值约 +0.02%、−0.08%、+0.64%，实际时钟和裕量需测。后端初始化应明确配置本实例自己的寄存器，H7 共享 USART mux 和 GPIO bank 时钟按共享资源处理，避免对其他 USART 或 GPIO 使用者造成副作用。MC02 RS485 USART2 在 PD4/PD5/PD6，和 UART5 共 GPIOD 及 USART234578 时钟选择组。对 UART5 按实例重置，只在拥有该共享 mux 设置权且组内使用者兼容时修改。依据见[参考索引](../../reference/README.md)、[C 板分析](../hardware/board_c_reference_analysis.md)、[MC02 分析](../hardware/dmmc02_reference_analysis.md)和[时钟差异表](../hardware/platform_comparison.md)。

C 板已复现两个 USART6 所有者的合编。`f407-robot-debug -DRMEC_BOARD_C_SENSOR_DIAGNOSTIC=ON` 同时创建 Sensors 与 Robot 任务。传感器任务在 `tests/hardware/board_c_sensor_validation.c:87` 调 `board_c_console_write('C')`，V1 在 USART6 RCC 已启用时返回 `BUSY`，随后也无共享寄存器生命周期合同。该组合的编译与符号存在已确认，实际运行顺序和冲突表现为 **NOT TESTED**。推荐在迁移的两板 CMake 中明确拒绝这组配置，单独诊断镜像保留。

C 板向量表为 `startup_stm32f407xx.s:185,217,384–385,480–481`，H7 为固定 SDK `device/Source/Templates/gcc/startup_stm32h723xx.s:184,200,456–457,501–502`。F407 读 SR 后读 DR 的清除行为有固定 `8.USART_receive_and_send/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_uart.h:470–496` 的宏佐证。H723 读 ISR/RDR、写 ICR 和 RXFRQ 的实例行为可与 `stm32h7_uart.c:186–218`、固定 CMSIS 位定义交叉检查。实施前按实际芯片修订核对 F407 的 RM0090、DS8626、ES0182 和 H723 的 RM0468、DS13313、ES0491，重点复核状态位与数据读取次序、H7 清除和使能确认、共享时钟选择及 IDLE 边缘。**UNKNOWN** 项包括当前实际接收器输出格式与电平、MC02 当前 PCB 修订和 P10 针序、现场裁判设备版本和各速率支持、适用硅修订勘误与组合状态下可证明的 IDLE 先后。MC02 手册 V1.1 的 P10 针序与有记录的 REV V1.0 实物冲突，接线以当前板实物、板图和测量核对。正式 DBUS/裁判均缺当前硬件运行记录。历史 V1 同板回环和 C 板 console TX 只支持各自历史范围。 [UART 诊断证据](../modules/uart.md) · [执行日志](execution-log.md)

## 3. 公共端口取舍与层间边界

| 方案 | 代价和可保留约定 |
| --- | --- |
| V1 兼容扩展 | 保持现有签名并为 V1 加可选异步操作可少一个外设类型，但同一对象须在轮询与 IRQ 间互斥，旧后端、静态初始化、ready/last transfer 状态、轮询超时与收发字节数都要保持原有含义。事件、断流、IRQ 注册及 stop/start 仍需新合同。用 V1 的阻塞/零等待轮询实现正式连续 RX 会丢失 IDLE 的顺序，H723 睡一个 tick 也有明确的 FIFO 溢出风险。 |
| 独立的异步 UART 实例（建议） | 复用 BSP 资源归属、`rmec_status_t` 和 V1 的线路字段含义。共同生命周期和方向能力支持后续 TX，首期只链接 RX 操作和存储。TX 用附加能力接口接入同一实例，V1 继续提供同步调用。一个物理 USART 只有一个拥有者。 |

- **L2** 持有系统启动状态、RTOS 静态任务创建规则、上下文判定、时基及 Error Manager。在 RTOS 镜像中 Board C 用 TIM7、MC02 用 TIM23 产生 HAL 毫秒，SysTick 属于 FreeRTOS。为收集时间戳绑定与 `rmec_time_now_ms()` 同一纪元、可在 ISR 使用、常数时间且无等待的读时函数。当前两板的来源均为 `HAL_GetTick()`。延时和 Error Manager 写入留在允许阻塞或记录的任务上下文。`rmec_system_init/start` 继续管理现有 System Core 状态，启动装配通过静态启动项/回调传入 L2，既有诊断创建顺序和失败策略由真正的组合入口接线。
- **L3** 由 BSP 声明 USART、所支持方向的引脚和 AF、IRQ、时钟来源与独占权。MCU 后端拥有寄存器操作、错误清除和 IRQ 投递，公共端口拥有实例生命周期以及各方向的可观察状态。BSP 导出独立板端口或其绑定，L6 头文件和 CAN/时基组合从 `robot_inputs.c` 移出。清除 USART 自己的 pending 和使能，保留共享时钟使用者的有效租约。
- **L4** 由 `components/dbus` 完成 IDLE 定界、候选和解码，由 `components/referee` 完成字节流解析、CRC、子状态和自己的帧间超时。两者接收通用事件和时间，不依赖 IRQ、HAL、FreeRTOS 或板名。
- **L6** 在 `robots/wheeled` 注入两个 RX 实例、时基、CAN 和运行参数。由现在这一个 Robot 控制任务持有端口，启动失败保持输入无效并报告来源。L6 决定新鲜度、主动解除 arm、重启授权及输出条件。默认静默与有效遥控、两类裁判状态及电机反馈的联合判定沿用现行行为。

## 4. 建议合同与故障顺序

接口形状供主控审查，名称后续统一。`components/uart` 的异步实例共享静态上下文、`init(profile)`、`start()`、`get_status()`、`stop()` 与 `deinit()`。线路配置包含速率、数据位、校验、停止位和启用方向。BSP 提供支持方向，配置超出绑定能力返回 `NOT_SUPPORTED`，组合校验时即可发现。板资源描述、硬件后端和 IRQ 服务函数私有化。首期的 RX 能力含 `drain(out, capacity, &count)` 与可选 IDLE，TX 操作按 §5 通过附加能力接口绑定到同一实例。状态快照在配置和启动之前也可读，包含生命周期、当前接收流代次、错误掩码和诊断计数。RX 数据输出由下列三类事件组成。

| 事件 | 可观察字段及顺序 |
| --- | --- |
| `DATA` | 一个有效数据字节、`uint32_t` 毫秒接收时间戳、流代次。时间戳取 IRQ 读到的字节，以同源无符号减法做年龄判断，零是合法值。其精度受 1 ms 量化、IRQ 延迟、硬件缓冲积压和 HAL tick 连续性约束。 |
| `IDLE` | 可选硬件边界及流代次，保持它与 DATA 的顺序。DBUS 帧时间取候选最后一条 DATA，IDLE 本身不产生数据或更新时效。裁判端关闭 IDLE 事件，按解析器处理帧。 |
| `GAP` | 流代次、原因掩码（ORE/FE/NE/PE、软件积压、时序歧义等）、检测时间和已知丢弃数。软件清环或硬件错误时，GAP 优先于该代次首个存活字节，即使没有数据也可读到。连续丢失在尚未交付时允许合并一个标记，累加诊断并保留最新代次和原因。硬件无从计数的线侧丢失独立标 UNKNOWN。 |

**队列和部分进度。** 每个实例有一名 IRQ 生产者和一名前台/任务消费者。两者共享预分配数组，使用统一的小临界区协议更新索引、代次和待报断流。M4/M7 首选屏蔽并恢复先前 PRIMASK，最宽临界区只读写一个事件槽或控制字段，不包含循环、等待、解析、错误管理或日志。ISR 不调用 FreeRTOS，保持 NVIC 5 与两板 1 kHz 内核现状，暂不添加通知和任务。禁止依赖 `volatile` 充当发布屏障。ISR 预备数据和戳后一次性提交，任务取副本后才对外解析。`drain` 在调用时提供固定容量，返回已转移的有序前缀和精确数量，未写的输出保留。`OK` 可为 0 条，空读没有直接故障含义。非零容量需有效独占缓冲区，`count` 必须有效且独立，先置零。容量 0 不读取或确认断流。数据线路错误通过 GAP 交付。硬件故障在状态快照明确显示，待发终止标记仍可在 `FAULTED` 查询或读取，随后空读返回硬件失败。若在部分读取后发现终止故障，返回已交付的前缀和终止状态，调用方处理前缀的诊断并按终止语义禁止使用旧控制数据。

**积压和交接。** 以可用 511 字节裁判缓冲和原有清环策略开始。遇满环时丢弃未消费数据与触发字节，确认所有旧索引失效，再发布 GAP，后到数据可进入新代次。使用侧带待报 GAP 可在满环时保留断流。硬件错误使用同一规则，计数原子保护，分别记录已知丢弃、事件数、按原因计数和高水位。`drain` 每读取一项均重新观察 GAP。如果本轮取了旧数据后发生 GAP，L4/L6 先前解析的部分状态和待发布控制输入也必须作废。消费方在本轮控制决策前再比对代次，失配按断流处理并保留 inhibit。之后发生的 IRQ 留待下一次调度观测，记录这个任务间隔的上限。已有调试器观察量 `rmec_referee_rx_{dropped,high_water,gaps}` 和任务侧 `max_age_ms/stale_bytes/drain_limit_hits/stream_gaps` 保留含义和观察途径。裁判线空闲仍由协议和应用的时效判断处理。

L6 发现 `>=50 ms` 的调度间隙时继续停用本轮输入。建议把本轮恢复时刻作为 L6 输入的最低可接受时间戳，跨轮丢弃快照之前及同一毫秒的积压，后一毫秒可用新帧建立可信状态。用回绕安全的短区间比较，保留每轮解析上限和陈旧计数。这防止恰好超过 384 字节的旧积压在下一轮重新喂活裁判。时基暂停或不可确认时禁止发布新鲜控制数据，由 L2 的时间源和调度观测报告，L6 按故障门控处理。

**寄存器错误清理与 IDLE。** F407 按一次 SR 快照及所需的一次 DR 读取，清除相应 RXNE、IDLE、ORE、FE、NE、PE，不以通用写零代替。SR→DR 读之间若线侧到达导致快照归属含糊，禁止把未能确认的字节当作可信输入，验证清除后新 RXNE 能继续触发。H723 基于 ISR 快照读取已就绪的 RDR，通过 ICR 对应 `*CF` 清除已观察标志。确有失步时按手册执行 RXFRQ 或有界丢弃待读数据，计入可知的丢弃前缀。禁止无界 ISR 清空或复位共享时钟。第一版保持基线 FIFO 关闭。若使用 FIFO，另行证明阈值、顺序、刷新和 IRQ 单次工作上限。对同一快照含 DATA 与 IDLE，基线按 DATA 后 IDLE 处理。建议实施时只在能证明数据归属于 IDLE 之前时保留这一路径，证据不足则产生 GAP，丢弃歧义候选并等待干净边界。任何与错误共现的数据都不得供协议层使用。若 IRQ 源清除后持续重入、外设/时基失效或设置确认超时，立即屏蔽该端口 IRQ，置 `FAULTED` 并由任务报告。

**协议恢复与控制。** DBUS 在 start/GAP 之后先等待一个干净 IDLE，再接受完全处于同一流代次、由下一干净 IDLE 结束的 18 字节。短帧、长帧及非法内容不刷新时效。一次任务中有多条完整候选时保留最新一条，再验证年龄和解码，以保持当前最新槽语义。裁判遇 GAP 清除候选和两个有效状态，从下一条完整 CRC 正确帧恢复对应的单个状态，状态与功率均重新收到后才可解除输入 inhibit。旧值可用于诊断，纵向状态的新鲜度依据当前代次的有效帧。普通 CRC 错误与无流量继续使用现行超时语义。建议明确 UART 断流和显式停止时在本次决策使相应输入无效并清 arm，原始时间不改写。短暂线路错误可由后续可信帧重新上线，重新允许运动须同时满足其他控制条件和显式重新 arm。硬件终止由拥有者完成受控重启。恢复阶段继续保持静默默认值。

### 实例生命周期与物理所有权

多实例以 BSP 静态绑定为单位。每个逻辑端口各有配置、方向能力、队列、状态和运行代次，以板内物理 USART 标识独占 claim。Board C 的 USART3 和 USART6、DM-MC02 的 UART5 和 USART1 分别能独立运行，资源表仍须核对共享时钟与 GPIO bank。一个 claim 统一管理该 USART 的 TX/RX、IRQ、RCC/reset 和线路配置。RX-only 或 TX-only 仅配置本方向的引脚，同时占有整个实例。两个对象不能分别持有同一 USART 的 TX/RX，即使引脚不同、配置完全相同或使用时间暂时错开。未来若实物和业务批准裁判上行，单个全双工实例用同一线路配置同时提供两个方向，由一个任务拥有并在上层串行仲裁业务；DBUS 和裁判的现行绑定均为 RX-only，后续开启任一 TX 都需核实引脚、板上电路和协议。

| 操作/状态 | 建议确定行为 |
| --- | --- |
| `init` · UNINITIALIZED → STOPPED | 平台时钟就绪后由同一所有者调用。先验证配置、时间源和所有资源，再原子取得实例、引脚、IRQ 与共享时钟租约，以 IRQ 和收发均关闭的状态配置。重复返回 `BUSY`，互斥冲突不修改现有拥有者寄存器或状态。配置失败反向释放本次已取得资源。硬件状态无法确定时保持隔离并保留租约进入 `FAULTED`，直到能成功释放。 |
| `start` · STOPPED → RUNNING | 任务或允许的裸机前台显式调用。清前代未读 RX、GAP、寄存器残留和 NVIC pending，更新运行与 RX 代次，置初始未同步状态，再按配置使能方向及 NVIC。TX 空队列保持 TXE/TC 中断关闭。启动失败返回具体状态并保持 STOPPED 或进入 FAULTED。重复 start 返回 `BUSY`。若是组合启动、第二端口失败，回滚第一端口并保持两路输入门控。CAN 启动失败时亦停止已开启 RX，保留诊断。 |
| `stop` · RUNNING → STOPPED | 有尚未终结的 TX 请求时无副作用地返回 `BUSY`，由拥有者按 §5 等待或取消，必要时执行有界故障隔离。停止时同步屏蔽 IRQ 和收发、清理标志/pending、作废未读 RX 并推进代次。`STOPPED` 上可重复调用，`FAULTED` 上可确保硬件隔离并保留根因。STOPPED 的 `drain` 返回 `NOT_INITIALIZED` 和零进度。任务显式通知 L4/L6 作废当前数据。租约和诊断计数保留至 deinit。 |
| `deinit` · STOPPED/FAULTED → UNINITIALIZED | RUNNING 时返回 `BUSY` 并要求先 stop。清理该实例 IRQ/外设，复位自身设置，释放独占引脚与可释放的时钟，最后释放租约。释放失败保留 FAULTED 和实际占用。未初始化的 stop/deinit 返回 `NOT_INITIALIZED`。回到 UNINITIALIZED 后再配置或交给其他所有者。硬故障恢复执行 `stop → deinit → init → start`，正常受控停用可以 `stop → start`。 |

所有公开操作由一个拥有者串行调用，ISR、屏蔽中断、RTOS 暂停调度时拒绝使用。`init` 允许在已初始化的平台上调度启动前运行，RTOS `start` 和 `drain` 要求正常调度及源时基可推进。换所有者先停止并释放再外部同步移交，ISR 入口只服务当前已发布的 RUNNING 实例。V1 仍保有自己 0–256 字节、0–1000 ms、同步前缀、TX 接受与 TC 区分、重配置和 deinit 的行为，尤其保留 H7 TIM5 和 F407 诊断的原有路径。公共资源仲裁应在静态组合互斥基础上防止第二个真正的配置者，首轮可用板内静态 claim 和可验证的已启用状态，避免跨总线全局注册器。

CAN、RS485 可复用单实例或独占资源的所有权、失败回滚、可验证的交接顺序、故障后旧进度失效和显式重启原则。CAN 自己定义帧、接受过滤、FIFO、发送入队及确认、bus-off。RS485 自己定义方向、DE/RE、TC、电气周转和协议重试。具体 API、错误解释和恢复归各自专项。

## 5. 异步 TX 合同及实施边界

首版报告定义了接收事件和 V1 兼容性，缺少异步发送的缓冲所有权、线侧完成和取消合同。首期正式监听只有 RX 需求。`platform/robot_serial.c:122–138` 的两路 `CR1` 仅使能接收，`application/chassis/robot_control.c:120–151` 只读取输入，控制命令通过已有 CAN 路径发出。建议先锁定共同实例和生命周期，再按实际发送消费者确定请求大小、队列深度和服务期限。首期公开方向能力可查询，但只提供 RX 操作，全双工绑定和 TX 能力接口进入独立工作包。这样正式镜像无需为未启用的 TX 分配队列、安装额外中断源或引入 DMA。

### 与现有发送路径的衔接

| 基线证据 | 需要保持的行为 |
| --- | --- |
| `components/uart/rmec_uart.c:82–157` 与 `rmec_uart.h:50–63` | V1 `rmec_uart_write` 同步返回本次被外设接受的前缀，容量 0–256 字节，超时 0–1000 ms。调用者只在调用期间借出缓冲区，零超时执行即时报文探测，正超时共享整次调用期限。外设已接受的字节可能仍在线路上发送。保留返回码、部分进度、历史状态和上下文约定。 |
| `platform/stm32f407/firmware/stm32f407_board_io.c:42–89`、`bsp/board_c/board_c_io.c:4–8`、`board_c_diagnostics.c:21–34` | Board C console 用 PG14 AF8 / USART6 / 115200 8N1 TX-only。TXE 就绪后向 DR 写一个字节，configure/deinit 在 TC 前可返回 `BUSY`，诊断用有界重试等待 deinit。PG9 裁判使用同一 USART6，迁移时新增合编拒绝。 |
| `bsp/dmmc02/dmmc02_uart.c:7–18` 与 `platform/stm32h7/firmware/stm32h7_uart.c:57–74,79–168,172–184` | MC02 V1 的 PA9/PA10 AF7 同属 USART1，固定诊断使用独占 TIM5。后端启用 FIFO，在 TXE/TXFNF 就绪后写 TDR，重配或正常释放等 TC。正式 PA10 裁判与 V1 互斥。V1 的同步 `accepted` 不接异步 `submit` 的入队数量，也不以等待 TC 改写其延时期望。 |

### 请求、进度、取消和错误

| 合同 | 建议行为 |
| --- | --- |
| 提交与缓冲所有权 | `submit(data, length, &request_id)` 由实例拥有者调用，固定容量，非阻塞。先预留静态请求槽和一条终结结果，在临界区外复制整条请求，再在短临界区检查代次与状态并一次发布。IRQ 只读已发布槽，故障导致发布失败时释放预留。成功返回唯一标识及全长已入队语义，调用者返回后即可复用源。空间或结果槽不足返回 `BUSY`，不入队、不消费标识。零长度或超容量请求返回 `INVALID_PARAM`，缺少 TX 能力返回 `NOT_SUPPORTED`。成功提交后按 FIFO 出队，只允许一条请求进入外设。请求标识绑定运行代次与序号，复用前确认无旧结果和待处理 IRQ。 |
| 硬件进度和完成 | `tx_get_status(id)` 读取 `length`、`loaded`、终态和原因。`loaded` 是已写入 DR/TDR 或硬件可证明接收的前缀。IRQ 在 TXE/TXFNF 时供数，每次工作有界。送入最后一字节后关送数中断，确认当前请求对应的 USART TC，才发布 `COMPLETED`、`wire_completed=length`，再启动下一条请求。TXE、FIFO 有空间、DMA TC 只证明各自阶段的进度。USART TC 对应最后一个停止位结束，不提供对端确认。F407 与 H723 分别按各芯片的 SR/DR 或 ISR/ICR 规则清理陈旧 TC，处理最后一字节与 TC 紧邻的竞态，防止把前一请求的 TC 用于当前请求。 |
| 取消未启动请求 | `cancel(id)` 原子撤出排队项，发布一次 `CANCELLED`，`loaded=wire_completed=0`。取消已终结或未知标识返回明确结果，禁止生成第二终态。取消请求与 ISR 成功完成竞态时，以同一临界区内已经提交的状态为准。 |
| 取消进行中请求 | 在同一小临界区停止送数并记录 `loaded`。正常取消允许外设继续发完已装载的前缀，等 USART TC 后发布 `CANCELLED`，`wire_completed=loaded`。取消返回表示取消已受理，后续等终态。没有可归属的 TC 时，线侧最多只能报告可证明的已完成下界，尾部标 UNKNOWN。拥有者按同一时基服务截止时间，逾期仍无法确认 TC 时进入有界故障隔离并发布 `FAILED`，不得报告已取消完成或继续下一条。重试及前缀导致的协议恢复由调用者决定。 |
| 错误与结果交接 | 每个已接受请求恰有一条 `COMPLETED`、`CANCELLED` 或 `FAILED`。记录标识、发生时标、`loaded`、已确认线侧前缀或其未知尾部、原因及端口状态。配置的送数停滞或 TC 等待期限到达时，走同一故障隔离，区分送数超时、TC 超时和硬件终止原因。终态保留到拥有者通过 `take_result` 取走，查询不消费，结果槽满对新提交施加背压。默认任务轮询结果，若实际消费者需要回调，由拥有者在任务上下文取结果后通知，回调在临界区外运行。结果在 STOPPED/FAULTED 仍可读，`deinit` 在有未领取结果时返回 `BUSY`。 |

**并发与恢复。** 单一 task/前台拥有者串行执行 `submit`、`cancel`、取结果及生命周期。多个业务生产者经拥有者排队。每个 USART 仅安装一个强 IRQ，判断已启用的来源，先处理 RX/错误再执行有界 TX，不让 TX 排空循环阻塞 RX。普通 RX `GAP` 只推进 RX 流代次，保留全双工实例的 TX 请求。可隔离的 TX 取消只停止供数并等自己的 TC，保留 RX。涉及 RCC、复位、外设时钟、共享 IRQ 无法清理或强制中止的故障使整个实例 `FAULTED`。停止两方向，挂起新请求，已接受未终结请求各产生失败结果，RX 发布终止 GAP。必须等 IRQ 或未来 DMA 不再访问内存后才能释放实例。若无法隔离，保留 claim 并报告失败。正常停用要求等全部 TX 终结或取消后再 stop。硬件恢复按 `stop → 取完终结结果 → deinit → init → start` 显式执行，禁止隐式重发。逻辑截止时间用任务服务检查，发现延迟取决于实际调度间隔，实施时测定队列长度、允许等待和故障隔离的时限。

**FIFO 与 DMA 资源审查。** 首期正式 RX 沿用 FIFO 关闭的 IRQ 路径。未来 TX 可从有界 TXE/TXFNF + TC IRQ 开始，硬件 FIFO 需复核全双工时共用 `FIFOEN` 对 RX 阈值、错误清除和延迟的影响。采用 DMA 前必须建立按实例和镜像的 request/stream/IRQ、缓存与内存域、缓冲生命周期、停止确认及部分进度对应表。固定 MC02 `例程/CtrBoard-H7_OV5640/Core/Src/usart.c:122–155` 的 USART1 TX 为 DMA1 Stream1 / request 42。基线 `platform/stm32h7/firmware/stm32h7_spi.c:269–323` 的 SPI2 候选占 DMA1 Stream0/1、DMAMUX 39/40 并定义强向量，照搬该 USART1 TX 配置会与 SPI2 TX 冲突。Board C 固定参考中 USART6 TX 用 DMA2 Stream6/Channel 5，亦须按目标镜像重新核查。DMA 中断完成后仍以 USART TC 判定线路完成。具体映射、波形和性能均留待单独实施验证。[MC02 参考分析](../hardware/dmmc02_reference_analysis.md) · [Board C 参考分析](../hardware/board_c_reference_analysis.md)

## 6. 容量、CPU、积压

| 当前生产与消费依据 | 推导和第一版建议 |
| --- | --- |
| DBUS 100000 8E1/8E2，18 数据字节，分段由 IDLE 给出 | 线速分别上限约 9091/8333 字节每秒，一个 18 字节候选约 1.98/2.16 ms，不含帧间间隔。静态 64 槽的候选队列可用 63 条，按连续字节约 6.9/7.6 ms，记录 IDLE 时它也占槽。连续合法帧至少占用一个 IDLE 线路时间，正常 3 ms 任务间隔有余量。需测不利相位、异常短突发和最高积压；超过边界发 GAP。建议每次至多 63 条，L4 保留 18 字节候选和最新完整帧。 |
| 裁判 115200/921600 8N1，当前可用 511 字节，任务每次 384 字节，周期合同 3 ms、预算 2 ms | 线速上限 11520/92160 字节每秒，3 ms 到达约 35/277 字节，384/3 ms 为约 128000 字节每秒的纸面消费量。持续满速时 511 字节约容纳 44.4/5.54 ms，384 字节约等于 33.3/4.17 ms 的线侧数据。基线实际以 `rmec_delay_ms(..., 2)` 在工作后延时，执行时间和调度抖动会增加间隔。921600 在 5 ms 到达约 461 字节，单轮上限留下约 77 字节，连续这种间隔必然积压；调度断点 50 ms 远大于该缓冲容量。建议保留 511/384，保留逐字节时间戳和清环可观察值。 |
| 既有 IRQ、两板 RAM 和 IRQ 延迟 | 裁判 512 槽按分离 `uint8_t` 字节和 `uint32_t` 时间戳为 2560 B，可加少量侧带状态。DBUS 64 槽若每条按 8 B 对齐约 512 B。内存以 MAP 实测为准，避免把每字节诊断或代次字段膨胀到整个环。H723 64 MHz、921600 连续 8N1 下字节间约 10.85 µs，约 694 个核心周期/字节，另有 DBUS、抢占、临界区、解析和任务预算。裁判旧台架支路的 128 上限未计入正式吞吐。 |

这些是静态估算，**IRQ 持续吞吐、任务 WCET、缓存高水位及实际对端数据率均 NOT TESTED**。验收记录 DWT 或逻辑分析仪测得的最大 ISR 和 IRQ 屏蔽时间、ORE、任务间隔与执行时间、解码成功和环高水位。若 921600 参考压测超限，先区分外设 IRQ 服务延迟、协议处理和任务排队。仅增加环容量无法弥补持续处理不足或硬件 ORE。DBUS 的可靠定界和裁判的正式速率配置都应保留。需要 FIFO 或 DMA 时另提性能实施项，H7 厂商 UART5 DMA1 Stream1 与 USART1 Stream0 的候选映射和现有 SPI2 DMA1 Stream0/1 重叠，需核查请求、内存域、Cache、取消及有效前缀。

## 7. 后续最小实施拆分

| 顺序 | 文件及实施边界 |
| --- | --- |
| 1 · 端口合同和 Host | `components/uart/` 新增异步实例、方向能力和 RX 操作及构建目标，`rmec_uart.{h,c}` 与 V1 后端维持原行为。`tests/unit/CMakeLists.txt` 增加双实例独立性、独占 claim、生命周期、事件队列和时基替身。先固定可重放的现有 DBUS/裁判/V1 观测量。 |
| 2 · 两个 MCU 和板级资源 | `platform/stm32f407/firmware/`、`platform/stm32h7/firmware/` 新增各自异步 UART 后端。`bsp/board_c/robot_inputs.c`、`bsp/dmmc02/robot_inputs.c` 和必要的 BSP 头导出独立静态资源/端口及单一强向量。两板 `firmware/CMakeLists.txt` 与 `robots/wheeled/firmware.cmake` 显式链接、保留两个速率和冲突检查。在切换提交前保留现行 Robot 路径，避免双向量与双所有者。 |
| 3 · 同一切换提交完成两板 | `components/dbus/` 接入 18 字节定界与最新帧语义，`components/referee/` 保留正式解析并提供显式清部分帧/失效入口。`robots/wheeled/assembly.c` 构造应用端口；`application/chassis/{robot_ports.h,robot_control.c,robot_task.c}` 接生命周期、有限字节预算与诊断。`platform/robot_serial.{c,h}` 的正式路径退出链接，先检查全部入口再决定删除旧文件。独立 `application/can_bench/{can_bench.c,firmware.cmake}` 及旧裁判向量随原样回归，旧条件支路留待审批。 |
| 4 · L2 静态组合入口 | `platform/stm32f407/firmware/main.c` 与 `rtos/board_c_rtos.{c,h}`、`platform/stm32h7/firmware/rtos/main.c` 和两板 `firmware/CMakeLists.txt` 把镜像任务选择上移到板端顶层组合，L2 runtime 接收静态注册入口。按真实启动顺序创建任务和启动内核，保留普通裸机、RTOS、诊断、Robot 与独立台架。`components/system` 复用现有状态、时间和错误管理。新增的启动合同只服务目前有用的接口，禁止将 USART 资源或协议扔给 L2。此步骤可在第 3 步验证通过后单独审批。 |
| 独立 TX 包 · 依赖第 1、2 步的 UART 合同 | 首个发送消费者与板级 TX 接线确认后，在 `components/uart/` 加 TX 能力接口，以同一个实例、方向校验、时基、状态、运行代次和 claim 接入 MCU IRQ 后端及待选 BSP。按 §5 扩展 stop/deinit 与错误交接，再集成该消费者。它不阻塞正式 RX 切换，也无需等待 L2 静态入口重构，只依赖现有 L2 时间与上下文合同。DMA 另做资源与实现审查，CAN/RS485 专项各自定义其总线 API。 |

## 8. 验收矩阵

| 阶段 | 通过条件 |
| --- | --- |
| Host 正向 | 两板三种 UART 裁判配置重放真实 vector 入口与业务。验证无数据、时间戳 0 和回绕、IDLE 后最后字节戳、首次对齐、两帧取最新、状态/功率向量、分批读取及次轮完整恢复。保住现有 511 高水位、512 个输入字节时全环清空的观测量和 384 字节排空边界。V1 的进度、TC BUSY、TIM5 环绕、错误恢复和前后台上下文全回归。Robot 默认静默，CAN 独立路径保持测试对控制及发送门控的覆盖。 |
| Host 负向 | DBUS 17/19 字节、错误与 IDLE 共现、共 pending 歧义、启动/恢复途中残帧和非法开关/通道。裁判坏 CRC、嵌套 SOF、只恢复一种消息、30 ms 字节间隔、500 ms 陈旧和 50 ms 调度断点。注入 ORE/FE/NE/PE、纯 GAP、满环丢弃及 IRQ 在 drain 或决策前插入 GAP，预填输出验证部分前缀。覆盖非法配置、双 claim、多次 start/stop、关闭后的 pending IRQ、启动回滚、硬故障终止、释放失败和显式重启。验证历史戳不刷新、默认静默和重新臂使条件。 |
| 独立 TX 包验收 | Host 覆盖两物理 USART 同时运行、同 USART 跨方向 claim 拒绝、RX-only/TX-only 方向校验、请求复制、满队列和完成槽背压、IRQ 与取消竞态、TC 前暂停、过期 TC、部分前缀、终态唯一、TC 超时升级、全双工局部错误与整实例重启。ARM 查首期正式镜像无 TX 队列和 TX IRQ 使能，TX 候选查单一强向量与队列 RAM。授权板测用独立串口源/接收器与逻辑分析仪对照 TXE/USART TC/最后停止位，检查取消的线侧前缀、两个实例并行、满双工下 RX 断流计数、停止与重启。V1 保持原发送返回、部分进度和 TC 前 deinit BUSY 的回归。 |
| ARM | CMake ≥3.21、Ninja、ARM GCC 13.3.1 基线。Board C 需要固定参考中 `11.ist8310` HAL/CMSIS 与 `14.CAN` CAN HAL，运行 `cmake -P tools/setup/board-c-deps.cmake` 可准备固定快照。H7 用 `tools/setup/dmmc02-deps.cmake` 固定的 CubeH7/CMSIS/Device/HAL，FreeRTOS 两板用 `tools/setup/dmmc02-freertos.cmake` 固定 `89592801dd8b73329a7583719b7e3567b50910e5`。独立目录配置、编译 `f407-robot-{debug,release}`、`dmmc02-robot-{debug,release}`、`dmmc02-robot-referee-921600-debug`、两板 `*-can-bench-debug`、`*-chassis-debug` 与普通 RTOS。既有 H7 V1 的 `dmmc02-rtos-debug -DRMEC_DMMC02_UART_DIAGNOSTIC=ON` 和裸机诊断构建。Robot + UART 诊断应报 USART1 冲突，Board C USART6 冲突的支持组合也须拒绝。核对 ELF IRQ 强符号唯一、无旧路径或双注册、MAP RAM/栈、HEX 装载地址和实际擦除扇区边界。 |
| 真实板、真实遥控 | 两板以版本、镜像 hash、接收机型号和连线记录开始，默认静默且无驱动负载。用逻辑分析仪从板端 RX 核对电平、反相、100000、偶校验、18 字节与板间停止位差异。持续采集已知中位、方向和开关，标签对应最后字节毫秒与控制是否刷新。拔插或关闭接收机并注入短帧/坏校验，确认失效、首个干净边界与完整帧恢复，观察输出门控、计数和显式重新 arm。 |
| 真实板、真实裁判 | C 板 115200、MC02 两种速率分别测试，先记录真实对端协议版本和物理层，抓取与 `0x0201`/`0x0202` 对应的 CRC、长度、值和时间并对照解析。覆盖正常、断流恢复、单一子状态、坏帧后重同步且无提前启用。实际对端若只支持一个 MC02 速率，另一速率记录为 **NOT TESTED（真实对端）**，串口源回放单独记。对每个速率另用独立受控串口源执行连续/突发至线速、队列满、调度失速和硬件错误注入。默认建议各正常工况连续至少 60 s，各错误及 stop/start 至少 10 轮，记录无注入时的计数零增长和经注入时的期望增量、最大延迟、可重复性及恢复。60 s 和 10 轮为待审核的采证基线。 |

实板需独立记录连接、写入、运行和对端证据。MC02 的 RA-02 写入准入必须由主控按独立完整扇区读回、镜像身份、可恢复的写入范围及写后逐字节读回证据放行。当前设计和 ARM 构建可先审查，任何新 MC02 Robot/V1 镜像的实板测试依赖准入。Board C 后续也要按候选 HEX 与核实完整扇区的备份/恢复范围处理，接管报告记载其 Sector 1 有未知来源字节。本轮采用只读接管索引 `H:/rm27/RM-EC/out/takeover-20261129/takeover-report.md`，RA-01 专项已有 CI 通过信息，正式合入由主控安排。 [Flash 工作流](../development/dmmc02_debug_workflow.md) · [Flash 读回技能](../../.agents/skills/rmec-flash-readback/SKILL.md)

## 9. 软件证据与主控决策

- **Host PASS**。独立目录 `out/ra03a/host`，MSVC 14.44、Ninja，`cmake --preset host-debug -B out/ra03a/host`、构建及全量 CTest 通过，89/89，测试用时 6.83 s。覆盖 System Core/V1、三套正式 IRQ 替身、协议及控制/CAN。完整日志 `out/ra03a/host-baseline.log`。
- **ARM 基线 PASS**。GCC 13.3.1 配置并构建五套 Robot、两套 CAN 台架、两套底盘调试器注入、两套普通 RTOS 和 H7 裸机/RTOS 两套 V1 诊断，共 13/13 生成 ELF/MAP/HEX。`nm` 显示正式 Robot 拥有两条强 UART IRQ，两个 CAN 台架仅保留对应弱向量，两个 chassis 含 `rmec_remote_input`，H7 V1 的 USART1 为弱向量。Board C 初次依赖填充只复制了 `11.ist8310`，缺 `14.CAN` 导致配置失败，补齐固定树资源后三套重跑通过。日志为 `out/ra03a/<目标>.log` 和 C 板 `<目标>.retry.log`，符号与体积见 `out/ra03a/arm-symbols.txt`。产物检查覆盖存在性、体积和上述符号，完整 HEX 地址及恢复验收留待候选实施后完成。
- **DM-MC02 负向配置 PASS**。`dmmc02-robot-debug` 加 `-DRMEC_DMMC02_UART_DIAGNOSTIC=ON` 配置退出 1，命中 `The wheeled robot referee input and UART diagnostic both own USART1`。日志 `out/ra03a/dmmc02-uart-conflict.verify.log`。
- **Board C 负向配置 FAIL（基线缺口已复现）**。`f407-robot-debug` 加 `-DRMEC_BOARD_C_SENSOR_DIAGNOSTIC=ON` 被接受并链接。ELF 中同时出现 `board_c_create_sensor_task`、`board_c_console_write`、`rmec_wheeled_robot_create_task` 与强 `USART6_IRQHandler`。日志 `out/ra03a/f407-robot-with-sensor.log` 和同名前缀 `.symbols.txt`。这一组是后续配置拒绝测试的直接输入。
- **现场 NOT TESTED**。板端连接、烧录、运行、接线/实物修订、双板真实遥控/裁判、错误电气注入及持续吞吐均未执行。后续新端口及启动改造尚待实现验证。
- **第二轮设计复核**。起点为首轮报告提交 `3b41cac55d550d9c331aa994f0430bbd7f89eee5`，版本以本报告第二次本地提交和其相对 `dec3f19` 的完整 diff 为准。复核首轮 Host 89/89、ARM 13/13 产物和两项配置冲突证据。在原 Host 构建上重新执行 `ctest --test-dir out/ra03a/host --output-on-failure -R 'rmec_(uart|system_core|robot_serial)'`，19/19 通过。ARM 沿用首轮产物和日志。新增 TX 合同是待实现设计，异步 TX、双工及线侧 TC/取消均为 **NOT TESTED**。

主控需批准以下四项决定。

1. 确认异步 UART 共同实例合同、首期正式 RX 与 L2 静态装配的实施顺序，并选定首个 TX 消费者后单独安排 TX。批准队列和结果槽大小、是否需要任务通知、时限及取消的可观察保证。先合入还是保留 RA-01 独立证据由主控安排。
2. 确认歧义 IDLE 的丢弃条件、调度间隙后跨轮丢弃旧积压，以及真正的 DBUS GAP 后本轮立即 inhibit/清 arm。当前同快照路径按 DATA 后 IDLE 处理，调度间隙后只丢弃本轮读取，遥控错误后等待 100 ms 自然失效。三项改变分别写入负向测试，当前正向 Host 观测及无错误输入语义保留。
3. 给 921600 定义连续吞吐、峰值突发、CPU 和调度裕量判据，确认是否把 FIFO/DMA 另立项。初始 64 槽 DBUS / 511 字节可用裁判环及 384 字节预算只作为测量起点。确认真实裁判对端适用范围、板卡引脚及采证时长。
4. 确认旧 CAN 台架条件支路是否属于独立维护对象，以及 A11 裁判老实现/向量迁移归属。确认 MC02 V1 与正式 USART1 继续互斥，Board C 的 USART6 console 与正式裁判也按独占组合。MC02 新镜像的现场顺序等待 RA-02 放行。
