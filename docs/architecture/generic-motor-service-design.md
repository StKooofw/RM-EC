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

Middleware 在此处作为横切服务目录呈现，不构成新增架构层。下图实线箭头仅表示源码或构建依赖。

```mermaid
flowchart LR
    Robot["L6 Robot Assembly"] --> App["L6 Application"]
    App --> Control["L5 Control & Algorithm"]
    App --> Supervision["Middleware Motor Supervision"]
    App --> Device["L4 Device Protocol Adapter"]
    Device --> BSP["L3 BSP"]
    BSP --> Platform["Platform HAL / Registers"]
```

运行时反馈数据从 L4 设备适配器返回 L6 调用者，再由 L6 把经过验证的键和时标交给 Middleware。Middleware 返回监督快照给 L6。两者的数据流不改变源依赖方向。

```mermaid
flowchart LR
    Device["L4 已校验反馈"] -.数据.-> Owner["L6 唯一任务所有者"]
    Owner -->|note_feedback / poll| Service["Middleware Motor Supervision"]
    Service -->|状态快照 / 转换| Owner
    Owner -->|设备类型命令| Device
    Device -->|通用端口请求| Bus["L3 transport / 本地端口"]
```

L4 不得包含监督头文件、链接监督目标或调用 Middleware 回调。`middleware/rmec_middleware` 当前继续保留其 DJI 兼容依赖。新的监督模块使用单独构建目标及独立验证可执行文件，不能只用既有兼容目标证明协议无关性。

| 归属 | 合同 |
| --- | --- |
| L3 通用 CAN transport | 按物理端口处理收发、FIFO、过滤、背压、取消和可用的发送结果。返回状态遵循已选端口的合同。V1 `send` 成功表示接受入队，线侧完成、ACK 和设备动作分别采证。CAN 收包的时标或现有 FIFO 读空保守时标由总线所有者交给上层。 |
| L4 设备驱动与协议调度 | 解释 CAN ID、帧长、布局和设备状态，负责原始计数、物理单位与命令字段的换算。在输出层持有设备命令或驱动上下文。DJI 的组成员、组帧、空槽和安全零帧归 DJI 适配。达妙适配持有单设备模式帧和禁用重试，编码器/PWM 的方向、占空比和停止施加归本地适配。总线任务保证同一邮箱和队列的调度所有权。 |
| Generic Motor Supervision | 仅维护协议无关的设备有效性、反馈时效和失效原因，不保存或生成任何命令。配置复制到调用方提供的监督实例，键为调用方分配的 `owner_key` 与 `device_key` 组合。向 L6 提供状态和转换结果，具体零输出、禁用重试及使能仍由 L6 调用对应 L4 设备 API。Middleware 不保存设备回调或指针，不调用 L4。 |
| L5 与 L6 | PID 等控制算法沿用现有实现。应用装配提供轮序、方向、减速比、能力和时限，控制任务负责应用授权、功率限幅、总线空窗、发送期限、撤销 arm 及恢复后的显式 arm。公共 Motor 的轴原点和 PID 状态与同一个失效事件同步清理，逐步归并重复的时效判定。 |

第一步只新增独立的监督入口和静态描述。描述按设备及其所有者明确反馈和允许请求的范围。首期使用一个设备槽对应一个已知驱动实例。跨总线的 CAN ID 可以相同。同一物理总线内的反馈路由和发送帧所有者各自唯一。一个 DJI 组拥有一个发送 ID，组内每个槽绑定一个设备。所用设备能力至少区分软件可提供的控制模式、驱动实际接受的命令单位和有效量程。原始电流计数、电压计数、PWM 千分比和 N·m 在各自端口中保留类型和语义。已有 C610/C620 及自定义示例仍使用各自现成的数值接口。新监督接口以状态和时效作为复用边界。命令仍通过具体设备的有类型入口写入，通用服务只提供是否允许输出及何时失效的判据。

### 最小静态 C 合同

首包提供独立的 `rmec_motor_supervision` 构建目标，不纳入兼容 `rmec_middleware`。建议公开头文件为 `middleware/rmec_motor_supervision.h`，精确签名如下。

