# RA-04 CAN / RS485 共享合同冻结

状态更新 · 2026-12-10。Issue #18 已关闭。文中较早的 RA-02 门禁引用是当时历史状态，不限制 CAN/RS485 软件开发或 MC02 候选部署。真实总线、ACK 和 P4 电气验收仍按各自现场条件推进。

主控于 2026-11-29 批准。实现基线为本记录所在提交。代码核对基线为 `a0fee6d2b65613a1043d4ea4face1986827d6dde`。设计输入为 CAN 审查 `25f8f2c08bea213dbb7c2a5c6807c0c4da0116d2` 和 RS485 审查 `daad375fa0087d65eb888dddc234f6184a65ed97` 中各自的 `docs/architecture/ra04-*-boundary-review.md`。两份报告以 `30b03aa` 为起点。当前正式 Robot 的 DBUS 和裁判已切到异步 RX，资源以当前两板 `bsp/*/rmec_uart_async.c` 及 `application/chassis/robot_task.c` 为准。旧 UART V1 诊断与正式 Robot 的同实例组合继续受构建互斥约束。

## 两个模块共用的行为合同

| 领域 | 冻结要求 |
| --- | --- |
| 接口与分层 | CAN 和 RS485 各自公开静态实例类型、操作和结果语义，复用 `rmec_status_t`。通用 Components 不含 HAL、板级资源或 RTOS 依赖。Platform 实现硬件操作，BSP 绑定物理资源，启动与组合层选择实例，协议和设备层消费数据。共享的是行为约束，类型和后端接口由各模块提供。 |
| 资源 | 一个物理控制器或 USART 对应一个 claim。按物理身份拒绝第二个所有者，失败领取在改变硬件之前返回。V1 与新接口使用同一独占约束，采用可测试的运行期资源声明或可证明的构建期互斥。独立实例使用独立状态、缓冲、进度和结果。共享 GPIO 时钟、CAN 时钟/过滤区、FDCAN RAM 与 USART 时钟组由 BSP/组合层协调。释放只处理自有的可独立资源。 |
| 生命周期 | `init` 校验并领取，成功进入 `STOPPED`。`start` 从 `STOPPED` 创建新运行代次。运行期重复 `start` 返回 `BUSY` 并保留当前配置。`stop` 隔离 RX、终结未决 TX、静默本实例外设事件并保留 claim。已停止时重复 `stop` 成功。`deinit` 只在可证明已静默且没有未取终态时释放资源。未能确认静默或回滚时进入 `FAULTED` 并持有 claim。明确的恢复路径是任务确认 quiesce、取回终态、释放、重新领取并启动。启动失败若完整回滚则停在 `STOPPED`，可显式重试。 |
| 上下文 | 单一前台或任务负责每个实例的生命周期、发送请求和 RX/TX 消费。交接须经静默释放与外部同步。首期允许有界轮询服务，ISR 如存在只记录或搬移本实例的数据和硬件状态，每次工作有上限。业务回调、阻塞等待、自动恢复及隐式重发均在 ISR 外，恢复和重发由所有者显式决定。ISR 数据发布使用目标可证明的同步。 |
| 异步所有权 | 首期每实例固定一个 TX 请求和一个终态槽，静态分配。提交成功即已接收请求，提交前完成副本，返回后调用方可复用其原缓冲。无空槽返回 `BUSY`，保持现有事务。每个已接收请求恰好一个可取终态，包含可关联的运行代次与请求身份。终态由成功取出消费，保持至被消费，启动新一代不可覆盖未取终态。正常停止也保留终态供提取。 |
| 截止、取消和竞态 | 单调 `uint32_t` 毫秒时标，等待窗为 `1..INT32_MAX`，用无符号差处理回绕。提交、服务、取消、停机顺序由任务串行化。每轮先收割已可证明的终态。过期请求记录 timeout 并进入有界中止路径，取消记录请求原因。随后到达的硬件成功证据可以证明请求已发送。没有硬件证据时保留不确定状态。中止到期无法隔离时产生故障终态并保留 claim。禁止二次发布或把受理取消当成成功取消。 |
| RX、诊断及恢复 | 启停或故障导致的断流必须让消费者可见，运行代次变化使旧 RX 数据失效。保留可区分的资源冲突、初始化失败、超时、取消、溢出和硬件错误，进度和损失只报告有证据的量。恢复禁止自动重发旧请求、恢复旧 arm 或兑现旧 RX 结果。 |
| 兼容与验证 | 现有 `rmec_can_port_t`、`rmec_rs485_port_t` 的源接口和现有调用行为继续有效。首期用模块专属的新 API 与后端接入可构建候选。默认静默或 RX-only，现有 active 入口继续按原有显式配置。Host 覆盖两个实例隔离及状态/竞态，ARM 编译实际后端，硬件功能按对应控制器和实物证据关闭。 |

