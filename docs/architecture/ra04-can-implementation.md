# RA-04c Classic CAN 实例实现

Issue #18 已于 2026-12-10 关闭，取消 MC02 烧录的额外独立探针前置条件。下文较早的 BLOCKED 状态属于历史快照；[双板互联、FIFO 与标准 ID 过滤](../development/HARDWARE_ACCEPTANCE.md#2026-12-27-双板-can-标准-id-过滤)已有控制器级实测。独立 ACK 槽和 Bus-Off 仍待验。

冻结基线为 `bb52238eb13ce37431548afe45b84869cf0d4640`，继承 RA-03 `a0fee6d2b65613a1043d4ea4face1986827d6dde`。CAN 设计输入为 RA-04a `25f8f2c08bea213dbb7c2a5c6807c0c4da0116d2`，接口行为以[共享合同](ra04-shared-contract.md)为准。

## 入口和使用约定

运行中的 CAN1 / FDCAN1 实例在轮询时发现 RCC 外设门控关闭，会报告 `RMEC_CAN_CLOCK_LOST`，隔离 TX 并保留资源。已入控制器且未确认的请求返回 `RMEC_CAN_TX_FAULT`，不推断 ACK 或已撤销。平台恢复门控后由原所有者显式 `stop`，取走未消费的终态，再 `deinit → init → start`。此检查要求 GPIO 时钟可用，不覆盖 HSE 故障、两次轮询间的短暂失钟或 V1 接口。

- 公共入口为 [`rmec_can_instance.h`](../../components/can/rmec_can_instance.h)。在 C 板包括 [`board_c_can.h`](../../bsp/board_c/board_c_can.h) 并传入 `&rmec_board_c_can1_binding`。在 MC02 包括 [`dmmc02_can.h`](../../bsp/dmmc02/dmmc02_can.h) 并传入 `&rmec_dmmc02_can1_binding`。实例在所属任务中静态分配并以 `{0}` 初始化，生命周期、TX 和 RX 由该任务串行调用。领取后保持实例地址不变。按值复制的实例无权操作控制器、消费终态或释放原实例的登记，相关操作返回 `RMEC_ERROR_NOT_INITIALIZED`。交接时先由原实例停止、取走终态并释放，再由新实例领取。
- `init` 原子领取物理资源，`start` 使用 11 位 ID/mask、FIFO0 和静默默认值创建新代次。主动发送需明确选 `RMEC_CAN_ACTIVE`。内部环回只连接 RX pad，`link_ack` 为 false。专用 DM listen、C 板内环回和 capture 候选拒绝新接口的主动模式。V1 和新接口共用板级物理 claim。V1 沿用静态生命周期，首次领取后持有到复位。新实例完成停机与释放后，该镜像的 V1 可领取并启动。
- `submit` 在返回前完成请求副本并分配代次及请求号。`service` 每轮最多尝试一次入队并收割终态。每实例共用一个请求和终态槽。`take_tx` 消费终态，停止和重复启动均保留未取结果。提交后的时间窗为 1 至 `INT32_MAX` 毫秒，使用无符号差跨回绕。控制器仍未决时，取消或到期会启动 10 ms 中止确认窗，先读取硬件结果再判到期。硬件后至的成功仍保留原停止原因及完成证据。HAL 拒绝入队时发 `TX_FAULT` 并记录 `TX_BACKEND_ERROR`，同时发现 bus-off 时优先保留其诊断。
- `controller_enqueued` 表示硬件受理。`controller_terminal` 表示观察到相关控制器终态。主动模式中 `TXOK`/`TXBTO` 证明所发送帧得到 CAN 链路 ACK，ACK 无法识别对端软件。`TX_CANCELLED` 可来自尚未入队的软件取消或 bxCAN 的取消完成，后者仍无法证明总线从未出现过发送活动。FDCAN 的 DAR 也可置 `TXBCF`，仅见该位时发布 `TX_UNCONFIRMED`。两板关闭自动重发。软件只在硬件尚未受理的 `BUSY` 情形尝试入队。
- `receive` 每次至多取一帧。过载、非法帧、故障和启停推进 RX epoch，停止后旧代次结果失效。过载或格式异常后逐次丢弃积压，观察到空边界才恢复交付。溢出计数代表观察到的锁存事件数。服务频率、消费者 freshness 和重试决策由所有者管理。
- bus-off、无法确认中止或回滚失败会保持 `FAULTED` 及 claim。恢复由任务调用 `stop` 确认硬件静默，取走任何终态，再调用 `deinit`、`init` 和 `start`。重新启动不会恢复旧请求。两个后端只隔离本实例引脚、FIFO 和外设事件。CAN 共享门控、HSE、共享 GPIO 时钟和其他控制器的 RAM/过滤资源保留。正常启动和停机由前台任务轮询，HAL 初始化使用现有正常运行的 HAL 时基。