```c
enum { RMEC_MOTOR_SUPERVISION_MAX_DEVICES = 16 };

typedef enum {
    RMEC_MOTOR_SUPERVISION_WAITING = 0,
    RMEC_MOTOR_SUPERVISION_ONLINE,
    RMEC_MOTOR_SUPERVISION_OFFLINE
} rmec_motor_supervision_state_t;

typedef enum {
    RMEC_MOTOR_SUPERVISION_REASON_NONE = 0,
    RMEC_MOTOR_SUPERVISION_NO_FEEDBACK,
    RMEC_MOTOR_SUPERVISION_FEEDBACK_TIMEOUT,
    RMEC_MOTOR_SUPERVISION_TRANSPORT_LOST,
    RMEC_MOTOR_SUPERVISION_INVALID_FEEDBACK,
    RMEC_MOTOR_SUPERVISION_DEVICE_FAULT
} rmec_motor_supervision_reason_t;

typedef struct {
    uint16_t owner_key;
    uint16_t device_key;
    uint32_t feedback_timeout_ms;
} rmec_motor_supervision_config_t;

typedef struct {
    uint16_t owner_key;
    uint16_t device_key;
    uint32_t last_valid_sample_ms;
    uint32_t changed_ms;
    rmec_motor_supervision_state_t state;
    rmec_motor_supervision_reason_t reason;
    uint32_t transitions;
} rmec_motor_supervision_snapshot_t;

typedef struct {
    rmec_motor_supervision_config_t devices[RMEC_MOTOR_SUPERVISION_MAX_DEVICES];
    rmec_motor_supervision_snapshot_t snapshots[RMEC_MOTOR_SUPERVISION_MAX_DEVICES];
    uint32_t initialized_ms;
    uint32_t recovery_barrier_ms[RMEC_MOTOR_SUPERVISION_MAX_DEVICES];
    bool has_feedback[RMEC_MOTOR_SUPERVISION_MAX_DEVICES];
    bool has_recovery_barrier[RMEC_MOTOR_SUPERVISION_MAX_DEVICES];
    bool transport_lost[RMEC_MOTOR_SUPERVISION_MAX_DEVICES];
    size_t count;
    bool initialized;
} rmec_motor_supervision_t;

rmec_status_t rmec_motor_supervision_init(
    rmec_motor_supervision_t *service,
    const rmec_motor_supervision_config_t *devices, size_t count,
    uint32_t now_ms);
rmec_status_t rmec_motor_supervision_deinit(
    rmec_motor_supervision_t *service);
rmec_status_t rmec_motor_supervision_note_feedback(
    rmec_motor_supervision_t *service, uint16_t owner_key,
    uint16_t device_key, uint32_t sample_ms, uint32_t now_ms,
    bool *transitioned);
rmec_status_t rmec_motor_supervision_invalidate(
    rmec_motor_supervision_t *service, uint16_t owner_key,
    uint16_t device_key, rmec_motor_supervision_reason_t reason,
    uint32_t now_ms, bool *transitioned);
rmec_status_t rmec_motor_supervision_poll(
    rmec_motor_supervision_t *service, uint16_t owner_key,
    uint32_t now_ms, bool transport_lost, uint32_t *transition_mask);
rmec_status_t rmec_motor_supervision_snapshot(
    const rmec_motor_supervision_t *service, uint16_t owner_key,
    uint16_t device_key, rmec_motor_supervision_snapshot_t *snapshot);
```

头文件依赖 `<stdbool.h>`、`<stddef.h>`、`<stdint.h>` 与 `rmec_status.h`。调用方提供零初始化的静态实例，实例字段由模块维护。初始化先完整校验并复制 1 至 16 条配置，键均非零，超时为 1 至 `INT32_MAX` 毫秒。`(owner_key, device_key)` 在实例内唯一，`owner_key` 标识总线或本地反馈来源。配置表在实例生命周期内固定。空指针、重复键和容量超限返回 `RMEC_ERROR_INVALID_PARAM`，重复初始化返回 `RMEC_ERROR_BUSY`。停止输出并排空旧反馈后可反初始化、重建配置或移交任务所有权。反初始化清空实例。

一个前台或任务所有者串行调用全部接口。跨任务诊断通过调用者复制并发布快照，ISR 通过传输队列交给所有者。空参数返回 `RMEC_ERROR_INVALID_PARAM`，未初始化的有效实例返回 `RMEC_ERROR_NOT_INITIALIZED`。已初始化后，未知来源或设备键返回 `RMEC_ERROR_INVALID_PARAM`。未来采样返回 `RMEC_ERROR_INVALID_PARAM`，重复、乱序、过期或恢复屏障之前的采样返回 `RMEC_ERROR_TIMEOUT`，传输中断期间提交反馈返回 `RMEC_ERROR_BUSY`。失败时保留原状态与输出参数。成功但无状态转换时返回 `transitioned=false` 或 `transition_mask=0`。位图按初始化表的 0–15 索引映射，所有者保留索引与逻辑键的对照。