## CAN 专有语义

- 当前支持 11-bit ID、Classic CAN 数据帧和 0–8 字节。Board C 绑定 bxCAN CAN1，DM-MC02 绑定 FDCAN1 Classic。多实例合同测试需用独立状态与资源，第二物理控制器须单独核对 bxCAN filter bank 及 FDCAN message RAM 与共享时钟。
- 保留 ID/mask、FIFO 归属、静默和合法 DLC 校验。每个硬件 FIFO 只有一个读取者。保留现有 Robot 的接收时效、反馈门槛及停止输出逻辑，公共 CAN 层不分发设备协议。参见 [CAN V1](../../components/can/rmec_can.h)、[RX freshness](../../components/can/rmec_can_rx.h) 与 [Robot TX](../../application/chassis/robot_tx.h)。
- 分别记录软件受理、硬件入队和控制器发送终态。bxCAN 邮箱结果与 FDCAN 发送/取消状态分别按相应控制器观察。只有能从当前模式及证据确定 ACK 时才报告链路 ACK。ACK 不能表达指定对端的业务处理。静默环回的成功表示内部完成。测试覆盖成功和取消的竞争、背压、RX overrun、bus-off 与显式重新初始化。无法证明取消时保留未确认结果，成功终态必须由实际硬件状态驱动。

## RS485 专有语义

- 当前支持 DM-MC02 P4 USART2（PD4/PD5/PD6）。明确 TX opt-in，默认 DE 低。USART2 与 UART5 同属 `USART234578SEL`，由组合层维持 PCLK1 及该 mux，后端只校验组设置。初始化和释放不得扰动 UART5 的时钟、引脚、复位和控制状态。P5、DMA、与正式 Robot 合装分别按资源与证据审批。
- 报告 TDR 装载量、实际观察到的 USART TC、DE 状态与 RX 周转进度。自动 DE、外部 A/B 高阻、接收器恢复可用及业务应答分别取证。部分发送可能已被对端执行，强制中止后记录确定的前缀和不确定尾部。可控取消优先停止新供数，再在有界期限内等已装载前缀的线尾。到期走硬件隔离并记录故障。参见 [RS485 V1](../../components/rs485/rmec_rs485_port.h)、[H7 后端](../../platform/stm32h7/firmware/stm32h7_rs485.c)。
- RX 的 ORE/FE/NE/PE 和方向窗口造成的断流向消费者可见。地址、帧界、校验、应答、半双工总线访问及重复事务处理归上层。现有同步 V1 和台架 RX-only、Echo 入口保持可回归。

## 交付边界与集成门禁

| 专项 | 专属源文件与接线 | 本地与 CI 证据 |
| --- | --- | --- |
| RA-04c CAN | `components/can/`、两板 `*_can.c` 及对应私有头、`tests/unit/ra04_can/`、`docs/architecture/ra04-can-implementation.md` | 两板 Classic 实际后端、Host 公共与后端测试、两板 Robot 和 CAN/DM 诊断 ARM 回归 |
| RA-04d RS485 | `components/rs485/`、`platform/stm32h7/firmware/stm32h7_rs485.*`、`bsp/dmmc02/dmmc02_rs485.*` 与 `rmec_rs485.h`、`tests/unit/ra04_rs485/`、`docs/architecture/ra04-rs485-implementation.md` | MC02 P4 实际后端、Host 公共和寄存器测试、RX-only 与 Echo ARM；以测试证明 USART2 与 UART5 时钟组规则 |

主控持有本记录、根构建、固件入口、共享测试注册、CI、UART、System Core 和 Robot 装配。可选包含入口由主控在冻结基线预置，各模块在其 `firmware.cmake` 给现有目标加入自身源文件，在专属测试目录注册 CTest。两专项分别提交并推送，主控核对同一冻结祖先、文件交集、现有调用路径、每项 CI 对应 SHA，再在独立组合树回归。合同自身不构成烧录门禁；Issue #18 已关闭，后续依项目正常 Flash 操作流程。
