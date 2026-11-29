# Generic Motor Service 接口设计审查

本设计关联 [路线 #13](https://github.com/StKooofw/RM-EC/issues/13) 和 [多配置回归 #22](https://github.com/StKooofw/RM-EC/pull/22)。审查基线为 `develop` `93ec76f6d7b449d34475d98623d6636725d0ed80`。建议新增一个窄的、传输无关的 Motor Service，供已具备具体驱动的消费者逐步采用。现有 `rmec_motor_service_t` 以 DJI 兼容服务保留，首个实施提交并行提供新入口，后续独立提交迁移 Robot。接口签名以独立设计审查结论为准。 [架构差距 P1](architecture-gap-analysis.md)

## 源码中的现状

| 位置 | 当前职责与迁移依据 |
| --- | --- |
| `middleware/rmec_services.{h,c}` | `rmec_motor_service_t` 保存八个逻辑 ID 的型号、反馈、看门状态和命令。`gm6020` 决定反馈 ID 基址及帧编码，`rmec_motor_group` 按 ID 1、5 选择分组。`rmec_middleware` 的公共头和 CMake 链接均依赖 DJI。#22 证明两套独立服务能在各自总线上正确路由重叠的 CAN ID、隔离失联并禁止旧命令恢复。 |
| `components/motor` | `rmec_motor_t` 维护编码器、相对原点、使能和轴反馈，复用 `rmec_pid_t` 做速度控制。现有能力表示工作模式、原始 effort 单位、限幅和每转计数。现有 `effort_unit` 只含原始电流计数和电压计数。控制入口返回 `int16_t`，速度用轴 RPM，相对位置用整数轴编码计数。 |
| `application/chassis` | Robot 按轮序初始化 `wheel_motor[4]`，同时按 DJI ID 初始化 `motors`。反馈接收再用 `frame->id - 0x200` 找轮位，两套状态各做时效判断。`robot_task.c` 由 DJI 配置掩码确定两个 TX 组。`robot_tx.h` 维护组轮转、20 ms 入队期限、取消及零帧恢复。 |
| 非 DJI 路径 | `components/dm_motor` 接收配置指定 ID 的 CAN 帧，并发单设备力矩、使能和禁用命令。`application/custom_motor_example` 接收轴角度和 RPM，向调用者返回方向和 PWM 千分比。前者有协议 Host 回归与双板静默接收入口，后者有编码器回绕、限幅、超时归零和恢复后禁用的 Host 回归。 |

[兼容服务](../../middleware/rmec_services.c) · [Middleware 构建](../../middleware/CMakeLists.txt) · [Motor 接口](../../components/motor/rmec_motor.h) · [Robot 控制](../../application/chassis/robot_control.c) · [Robot TX](../../application/chassis/robot_tx.h) · [达妙 CAN 台架](../modules/dm_motor.md) · [自定义驱动示例](../../application/custom_motor_example/custom_motor.h)

## 目标边界

```mermaid
flowchart TD
    Assembly["L6 装配 · 静态设备与总线归属"] --> App["L6 控制任务 · 应用使能与停输出"]
    App --> Control["L5 控制算法 · PID、限幅、目标计算"]
    App --> Service["Middleware · 实例监督、时效、事件"]
    App --> Driver["L4 设备驱动与协议调度"]
    Driver --> Service
    Driver --> CAN["L3 通用 CAN 端口"]
    Driver --> Local["L3 编码器与 PWM 端口"]
```

| 归属 | 合同 |
| --- | --- |
| L3 通用 CAN transport | 按物理端口处理收发、FIFO、过滤、背压、取消和可用的发送结果。返回状态遵循已选端口的合同。V1 `send` 成功表示接受入队，线侧完成、ACK 和设备动作分别采证。CAN 收包的时标或现有 FIFO 读空保守时标由总线所有者交给上层。 |
| L4 设备驱动与协议调度 | 解释 CAN ID、帧长、布局和设备状态，负责原始计数、物理单位与命令字段的换算。在输出层持有设备命令或驱动上下文。DJI 的组成员、组帧、空槽和安全零帧归 DJI 适配。达妙适配持有单设备模式帧和禁用重试，编码器/PWM 的方向、占空比和停止施加归本地适配。总线任务保证同一邮箱和队列的调度所有权。 |
| Generic Motor Service | PCB 和协议无关的静态设备槽。监督服务使用设备逻辑键、已有能力或能力引用、最近通过验证的反馈时标、反馈有效性、连接状态和最近诊断原因。提供初始化、接收已校验反馈、周期检查/接收断流、请求失效以及状态快照。可复用现有 Daemon 的状态转换规则和事件输出。设备特有的反馈、命令数值及操作函数由绑定的适配器持有。 |
| L5 与 L6 | PID 等控制算法沿用现有实现。应用装配提供轮序、方向、减速比、能力和时限，控制任务负责应用授权、功率限幅、总线空窗、发送期限、撤销 arm 及恢复后的显式 arm。公共 Motor 的轴原点和 PID 状态与同一个失效事件同步清理，逐步归并重复的时效判定。 |

第一步只新增独立的监督入口和静态描述。描述按设备及其所有者明确反馈和允许请求的范围。首期使用一个设备槽对应一个已知驱动实例。跨总线的 CAN ID 可以相同。同一物理总线内的反馈路由和发送帧所有者各自唯一。一个 DJI 组拥有一个发送 ID，组内每个槽绑定一个设备。所用设备能力至少区分软件可提供的控制模式、驱动实际接受的命令单位和有效量程。原始电流计数、电压计数、PWM 千分比和 N·m 在各自端口中保留类型和语义。已有 C610/C620 及自定义示例仍使用各自现成的数值接口。新监督接口以状态和时效作为复用边界。命令仍通过具体设备的有类型入口写入，通用服务只提供是否允许输出及何时失效的判据。

### 状态、错误、时标与恢复

1. 一个任务或前台所有者串行执行采集、超时检查、命令更新和发送。IRQ 向 transport 交付事件。两条总线分别持有自己的静态配置、状态和输出队列。报告同时带装配给出的设备逻辑键和总线或实例来源，使不同总线相同 CAN ID 的诊断可追溯。
2. 采集区分总线层状态、协议校验失败、反馈陈旧和设备本身的已知故障。可用反馈只有在路由正确、帧校验通过且时标可用时才更新设备的新鲜度。状态快照至少提供 `WAITING`、`ONLINE`、`OFFLINE`、最后有效反馈时间和最近失效原因。对设备未解释的状态字段保留原始值。总线拥塞和实际 TX 完成由 transport/发送路径单独记录。
3. 时效用同一 System Core 毫秒纪元。使用无符号差值，超时窗口限制在半周期以内，能够跨 `uint32_t` 回绕。沿用 `rmec_can_rx_collect` 对 V1 CAN 的保守时标和断流约定，恢复后的有效样本须来自可信的新采集。保留采样时间与任务观察到超时或恢复的时间供对账。
4. 首次等待、超时或接收断流导致当前请求失效。单设备异常清除对应设备的请求，总线级断流清除该端口所属设备。清除点与状态转换由同一所有者执行。有效新反馈只恢复在线状态。随后需要新请求，并在有设备使能或 Robot arm 的路径上满足原有的显式使能条件。诊断按转换记录离线和恢复，持续故障的限频统计沿用既有诊断槽。
5. 通用服务发出停止输出的状态。DJI 适配编码零组槽，达妙保留待禁用模式帧并处理背压，本地输出适配施加零占空比及其已定义的停用态。Robot 的组时效、取消和零帧扫尾仍由 `robot_tx` 掌管。发送背压、取消或错误时保持恢复待处理，实际线侧和执行器结果依当前证据判定。 [CAN V1](../../components/can/rmec_can.h) · [CAN 接收时效](../../components/can/rmec_can_rx.h) · [Robot TX](../../application/chassis/robot_tx.h)

### 兼容实例

| 设备或示例 | 保留的能力和单位 | 接入点 |
| --- | --- | --- |
| C610 和 C620 | 高层速度命令为轴 RPM，分组输出用原始电流计数。既有编码器为 8192 计数每转，命令限值分别为 10000 和 16384。C610 温度占位沿用旧数据语义。 | DJI 适配继续用 `0x200 + ID` 解码反馈，按 `0x200`、`0x1ff` 输出两组。保留同组型号限幅、未配置槽零值以及失联 ID 只清对应槽。 |
| GM6020 旧电压模式 | 电压计数，限值 25000，ID 1–7。 | DJI 适配沿用反馈 `0x204 + ID` 和命令组 `0x1ff`、`0x2ff`。最后一个空槽为零。同物理总线的 C610/C620 与 GM6020 协议地址重叠时，装配拒绝该组合。 |
| 达妙标准 CAN 力矩适配 | 位置 rad、速度 rad/s、力矩 N·m。量程由显式配置提供。原协议状态字节原样保留。 | 沿用 `rmec_dm_*` 的单设备命令与 `FC`/`FD` 状态操作。双板只收台架可作为监督验证消费者。主动发送验证使用 Host 记录端口，禁用待处理和再次显式使能沿用现有语义。 |
| 自定义编码器/PWM | 现有示例采用 4096 计数每转、轴 RPM、带方向的 PWM 千分比，最大 1000。兼容入口内原有 effort 枚举由该适配器在边界转换。 | 直接把编码器测量交给本地适配与服务，截止后提交零占空比。恢复后仍需调用现有显式使能。该示例可作为传输无关的 Host 验证消费者。 |

[DJI 编解码](../../components/dji_motor/rmec_dji_motor.c) · [DJI 能力](../../components/motor/rmec_motor_dji.h) · [达妙驱动](../../components/dm_motor/rmec_dm_motor.c) · [自定义编码器/PWM](../../application/custom_motor_example/custom_motor.c)

## 实施差集和文件范围

1. **首个实施包**新增 `middleware/rmec_motor_supervision.{h,c}` 或经审查确定的同等独立入口。使用 `rmec_status_t` 并通过静态状态及事件参数复用现有状态转换规则。通用模块能够单独构建和链接，编译或链接门禁核对无 DJI、达妙、CAN 或 PWM 符号依赖。现有 `rmec_services.{h,c}`、`rmec_motor_service_t` 及旧调用在此阶段继续作为兼容入口。用自定义编码器/PWM 与达妙两个真实仓库示例的 Host 路径验证监督，避免仅用两套 DJI 配置自证抽象。范围限定在新模块、现有示例的测试接线、`middleware/CMakeLists.txt`、`tests/unit/CMakeLists.txt`、`middleware/verify/CMakeLists.txt` 和必要的 `tools/team/release-files.txt` 条目。
2. **Robot 迁移包**在批准的组合基线上，由 DJI 适配接收反馈并返回逻辑设备键，通过装配映射匹配轮位，替换 Robot 的直接 CAN ID 减基址和对旧结构数组的读写。通过等价测试后再归并 Motor 与 Service 两处时效状态。保持原有输出帧、轮位、发送期限、静默默认和恢复后重新 arm。文件范围为经确认的 `components/dji_motor/` 专属适配、`application/chassis/robot_control.{c,h}` 和必要的 `robot_task.c` 组描述接线、`robots/wheeled/` 装配及相应 Host 用例。Robot 路径与 #4/#7 共享，实施前由总控锁定组合 SHA 和修改者。旧 Board C 采集消费者与 #22 的共享 ARM 验证继续使用旧 API，待其各自迁移后再单独审查移除旧接口。

## 验收计划

| 类型 | 通过判据 |
| --- | --- |
| Host 正向 | 运行全量 CTest，保留 `rmec_motor_abstraction`、`rmec_custom_motor_backend`、`rmec_dm_motor_yuelu_profile`、`rmec_middleware_services`、`rmec_robot_control_chain` 和 `rmec_robot_tx_freshness`。用两个独立配置交错送入反馈，按逻辑设备键和源核对隔离、反馈时标、首个超时、有效新反馈以及新命令后才复能。检查 DJI 四个槽位与组 ID 逐字节等价，达妙 Host 发送顺序应保持禁用重试、显式再使能和单设备输出，本地示例在失联及待重新使能时输出零 PWM。 |
| Host 负向 | 覆盖重复逻辑键、同总线反馈或组槽冲突、跨总线相同 CAN ID、非法帧/状态及陈旧或回绕时标、单位或模式不匹配、越界和非有限力矩、旧命令污染和 `BUSY`。用故障注入分别验证错清同组设备、错恢复旧请求、错误延长时效和把入队误记为线侧确认会失败。独立链接测试应证明通用监督单元可在缺省协议库时链接。 |
| ARM 与包验证 | 双板 `middleware/verify` 的 `rmec_middleware_check.elf` 用 Debug/Release 构建，保留裸机链接入口及无未定义符号的判据。双板 Robot Debug/Release、DM listen 及 Board C C620 采集候选回归。检查 ELF 符号和 MAP 依赖、静态存储预算、HEX 及默认静默入口。源码包清单覆盖新输入，PR CI 记录实际运行的组合。 |
| 实板边界 | 当前设计为离线审查。实际停输出、线侧 ACK、双总线通信、电流/电压/力矩及电气故障恢复 **NOT TESTED**。后续实板验收沿现有专项授权与台架流程执行。 |