初始化状态为 `WAITING/NONE`，`changed_ms` 为初始化时刻，恢复屏障在初始化时不生效。尚未接受过反馈时，采样必须在初始化时刻或之后。早于初始化的采样返回 `RMEC_ERROR_TIMEOUT`，包括仍在时效窗口内的旧队列样本。首个合格采样等于初始化时刻时返回 `RMEC_OK` 并转为 `ONLINE`。屏障生效后，采样等于屏障时返回 `RMEC_ERROR_TIMEOUT`。两种拒绝均保留快照、最近有效时标、计数和调用方传入的事件标志。没有首个样本时，`last_valid_sample_ms` 为零。`invalidate` 接收 `INVALID_FEEDBACK` 或 `DEVICE_FAULT`，按调用时刻更新恢复屏障。来源中断期间保留 `TRANSPORT_LOST` 原因及中断状态，直到该来源恢复。超时转换使用首次到期时刻作为 `changed_ms` 和恢复屏障。`poll` 在该来源首次报告中断时使其离线，并在中断期间拒绝反馈。在来源重新可用的首次 `poll` 中更新恢复屏障，且仍保持离线。下一条有效样本须严格晚于恢复屏障和最近一次接受的采样。同一毫秒的连续有效反馈由调用方按设备合并，只提交一次。各调用的 `now_ms` 同域且按模 `2^32` 单调推进，比较区间小于半周期。

状态或原因任一变化时更新 `changed_ms`，将 `transitions` 饱和加一，并设置 `transitioned` 或对应位图。`OFFLINE` 原因变化按一次事件记录。同一状态与原因下仅推进内部屏障时，保持快照字段及计数，返回成功且事件标志为零。成功接受新反馈时设为 `ONLINE/NONE`，该状态下持续更新采样时标不重复发事件。失效与恢复期间保留最近有效时标，线上错误的原始设备字段由设备驱动保存。

### 状态、错误、时标与恢复

1. L6 调用者串行执行采集、驱动解码、监督更新、失效处理和发送。IRQ 向 L3 transport 交付事件，不调用 Middleware。每个设备具有 `(owner_key, device_key)`，使不同总线上的相同 CAN ID 仍可分别监督。
2. L4 驱动独立判断帧路由、长度、协议校验并输出其协议特有反馈。L6 只将已经验证的样本提交给监督 API。非法帧不得刷新时效，驱动或应用可按具体协议将对应设备标记为失效。总线拥塞与真实 TX 完成仍由 transport/发送路径记录。
3. 所有 `sample_ms` 与 `now_ms` 使用同一 System Core `rmec_time_now_ms()` 单调毫秒纪元。timeout 必须不大于 `INT32_MAX`，所有观测间隔必须小于半个 `uint32_t` 周期。有效样本需不晚于 `now_ms`、年龄小于设备 timeout，且在已有样本或屏障时，分别严格晚于上次接受的样本及生效的恢复屏障。未来、重复、乱序、超龄和恢复前队列积压样本均被拒绝且不改变状态。每个周期先检查已知来源状态和超时，再执行收包，并在该周期发送前处理收包返回的任何新断流。V1 使用 FIFO 读空的保守时标，恢复次序见下表。
4. `init` 将所有条目设为 `WAITING` 并记录初始化时标。无首个有效反馈达到 timeout 后变为 `OFFLINE/NO_FEEDBACK`。`poll(..., transport_lost=true)` 使该 owner 的设备立即 `OFFLINE/TRANSPORT_LOST`。有效 feedback timeout 后变为 `OFFLINE/FEEDBACK_TIMEOUT`，并以反馈时标加 timeout 作为恢复屏障。显式失效与传输中断采用上述屏障规则。状态与原因的事件字段按静态合同统一更新。
5. 监督状态仅决定是否允许应用发布下一项设备命令。Middleware 不清除命令、不发零帧、不调用 disable，也不注册 L4 回调。L6 收到转换后按设备明确处理失效命令、取消、停止输出和恢复条件。DJI 组零槽由 DJI 适配编码；达妙禁用模式帧及背压由达妙命令所有者负责；本地输出停用由应用与本地适配负责。Robot 仍使用 `robot_tx` 的期限、取消、arm 和零帧扫尾。 [CAN V1](../../components/can/rmec_can.h) · [CAN 接收时效](../../components/can/rmec_can_rx.h) · [Robot TX](../../application/chassis/robot_tx.h)