## 固定硬件参考

| 板卡 | 依据与采用 |
| --- | --- |
| Board C CAN1 | 原厂固定树 `59d12b1adcd321dbf1f9e9166aef5eb95ab657bf` 的 `14.CAN/Src/can.c:31–49,75–136`。使用 PD0/PD1 AF9、42 MHz APB1、`3 × (1+10+3)`，过滤 bank 0、CAN2 bank 边界 14，FIFO0 深 3。相同参考树内 `14.CAN/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_can.c:274–415,1032–1116,1250–1395` 支持配置、邮箱选择与中止审查。新路径在登记请求前清除 `RQCP`，跟踪 HAL 返回的邮箱，读取 `RQCP/TXOK/ALST/TERR`。请求中止用只写掩码保护并发完成位。 |
| DM-MC02 FDCAN1 | 原厂固定树 `0ad8a919495c6da38f36b9352ca1118e490ef4c2` 的 `例程/CtrBoard-H7_CAN/Core/Src/fdcan.c:41–68,191–221` 和 `例程/CtrBoard-H7_ALL/Core/Src/fdcan.c:41–172` 确认引脚与 RAM 分区。采用 RM-EC 既有的 HSE 24 MHz、`1 × (1+17+6)`、RAM offset 0、Classic 8 字节元素，显式启用 FIFO0 blocking，RX 深 8，TX FIFO 深 1。锁定 HAL `b716379524ba3549e4db11804889776ffeb239d1` 的 `Src/stm32h7xx_hal_fdcan.c:287–591,2579–2739,2879–2970,6042–6105` 用于审查 INIT、`TXBAR/TXBRP/TXBTO/TXBCF` 及 RAM 布局。每次 `TXBAR` 重置对应槽的旧状态。读取头部 DLC 后再调用 HAL，避免以长 DLC 读取相邻 RAM 元素。 |

两板正常模式继续使用已有的 1 Mbit/s 配置。V1 `rmec_can_port_t`、Robot 的静默启动、V1 RX freshness collector 和诊断启动条件沿用冻结基线。各 CAN 固件链接了实际 BSP binding、后端和公开 API，可用 `arm-none-eabi-nm` 核验。组合层可显式选用该 API。

## 验证和未关闭事项

| 证据 | 范围 |
| --- | --- |
| `rmec_ra04_can_instance` | 双物理实例、共享 claim alias、启动回滚、重复启停、静态数据副本、两个结果槽互不影响、代次与停机终态、超时回绕、取消与发送成功竞态、后端拒绝入队、FAULTED 保留 claim 及显式释放。 |
| `rmec_ra04_can_board_c`、`rmec_ra04_can_dmmc02` | 链接实际 BSP 和 Platform CAN 源，替换 HAL 与寄存器。覆盖两板物理入口、过滤与时序、V1 与实例的互斥/交接、上一笔完成位、硬件背压、取消窗中的完成、FIFO 读前与读取窗口内 overrun、非法 DLC、bus-off 重启与环回 ACK 区分。 |
| 根 Host | 保留独立 V1 CAN 过滤、DM listen、Robot TX freshness 和控制链等既有回归。 |
| ARM | 两板 Robot Debug/Release、CAN bench Debug、DM listen Debug、C 板内环回/capture/单电机候选。DM listen 使用 `COMMAND_ID=0x31`、`FEEDBACK_ID=0x19`、位置/速度/力矩量程 `12.5/45/18`、反馈超时 `20 ms` 的既有离线参数。 |

初版验证时，两板新 API 的物理 CAN 线路、真实 ACK、峰值流量、bus-off 和重新同步均为 **NOT TESTED**。固定 HAL 和 CMSIS 已审核，适用硅修订勘误与实际板卡修订仍待核对。第二个控制器需独立核对板级连线、共享时钟、bxCAN 过滤区和 FDCAN Message RAM 分配。候选固件可按项目 Horco 写入流程部署，本阶段现有验证限于 Host、ARM 镜像和 CI。
