# System Core 启动与六层依赖边界设计

关联 [#17](https://github.com/StKooofw/RM-EC/issues/17) 和 [路线 #13](https://github.com/StKooofw/RM-EC/issues/13)。本设计的 Git 基线为 `develop` `93ec76f6d7b449d34475d98623d6636725d0ed80`，审计时 `main` 同 SHA。实施起点由总控在审查后确认。

## 当前依赖与实现差集

箭头表示源码或链接符号依赖。整机入口可以同时依赖 L2 和 L6。源文件中的组装与运行时职责共享一个编译单元时，以实际符号和编译输入判断边界。

```mermaid
flowchart LR
    Entry["双板固件入口"] --> RTOS["L2 板端 RTOS 启动"]
    RTOS --> Core["L2 System Core"]
    RTOS -->|"main 直接创建 Robot / CAN bench"| Assembly["L6 Robot 装配与台架"]
    Inputs["L3 双板 BSP robot_inputs"] -->|"main 引用 robot_ports"| Assembly
    Assembly --> App["L6 控制任务"]
    App --> Device["L4 DBUS / 裁判 / 电机"]
    App --> Algorithm["L5 控制算法"]
    V1["L3 H7 USART2 V1 后端"] -->|"直接调用 dmmc02_rs485_pins"| P4["L3 MC02 P4 BSP"]
```

| 源码树 | 已核实的边界 |
| --- | --- |
| `main` / `develop` `93ec76f6d7b449d34475d98623d6636725d0ed80` | F407 `main.c` 初始化 Core 后交给 `rtos/board_c_rtos.c`，H7 `rtos/main.c` 包含入口、Bootstrap 和调度器启动。两板 RTOS 文件直接创建 Robot 或 CAN bench 任务。双板 `bsp/*/robot_inputs.c` 引用 `robot_ports.h`，并导出带 CAN、时基和 UART 的整机端口。H7 V1 后端定义 `dmmc02_rs485`，启动和停止时直接调用 BSP 的 `dmmc02_rs485_pins`。 |
| [#4](https://github.com/StKooofw/RM-EC/pull/4) `d8f7280660deb25b2c680451983eaef3fb3779d8` | 已实现 `rmec_system_application_t` 和 `rmec_system_create_application_task`。F407 把 Robot 回调移到 `main.c`，通用 `board_c_rtos_start` 接收该回调。H7 将 Robot 包装成同类回调，组装与运行时仍在 `rtos/main.c` 内。两板仍直接创建 CAN bench。两板 BSP UART 已只导出端口和 IRQ 转发，`robots/wheeled/assembly.c` 持有 UART profile、CAN、时基和应用配置，`robot_input.c` 调公共 UART 并向 L4 递交字节和时标。F407 和 H7 的 HAL tick 分别归 TIM7、TIM23，RTOS tick 归 SysTick。 |
| [#12](https://github.com/StKooofw/RM-EC/pull/12) `ec3eb0fddecf99d550c210ebc7e44682d95e3767` | 已在 F407 Bootstrap 中根据 `application_task_created` 跳过暂停 TIM7 的自检，并新增 Robot 首次让出 CPU 及普通 RTOS 双时基用例。普通 RTOS 和独立 V1 仍执行原有自检。实施时保留这一启动性质，迁移 CAN bench 后需显式验证暂停自检是否仍适用于该镜像。 |
| [#6](https://github.com/StKooofw/RM-EC/pull/6) `d9f7efca5ff9bb2de4647fc0c7c03d08602dc6b8` 与 [#7](https://github.com/StKooofw/RM-EC/pull/7) `286bf6b3642c964c2aedc3d9d42a4df305d95515` | `bsp/dmmc02/dmmc02_rs485.c` 的 `p4_pins` 通过 `rmec_rs485_binding_t.hardware` 注入 `pins`、`sample_de` 和 `pins_isolated`，新实例的 H7 后端已无 BSP 具名调用。V1 仍由 `stm32h7_rs485.c` 直接引用 `dmmc02_rs485_pins`，且该文件提供两路径共用的 USART2 claim、时钟和复位操作。V1 RX-only/Echo 固件入口仍跑同步 V1，链接新后端供验证。`#7` 的审计 SHA 尚未包含 `#12` 的 TIM7 修复。 |

基线源码入口为 [F407 RTOS](../../platform/stm32f407/firmware/rtos/board_c_rtos.c)、[H7 RTOS](../../platform/stm32h7/firmware/rtos/main.c)、[H7 RS485 V1](../../platform/stm32h7/firmware/stm32h7_rs485.c) 和 [MC02 P4 BSP](../../bsp/dmmc02/dmmc02_rs485.c)。六层职责与横切能力沿用 [架构说明](overview.md)。

## 目标依赖

```mermaid
flowchart LR
    Entry["固件入口与镜像组装"] --> RTOS["L2 板端 RTOS 运行时"]
    Entry --> Assembly["L6 Robot / CAN bench 装配"]
    RTOS --> Core["L2 System Core 与启动回调契约"]
    Assembly --> Core
    Assembly --> BSP["L3 BSP 实例及资源绑定"]
    Assembly --> App["L6 应用任务"]
    App --> Device["L4 设备与协议"]
    App --> Algorithm["L5 控制算法"]
    App --> Ports["L3 公共总线端口契约"]
    BSP --> Ports
    BSP --> Backend["L3 MCU 外设后端及绑定描述"]
    Backend --> MCU["L1 MCU / CMSIS / HAL"]
    Backend --> Ports
```

运行时受控调用入口提供的应用回调。H7 通过板端固件入口选择 Robot 或 CAN bench，通过独立运行时编译单元接收通用描述。F407 复用 #4 的 `main.c` / `board_c_rtos.c` 分工，CAN bench 走同一注入入口。两板各自的 BSP 和时基通过 `rmec_system_config_t` 注入。镜像选择由入口与 CMake 完成。固件内诊断的选择、先后及默认行为随原镜像保留，先迁移 Robot 和 CAN bench 这一组互斥消费者。

| 所有者 | 启动、运行与退出责任 |
| --- | --- |
| 固件入口与 L6 装配 | 每个镜像选择零或一个应用创建项。向 Core 注入静态 `rmec_system_application_t`，回调和上下文有效期覆盖预调度调用。任务使用的端口、配置和静态存储保留到任务退出。创建项只验证静态配置、登记并创建任务，任务体拥有外设启停和业务恢复。 |
| L2 System Core 与板端运行时 | Core 依次校验、初始化 Platform 和 Board 并发布 `READY`。运行时建立该镜像的诊断与应用任务，至多通过 Core 执行一次应用创建。Bootstrap 最后以调度器最高优先级创建。固定 FreeRTOS 单核内核在调度器启动前由后创建的任务赢得同优先级竞争。Bootstrap 首先将 Core 置为 `RUNNING`，完成首轮启动检查后恢复原运行优先级，应用才开始运行。 |
| L3 BSP 与平台 | BSP 绑定实例、引脚、可用能力、IRQ 和资源归属。平台处理寄存器、RCC、外设中断及 MCU 私有操作。外设端口由一个任务或裸机前台拥有，复用已有 claim 和严格的构建互斥。 |
| L4、L5、L6 及横切服务 | L4 管设备和协议生命周期及数据有效性。L5 按输入、周期、单位和限幅计算控制量。L6 决定输入门控、设备组合及恢复后重新 arm。消息、事件、诊断和安全贯穿六层。 |

### 启停、失败与回滚

1. `RESET → INITIALIZING → PLATFORM_READY → BOARD_READY → READY` 由 Core 串行完成。校验、平台或板级初始化失败转 `ERROR`，沿用各自 FATAL 来源和时间戳有效位。板端入口按既有失败出口停机，避免重复进入启动。
2. 应用在 `READY` 且调度器未启动时创建。普通镜像传 `NULL` 并由入口跳过该项。创建失败保留返回码和 FATAL，退出启动路径，调度器不启动。既有静态任务此时仍未运行。调度器意外返回同样走板端启动故障出口。此阶段出现应用初始化失败时，修正配置后由受控重启重新建立静态启动状态。
3. 创建回调内调用 `rmec_system_start` 返回 `BUSY`，系统保持 `READY`。若回调把错误返回给 Core，按创建失败处理。嵌套创建触发的 `ERROR` 不能被外层成功返回覆盖。无应用的镜像仍可直接启动。
4. Bootstrap 在首个应用任务执行前发布 `RUNNING`，可用时基是外设启动前置。共享 #12 的回归判据。保留 Board C 普通 RTOS 和 V1 的暂停/恢复观测。实施时先核对 CAN bench 的时基依赖和既有自检，显式保留相应镜像的暂停策略及首个应用派发顺序。
   Board C 通过运行时回调注入的诊断任务（Topic、独立 BMI088 和 INFRA）与应用一样需要连续的 TIM7。创建成功后跳过暂停自检，不修改 System Core 的应用登记状态。普通 RTOS 与无注入的独立 V1 继续执行暂停、恢复对照。
5. 运行期由任务按实际所有权回滚。保留 #4 的双路 UART 独立启动与恢复。单路启动或运行故障只清理本路已取得的资源，健康路保持配置、运行状态和代次。故障路按独立的 RTOS tick 预算重试，停用后须通过 `deinit` 确认隔离才能重新 `init` 和 `start`。任一路重启后，两路输入重新满足新鲜度和使能条件，健康路继续运行。只有 CAN 启动失败、Robot 任务放弃运行时才释放两路输入。停机先隔离自有 IRQ 或 DE、排清本实例进度与终态，再释放能证实隔离的资源。故障保留根因、未确认进度和必要的 claim，恢复后的输出沿用现有时效与显式重新 arm 条件。

### L3 依赖检查

双板 Robot（含 BMI088 组合）、CAN bench、BMI088 示例和外置应用在链接前检查实际链接对象。检查器读取 Ninja 的头文件依赖和目标文件的全局符号。BSP、STM32 外设后端与公共端口不能包含设备、算法或应用头文件，也不能直接引用参与链接的这些模块的导出符号。STM32 外设后端还禁止直接调用 BSP。固件组装入口负责选择和传入应用。

板级 BMI088 绑定仅包含 [SPI 及片选回调、总线所有权和安装方向](../../components/bmi088/rmec_bmi088_board.h)。设备初始化、采样和释放仍由 L4 的 [设备接口](../../components/bmi088/rmec_bmi088_port.h) 提供。新增公共端口时同步核对 `system_core_gate.py` 中的 `PORT_COMPONENTS`。此门禁无法推断函数指针的运行时目标，也不覆盖未构建的镜像。

### H7 RS485 V1 和异步实例

将旧 `dmmc02_rs485` 公开对象移到 BSP，实现为对私有 V1 平台操作的薄转接。BSP 提供同一个只读 P4 引脚描述给两条路径，V1 平台 `start` 接收描述，运行期仅通过实例绑定调用引脚操作。把描述确立为静态绑定，确保启动失败与 `send` 超时触发的现有 V1 停止路径都能隔离 DE 并释放相同 claim。BSP 保持 `dmmc02_rs485` 的符号名、函数签名和同步返回语义，保留 RX-only、Echo 及 V1 的原始启动顺序和 TX 等待 TC 的行为。异步实例沿用已有 `hardware` 参数与隔离验证。两个后端入口共享 USART2 claim、预检、门控和复位。P4 资源归 BSP，平台只配置 USART2，校验 USART2/UART5 的共享 PCLK1 与 `USART234578SEL`，保留 UART5、PD2 和共享 GPIOD 状态。使用实际调用点验证 V1 的启动、发送超时、停止和重启。

## 实施顺序与验收

**第一步**在批准的公共组合 SHA 上复核 `#4`、`#12`、`#7` 的祖先和冲突，并以本节的离线前置证据对照。复用 `#4` 的一项静态回调和 BSP UART 边界，按上图抽出 H7 运行时并迁移两板 CAN bench 组合。Board C 的 CAN bench 当前直接创建任务，`application_task_created` 仍为假。迁移为通用回调会改变 TIM7 暂停自检的选择。用 CAN bench 首次派发验证 TIM7 连续可用，保留普通 RTOS 和独立 V1 的暂停/恢复对照。第二步在 RS485 对应实现基线上处理 V1 注入与共享 claim。两个改动分别提交并运行自己的定向回归，随后做同 SHA 组合回归。

本地验证输入为组合树 `64700005ced110951940f0c8290bc1964a66336d`，公共集成起点仍待总控批准。按 CMake codemodel、实际编译命令和 ARM `nm -u` 对账，以下六种 ARM 构建均通过。历史 `system-core-baseline/runtime-undef.csv` 的六条对象记录也已复读匹配 SHA-256 和选定符号。

| 实测预设 | 入口与运行时对象的依赖 |
| --- | --- |
| `f407-robot-debug` | `main.c.obj` 引用 `rmec_wheeled_robot_create_task`，由 `robots/wheeled/assembly.c` 提供。`board_c_rtos.c.obj` 只引用通用应用创建入口。 |
| `f407-can-bench-debug` | `board_c_rtos.c.obj` 直接引用 `rmec_can_bench_create_task`，并保留条件性的通用入口引用。具体创建函数由 `application/can_bench/can_bench.c` 提供。 |
| `f407-rtos-debug` | `main.c` 传空应用描述。运行时对象保留条件性的通用入口引用，无具名 L6 引用。 |
| `dmmc02-robot-debug` | H7 `rtos/main.c.obj` 同时包含镜像组装和运行时，引用通用入口及 `rmec_wheeled_robot_create_task`。 |
| `dmmc02-can-bench-debug` | 同一个 H7 `rtos/main.c.obj` 直接引用 `rmec_can_bench_create_task`。 |
| `dmmc02-rtos-debug` | H7 `rtos/main.c.obj` 仍含入口与运行时，无具名 APP 创建引用。 |

仓库外 `system-core-preflight-64700005/` 归档包含 `handoff.md`、`preflight.py`、实际对象对账和夹具结果。精确输入树 Host 通过 123/123。两板 ARM 链接夹具共 **8 个拒绝、6 个允许**。每板拒绝本地声明并直接调用 Robot 或 CAN bench 两例，以及运行时直接链接 Robot 或 CAN bench 两例。每板允许普通空描述、Robot 通用回调和 CAN bench 通用回调。14 个夹具均可生成 ELF，门禁单独判定依赖违规。该证据限于对象、构建关系和既有 Host 行为。

| 检查 | 通过判据 |
| --- | --- |
| 架构检查 | 在 `tools/team` 放置定向依赖检查并纳入已有 Python 测试发现。解析目标源清单和实际编译输入，拒绝 `components/system` 的 FreeRTOS、HAL、板级和应用 include，拒绝两板可复用 RTOS 运行时及 BSP 对 `application/`、`robots/`、`robot_ports.h` 的依赖。按下文检查两板运行时的具名未定义符号及链接依赖。从 Ninja Robot 链接命令提取对象和链接静态库成员，对其中位于 `platform/stm32*/firmware/` 根目录的 `stm32*.c` 外设后端，将未定义符号与同镜像 BSP 导出集合比较，拒绝外设后端对 BSP 符号的直接引用，同时保留 RTOS 子目录和入口对 BSP 的合法配置依赖。该检查验证链接符号边界，不负责拒绝 BSP 头文件包含。用 ARM 对象符号表检查 H7 RS485 后端无 BSP 具名未定义符号，同时检查最终镜像的公开符号和向量归属。 |
| 启动 Host | 回归 Core 一次性 Platform/Board 初始化、`READY` 时仅一次创建及 `RUNNING` 前禁止启动端口。用板端启动替身验证任务顺序、失败时不启动调度器、普通镜像跳过应用创建、两板与 CAN bench 选择正确。复用 #12 的 Robot 首次派发 TIM7 与普通 RTOS 对照，并覆盖 H7 的 Bootstrap 上下文及 HAL/RTOS 双时基。 |
| 端口与应用 Host | 跑全部 CTest。保留双板 Robot UART 和各档裁判波特率测试。执行 V1 RS485、Echo 工装和异步 USART2 寄存器替身，验证 V1 超时回滚、V1/异步双向 claim 冲突无副作用、DE 隔离、UART5 和共享 mux 不变以及重新领取。核对默认静默和失败后的输出门控。 |
| 双板 ARM 与 CI | 干净目录执行两板 Robot Debug/Release、普通 RTOS Debug/Release 和裸机 Debug/Release。追加 Board C 的 Sensor V1、独立裸机诊断、两板 CAN bench、H7 UART V1 与 Robot 921600，以及 MC02 RS485 RX-only/Echo Debug/Release。校验同一 USART 多所有者构建拒绝、ELF 启动和强向量、MAP 静态任务及 RAM、HEX 地址和扇区。记录 CI 的完整 SHA、事件及结果，专项组合补充独立构建日志。 |
| 实板 | 软件构建和替身验证之外，实际双板启动、真实 UART 对端及 P4 DE/RE、电气周转和恢复为 **NOT TESTED**。MC02 Topic/Daemon 候选已完成独立 Debug/Release 运行验证。Issue #18 已关闭，不再作为其他 MC02 候选写入的长期阻塞。板测按正常 Flash 操作流程核对目标和本次扇区。 |

### 两板 RTOS 运行时的链接门禁

分别检查 Board C 和 DM-MC02 的 Robot、CAN bench 与普通 RTOS 组合。正式门禁须按实际编译输入识别运行时、固件组装入口和 L6 的目标角色，并从实际 L6 对象及库提取符号导出集。检查运行时自身的目标链接边，包括经别名引入的目标，覆盖静态库和对象库，并在最终链接前将运行时对象的具名未定义符号与该导出集比对。运行时直接链接 L6 目标或引用 L6 导出符号均判失败，即使最终 ELF 可以成功链接。夹具中的目标名和两个创建函数只用来验证检测方法。门禁报告板卡、组合、引用对象或链接目标及违规符号。最终固件目标仍可由组装入口汇集运行时和所选 L6 模块。

| 用例 | 门禁预期 |
| --- | --- |
| 违规 include 或编译输入 | 向两板运行时加入 `robot_ports.h`，或把 L6 源文件编入运行时目标，各自触发拒绝。 |
| 本地声明 Robot 入口 | 在各板运行时源文件用本地函数原型声明并调用 `rmec_wheeled_robot_create_task`，不引入 L6 头文件。即使组装提供定义，符号检查也拒绝运行时对象。 |
| 本地声明 CAN bench 入口 | 在各板运行时源文件用本地函数原型声明并调用 `rmec_can_bench_create_task`，不引入 L6 头文件。用现有两板的直接声明和调用校验这条负向路径。 |
| 直接链接 L6 | 给两板运行时目标加上 Robot 或 CAN bench 的链接依赖，即便没有引用其函数，目标依赖检查仍拒绝。 |
| 通用回调 | 组装入口构造 `rmec_system_application_t` 并选择 Robot 或 CAN bench 回调。运行时通过 `rmec_system_create_application_task` 提交通用描述，Core 经函数指针调用。两板相应组合通过门禁，具体创建符号只由组装路径引用。 |