### CAN V1 收包与恢复时序

| `rmec_can_rx_collect` 结果 | L6 处理 |
| --- | --- |
| `RMEC_OK` | 只处理可信批次的有效帧。空批次保留现有状态。底层 `receive` 的 `BUSY` 在收集器中表示 FIFO 已空。 |
| `RMEC_ERROR_NOT_INITIALIZED` 且 `empty_seen=true` | 收集器已读空 FIFO，但该批反馈没有可信时标。丢弃批次。若此前尚未报告来源中断，先在本周期报告中断并执行离线处置。确认来源可用后，以本次读空时刻解除来源中断并建立恢复屏障。即使下一批沿用恰等于屏障的保守时标，也必须丢弃，直到更新的读空边界建立。 |
| 其余失败，包括 `RMEC_ERROR_HARDWARE` 或超出批次上限的 `RMEC_ERROR_TIMEOUT` | 丢弃整批，在本周期任何反馈提交或发送前执行 `poll(..., true)`。应用立即清除该来源的待发运动请求、撤销相关使能，并按设备发起停输出。恢复期间继续处理禁用发送及背压。保持来源离线，直到收集器重新得到可信的读空边界。 |

Host 注入在接收调用才发现的硬件故障，并在下一周期恢复链路，断言故障发生的周期已撤销使能且旧请求无法发送。注入故障前积压、恢复批次及严格更新的首个有效批次，逐一检查状态、序号和恢复后的停输出边界。

### 兼容实例

| 设备或示例 | 保留的能力和单位 | 接入点 |
| --- | --- | --- |
| C610 和 C620 | 高层速度命令为轴 RPM，分组输出用原始电流计数。既有编码器为 8192 计数每转，命令限值分别为 10000 和 16384。C610 温度占位沿用旧数据语义。 | DJI 适配继续用 `0x200 + ID` 解码反馈，按 `0x200`、`0x1ff` 输出两组。保留同组型号限幅、未配置槽零值以及失联 ID 只清对应槽。 |
| GM6020 旧电压模式 | 电压计数，限值 25000，ID 1–7。 | DJI 适配沿用反馈 `0x204 + ID` 和命令组 `0x1ff`、`0x2ff`。最后一个空槽为零。同物理总线的 C610/C620 与 GM6020 协议地址重叠时，装配拒绝该组合。 |
| 达妙标准 CAN 力矩适配 | 位置 rad、速度 rad/s、力矩 N·m。量程由显式配置提供。原协议状态字节原样保留。 | 沿用 `rmec_dm_*` 的单设备命令与 `FC`/`FD` 状态操作。双板只收台架可作为监督验证消费者。主动发送验证使用 Host 记录端口，禁用待处理和再次显式使能沿用现有语义。 |
| 自定义编码器/PWM | 现有示例采用 4096 计数每转、轴 RPM、带方向的 PWM 千分比，最大 1000。兼容入口内原有 effort 枚举由该适配器在边界转换。 | 直接把编码器测量交给本地适配与服务，截止后提交零占空比。恢复后仍需调用现有显式使能。该示例可作为传输无关的 Host 验证消费者。 |

[DJI 编解码](../../components/dji_motor/rmec_dji_motor.c) · [DJI 能力](../../components/motor/rmec_motor_dji.h) · [达妙驱动](../../components/dm_motor/rmec_dm_motor.c) · [自定义编码器/PWM](../../application/custom_motor_example/custom_motor.c)

首包用两个 Host 调用者验证现有设备。每周期先 `poll` 并处理离线转换，再把反馈解码到设备实例的临时副本。只有设备校验与 `note_feedback` 均成功时才提交副本，避免迟到帧在驱动中复活旧状态。在达妙路径中，应用于失效时清除未发送的请求并调用 `rmec_dm_disable`，之后通过 `rmec_dm_poll` 跟进待发禁用。有效反馈恢复在线后，显式使能成功才可提交新的力矩请求。在编码器/PWM 路径中，应用以 `sample_ms` 调用临时副本上的 `rmec_motor_feedback`。监督事件报告失效时，对真实实例调用 `rmec_motor_check_feedback(motor, now_ms, true)`，强制清除在线状态、位置有效性及已设轴原点，再施加零占空比。Host 注入尚未超时的显式故障及随后迟到的采样，断言真实实例的反馈与原点保持失效，直到新反馈、显式使能和新请求齐备后才通过 `custom_motor_step` 生成新输出。Host 用例分别对账拒绝的采样、待发禁用、后续重新使能以及零输出。

## 实施差集和文件范围

1. **首个实施包**新增 `middleware/rmec_motor_supervision.{h,c}` 和独立 `rmec_motor_supervision` CMake target。target 只含该模块源码、公开系统状态类型及标准 C 依赖，不链接 `rmec_middleware`、DJI、达妙、CAN 或 PWM。在 `middleware/supervision_verify/` 单独配置 `rmec_motor_supervision_link_check` 可执行目标。该目标直接调用公开 API，只引入监督目标及其系统状态头。正向构建验证协议目标无需配置，负向对照在监督源中引入协议符号并要求编译或链接失败。现有 `rmec_middleware_check.elf` 保持旧服务兼容验证。独立 Host 用例覆盖配置原子失败、owner/key 重用范围、WAITING/OFFLINE/ONLINE 转换、时标回绕和恢复屏障、批量断流 mask、reset 后初始化、所有操作仅从单 owner task 调用。先把自定义编码器/PWM 和达妙两个现有仓库 consumer 以 L6 调用者身份接入 test fixture，验证同一监督合同而不让它们反向包含 Middleware 头。仅在该 Host/链接合同稳定后交付新模块。范围限定在新模块和 target、对应 Host/link test、新 target 的 Debug/Release link 验证以及 release-files 条目，不修改旧 `rmec_services.{h,c}`、Robot 或共享启动构建。
2. **Robot 迁移包**依赖监督 target 通过独立审查及集成。DJI 协议适配放在 L4 `components/dji_motor/` 或已有合适设备模块，不得在 L4 引入 Middleware。L6 Robot 先接收由 L4 解码并验证的 feedback，再以 `(owner_key, device_key, sample_ms)` 更新监督服务。L6 读快照并同步已有 Motor 轴反馈状态，决定应用使能及停输出，命令仍交给 DJI 适配与 `robot_tx`。通过逐帧对照后再归并 Motor 和监督时效状态。保持原输出帧、轮位、发送期限、静默默认和显式 re-arm。文件范围在获准的组合基线上锁定。Robot 与 #4/#7 文件共享，实施前由总控指定单一写入者。旧 Board C 采集消费者和 #22 的 ARM 验证可继续使用 DJI 兼容服务，待各自迁移后再单独审查旧 API 删除。

## 验收计划

| 类型 | 通过判据 |
| --- | --- |
| Host 正向 | 两套独立源配置交错更新监督实例，按 owner/device pair 核对状态、采样与 transition 时间、timeout、运输断流及恢复后新样本。DJI、达妙和编码器/PWM 都由同一 L6 test owner 调用监督 API。第二阶段另外逐字节对比 DJI 四槽组帧、达妙禁用/再使能顺序、Robot 四轮映射和零帧扫尾。 |
| Host 负向 | 校验包括重复 `(owner_key,device_key)`、缺省 owner/device、容量满表无副作用、第二次初始化、未初始化操作、unknown key、未来/重复/乱序/过期 sample、回绕、timeout 上限、首样本早于初始化、等于初始化、等于已生效恢复屏障、transport loss、reset/deinit 次序及 output 状态未重新 arm。每个拒绝都核对状态快照、时间戳及 transition mask 不被错误修改。独立 link executable 在没有任何协议 target 时成功，加入无关设备符号不得成为监督 target 依赖。 |
| ARM 与包验证 | 双板 `middleware/verify` 的 `rmec_middleware_check.elf` 用 Debug/Release 构建，保留裸机链接入口及无未定义符号的判据。双板 Robot Debug/Release、DM listen 及 Board C C620 采集候选回归。检查 ELF 符号和 MAP 依赖、静态存储预算、HEX 及默认静默入口。源码包清单覆盖新输入，PR CI 记录实际运行的组合。 |
| 实板边界 | 当前设计为离线审查。实际停输出、线侧 ACK、双总线通信、电流/电压/力矩及电气故障恢复 **NOT TESTED**。后续实板验收沿现有专项授权与台架流程执行。 |
