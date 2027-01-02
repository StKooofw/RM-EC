# 双板应用模板

模板通过 System Core 的 `rmec_system_application_t` 注册一个静态 FreeRTOS 任务。任务每隔 100 ms 将实际调度 tick 发布到公共 Topic，读取新消息并更新 `rmec_starter_observed_tick`。同一任务拥有 Topic 和订阅游标。要加入第二个任务，请使用 `rmec_topic_rtos.h` 的同步接口。

单任务模板在创建前登记 `rmec_starter_tasks` 的槽 0。创建失败释放登记，重复创建返回 `RMEC_ERROR_BUSY`，避免重用运行中的静态任务存储。任务每轮更新运行次数、最大启动抖动、执行用时和栈余量。暂停后查看 `slots[0].stats`，执行预算默认为 5 ms，不计周期等待和栈扫描。修改周期或任务参数时同步核对任务合同。

双任务应用可使用 [rmec_application_tasks.h](../framework/rmec_application_tasks.h) 的 `rmec_application_tasks_create`。参照 `topic_daemon.c` 或 `sensor_guard.c`，按依赖顺序填写任务表，先创建订阅者，再把它的句柄交给发布者。每组独占一份清零的登记表，数组下标即任务槽。每项提供独立静态 TCB 和与合同字数相符的栈。每个栈至少分配 `configMINIMAL_STACK_SIZE` 个 `StackType_t` 元素，双板当前均为 128 个。实际深度仍须按任务调用链和实测栈余量确定。句柄输出可选，使用时应初始为空。仅在调度器启动前调用。调度器已运行或已挂起时返回 `RMEC_ERROR_NOT_SUPPORTED`，不登记任务，也不写入句柄。登记失败时不创建任何任务。创建中断时只撤销尚未创建的槽，已创建任务继续占有静态存储直至复位。创建回调须向 System Core 返回原错误，禁止带着残缺的一组任务启动调度器。

在任务上下文用 `rmec_application_task_snapshot(&rmec_sensor_guard_tasks, 1U, &copy)` 读取生产者，`copy` 是调用方独占的 `rmec_task_slot_t`。返回 false 时保留原值。写入方用 `rmec_application_task_begin` 和 `rmec_application_task_end` 包围工作段，等待通知和周期延时放在段外。监督者可能在生产者完成本轮前被唤醒，此时 `running` 为真，运行次数和超预算次数只计已完成的周期。耗时包含抢占，CPU 占用另看调度器统计。

周期发布任务、输入组件示例及 GPIO、ADC、SPI 采样示例均用 `xTaskPeriodicDelay()` 等待下一次计划唤醒。周期从任务开始时的 tick 计算，处理或抢占跨过一个以上唤醒点时直接等待下一个唤醒点。消息时间戳仍取实际发布时刻。

单任务示例同样通过任务登记表保留静态存储。GPIO 和输入组件每周期统计一次，ADC 和 SPI 统计完整采样批次，I2C、设备识别和 PWM 统计完整启停过程。周期任务的等待不计入执行时间，批次内的等待计入批次耗时。可在对应源文件中查找 `rmec_task_registry_t` 取得登记表名称。

## 构建与观察

从仓库根目录执行。先按[工程入口](../../README.md)准备对应板卡 SDK 和 FreeRTOS。使用不同构建目录保存参考应用和新应用的产物。

```powershell
cmake --preset f407-rtos-debug -B out/build/f407-starter-debug "-DRMEC_APPLICATION_SOURCE=robots/starter/application.c"
cmake --build out/build/f407-starter-debug

cmake --preset dmmc02-rtos-debug -B out/build/dmmc02-starter-debug "-DRMEC_APPLICATION_SOURCE=robots/starter/application.c"
cmake --build out/build/dmmc02-starter-debug
```

Release 使用 `f407-rtos-release` 和 `dmmc02-rtos-release`，并选择独立的 Release 构建目录。Board C 固件目标为 `rmec_board_c_rtos_application`，DM-MC02 固件目标为 `rmec_dmmc02_rtos_application`。各目标生成 ELF、MAP、HEX 和 System Core 依赖检查结果。链接后通过工具链随附的 Arm GDB 模拟器执行固件入口，验证板端启动函数收到应用描述符。

连接板卡后，按[双板验收流程](../../docs/development/dual-board-validation.md)执行。用 ELF 的 Debug 符号查看 `rmec_starter_observed_tick`。在前后两次暂停时读取该值，中间让调度器自由运行约 1 秒。用 `(uint32_t)(after - before)` 计算无符号前向差值，回绕时算法相同。按实际运行窗口核对增量，双板时基均为每毫秒 1 tick，允许至多一个 100 ms 发布周期的采样误差和已记录的计时误差。记录板卡、源码 SHA、固件哈希、运行窗口和两次读数。MC02 写入遵循上述双板验收流程中的逐次核对。

## 仓库外双任务示例

应用安全状态使用固定地址的 `rmec_application_runtime_t`，初始化后传指针，禁止按值传递或搬移。同一输出绑定只交给一个运行时。旧副本不能启动、停止、恢复或确认失能。升级时请重编应用和框架，运行时结构新增了地址字段。

[`topic_daemon.c`](topic_daemon.c) 通过同一个应用描述符创建静态发布和订阅任务。发布任务每隔 500 ms 发送一次 tick，订阅任务通过 Topic 通知唤醒，使用 Daemon 判断 100 ms 时效并记录失联及恢复。应用还使用 Robot Application Framework 的运行状态与安全接口。启动时先失能输出，输入超时后撤销软件输出权限，恢复到 READY 后仍须由应用显式启动，示例只在 Daemon 收到新的在线样本后重新使能。观察结构分别记录失能回调结果和软件权限状态，避免把软件权限撤销误报成物理输出已失能。 使用 `rmec_application_runtime_inhibit_confirmed()` 读取应用回调确认。输出未确认失能时，显式调用 `recover()` 会先尝试失能，即使输入仍不可用。如果首次成功调用 `ready()` 前发生故障，`recover()` 可补做失能，但成功失能后仍返回 `RMEC_ERROR_NOT_INITIALIZED`，故障保持锁存，须重新完成应用初始化。已完成启动的应用在隔离成功且恢复条件满足后才能返回 READY，随后仍需单独调用 `start()`。它只依赖公共 System Core、FreeRTOS、Topic、Daemon 和 Framework API。框架不需要知道它的任务名称、节奏或观察变量。

如果订阅任务延迟执行，且最新消息与前一条有效消息的发布时间差已达到超时阈值，示例先失能并丢弃这条覆盖旧值的消息。之后发布的新鲜样本才能触发恢复和显式启动。

检查跨任务 Topic 的当前时效时，使用 `rmec_topic_read_current_locked()`，在同一临界区采样接收时钟和读取消息。时钟回调须能在任务临界区调用，并与发布者使用同一时基。返回的时间戳也用于同一轮 Daemon 检查。

固定有效期且需要永久丢弃过期消息时，像 Topic 和 ADC 示例一样使用 `rmec_topic_consume_current_locked()`。它在过期时只更新当前订阅者的游标，不复制数据。即使停发期间时钟完整回绕，已判过期的消息也不会再次返回 `NEW`。只在收到 `NEW` 时记录成功接收，不能用该游标的 `seen` 判断是否获得过有效数据。订阅者仍须在一个时钟周期内检查过期状态。

同一示例通过 Task Registry 登记通知驱动的订阅任务和 500 ms 发布任务。`rmec_second_app_tasks.slots[0]` 和 `[1]` 分别记录两路已完成周期数、最长处理时间、5 ms 预算超限次数和剩余栈字数。发布任务还记录周期抖动。处理耗时包含期间的抢占，等待通知和周期延时在计量区间之外。任务通过同一临界区更新共享登记表。

```powershell
$appDir = Join-Path ([IO.Path]::GetTempPath()) ('rmec-app-' + [guid]::NewGuid())
New-Item -ItemType Directory -Path $appDir | Out-Null
$app = Join-Path $appDir 'application.c'
Copy-Item -LiteralPath robots/starter/topic_daemon.c -Destination $app
cmake --preset f407-rtos-debug -B out/build/f407-topic-daemon-app "-DRMEC_APPLICATION_SOURCE=$app"
cmake --build out/build/f407-topic-daemon-app
```

DM-MC02 使用 `dmmc02-rtos-debug` 并指定另一构建目录。两板也可换用对应 Release preset。CI 分别构建仓库内单任务模板与从仓库外加载的双任务示例。实板按[双板应用框架现场包](../../docs/development/HARDWARE_ACCEPTANCE.md#双板应用框架现场包--2d360dd)采集 `rmec_second_app_observation`，核对两秒以上窗口中的新样本、超时和恢复计数，以及恢复样本的时间戳。板端结果与构建证据分别登记。

## 创建新应用

1. 复制 `application.c` 到自己的应用目录，保留 `rmec_application` 描述符，替换任务名称、周期和任务代码。创建函数负责静态分配并返回任务创建结果。
2. 在自己的配置命令中填写 `RMEC_APPLICATION_SOURCE`。应用可置于框架仓库外，此时填写源码绝对路径。用 `-B` 指定独立构建目录。System Core 检查会从实际链接输入识别应用对象，并检查运行时对应用符号的依赖。
3. 从[接口文档](../../docs/modules/interface.md)和[移植指南](../../docs/development/porting.md)选择所需组件。应用声明设备配置、任务所有权、失效行为和恢复策略，板卡提供实际资源绑定。使用新外设时，为对应固件补充源码、库和资源配置。
4. 保存新应用的构建命令、产物摘要、任务运行结果及所用公共接口。用独立的参考应用构建记录核对共用组件和板卡适配。

把应用拆成多份 C 源码时，用 `RMEC_APPLICATION_SOURCE` 指定装配入口，再用 `RMEC_APPLICATION_EXTRA_SOURCES` 传入以分号分隔的任务和辅助源码。仓库外源码使用绝对路径。只有一个源文件定义 `rmec_application`，System Core 对每个应用对象核对实际链接和依赖方向。

### 在 VS Code 中附加外置应用

先用独立目录构建应用，保留带 Debug 符号的 ELF：

```powershell
$app = (Resolve-Path .\robots\starter\topic_daemon.c).Path
cmake --preset f407-rtos-debug -B out/build/external-application `
  "-DRMEC_APPLICATION_SOURCE=$app"
cmake --build out/build/external-application
```

在 Run and Debug 中选择 `Attach Board C external application (Horco)` 或 `Attach DM-MC02 external application (Horco)`。首次启动会提示输入对应 ELF 路径，调试器配置会根据所选板卡使用现有 Horco OpenOCD 配置。应用源码、构建目录和 ELF 可以位于仓库外，调试窗口中的变量应使用同一次构建的 ELF。Release 构建会为 `RMEC_APPLICATION_SOURCE` 和 `RMEC_APPLICATION_EXTRA_SOURCES` 中的应用源文件保留调试信息。可在 GDB 中用 `p/x &rmec_motor_example.done` 查看电机环回示例的字段地址。优化仍然生效，局部变量可能无法查看。

### 选择公共组件

按任务查阅[外置应用接口索引](../../docs/modules/interface.md#外置应用接口索引)，可直接打开公开头文件和相应示例。

`RMEC_APPLICATION_COMPONENTS` 接收分号分隔的组件名。支持 `algorithms`、`dbus`、`referee`、`motor`、`motor_supervision`、`dji_motor`、`dm_motor`、`i2c`、`ist8310`、`vl53l0x`、`spi`、`bmi088`、`can`、`uart_async`、`uart_console`、`rs485`（仅 DM-MC02）、`pwm`、`adc` 和 `gpio`。使用 CMake preset 选择板卡，应用选择所需组件并通过公开头文件调用。组件依赖由框架构建处理，外设实例仍由应用装配从板级绑定取得。

选择 `gpio` 时，[`gpio_key.c`](gpio_key.c) 用公共 `rmec_gpio_read_user_key()` 每 20 ms 读取板载输入。BSP 在应用启动前完成配置，Board C 使用 PA0 上拉，DM-MC02 使用 PA15 无内部上下拉。`rmec_starter_gpio_key` 记录返回码、成功采样数和原始高低电平。代码在两板完全相同。该接口没有去抖，按键业务逻辑由应用定义。

```powershell
cmake --preset f407-rtos-debug -B out/build/f407-gpio-example `
  "-DRMEC_APPLICATION_SOURCE=robots/starter/gpio_key.c" `
  "-DRMEC_APPLICATION_COMPONENTS=gpio"
cmake --build out/build/f407-gpio-example
```

DM-MC02 使用 `dmmc02-rtos-debug` 和独立构建目录。

选择 `ist8310` 或 `vl53l0x` 会自动带入公共 I2C 接口和板级总线。把 [i2c_device_id.c](i2c_device_id.c) 复制到外置应用目录，用下面的命令构建。组件选择只负责链接，设备型号、总线、速率和复位由应用装配决定。

```powershell
cmake --preset f407-rtos-debug -B out/build/team-compass "-DRMEC_APPLICATION_SOURCE=$app/i2c_device_id.c" -DRMEC_APPLICATION_COMPONENTS=ist8310
cmake --build out/build/team-compass
cmake --preset dmmc02-rtos-debug -B out/build/team-range "-DRMEC_APPLICATION_SOURCE=$app/i2c_device_id.c" -DRMEC_APPLICATION_COMPONENTS=vl53l0x
cmake --build out/build/team-range
```

Board C 取得 I2C3 后通过 PG6 复位板载 IST8310，读取 ID 应为 `0x10`。MC02 需要默认地址、默认寄存器页的外接 VL53L0X，独占 I2C2 PB10/PB11，不接共用引脚的 LCD。读取 ID 应为 `0xEE`。两者都只写寄存器索引，不启动测量。观察 `rmec_device_id`，完成需 `done`、`matched` 均为真且 `init/read/release` 均为 `RMEC_OK`。无应答时查看 `io.reason` 与 `io.needs_reinit`。总线被占用时不会复位传感器或释放别人的实例。识别成功不证明测量精度。

选择 `i2c` 时，[`rmec_board_i2c_default`](../../components/i2c/rmec_i2c.h) 提供默认实例和时钟配置。以 [`i2c_lifecycle_app.c`](i2c_lifecycle_app.c) 为 `RMEC_APPLICATION_SOURCE`，以 [`i2c_lifecycle.c`](i2c_lifecycle.c) 为 `RMEC_APPLICATION_EXTRA_SOURCES`。同一份任务源码在 Board C 使用 I2C3（400 kHz），在 DM-MC02 使用 I2C1（100 kHz）。DM-MC02 外接 VL53L0X 的示例仍选择 I2C2。任务初始化并释放总线，观察 `rmec_starter_i2c_done` 及两次状态。接入实际 I2C 设备前按[板卡资源和单所有者合同](../../docs/modules/i2c.md)核对引脚及接口占用。

选择 `can` 时，[`can_lifecycle.c`](can_lifecycle.c) 和 [`can_motor_loopback.c`](can_motor_loopback.c) 均将 [`rmec_can_instance.h`](../../components/can/rmec_can_instance.h) 中的 `rmec_board_can1` 传给 `rmec_can_instance_init`。该只读指针指向 Board C 的 CAN1 或 DM-MC02 的 FDCAN1，复用原有 Classic CAN 绑定和独占资源。应用无需板型宏或私有 BSP 头文件。其中 `can_lifecycle.c` 只进入静默模式，不提交发送请求。观察 `rmec_starter_can_observation` 中初始化、启动、运行状态、停止和释放的结果。每个板卡绑定只允许一个实例所有者。

静默 CAN 和 P4 纯接收示例分别使用 `rmec_starter_can_tasks` 和 `rmec_starter_rs485_tasks` 的槽 0。创建失败可在调度器启动前重新登记，成功后在调度器启动前重复创建返回 `RMEC_ERROR_BUSY`，调度器已运行或挂起时返回 `RMEC_ERROR_NOT_SUPPORTED`。外设释放后任务仍在等待，不能复用其静态栈。统计包含外设启停与监听，排除完成后的等待。CAN 预算 1000 ms，P4 预算 5000 ms，超预算只记录诊断，不改变接收超时。

```powershell
cmake --preset f407-rtos-debug -B out/build/f407-can-example `
  "-DRMEC_APPLICATION_SOURCE=robots/starter/can_lifecycle.c" `
  "-DRMEC_APPLICATION_COMPONENTS=can"
cmake --build out/build/f407-can-example
```

DM-MC02 使用 `dmmc02-rtos-debug` 和独立构建目录。真实 CAN 收发按[线侧验收](../../docs/development/dual-board-validation.md#classic-can)执行。

### 独立反馈监督

[`motor_supervision.c`](motor_supervision.c) 只选择 `motor_supervision`。单个后台任务独占监督实例，以系统毫秒时钟为合成反馈打时间戳，无需 CAN、电机协议或执行器。可复制该文件到仓库外，再将下面的源文件参数指向副本。

```powershell
cmake --preset dmmc02-rtos-debug -B out/build/feedback-guard -DRMEC_APPLICATION_SOURCE=robots/starter/motor_supervision.c -DRMEC_APPLICATION_COMPONENTS=motor_supervision
cmake --build out/build/feedback-guard
```

Board C 使用 `f407-rtos-debug` 和独立构建目录。查看 `rmec_supervision_example`，等待 `done=true`。预期 `status=RMEC_OK`，首次反馈后等待超过 50 ms，`offline.reason=RMEC_MOTOR_SUPERVISION_FEEDBACK_TIMEOUT`。恰在截止时刻采集的延迟反馈应返回 `stale_status=RMEC_ERROR_TIMEOUT`。更新鲜的反馈使 `recovered.state=RMEC_MOTOR_SUPERVISION_ONLINE`、`recovered.transitions=3`。恢复在线只表示反馈有效，应用仍须独立判断是否允许输出。

### CAN 内环回与电机反馈超时

[`can_motor_loopback.c`](can_motor_loopback.c) 将 CAN1 或 FDCAN1、DJI 解码和通用电机服务装配到一个静态任务中。使用板内环回，断开外部总线和执行器。只提交合成反馈帧，计算值留在 RAM。不要把此例改成主动总线模式。实际控制任务应每个周期按当前时间检查反馈，这里的 55 ms 延时用于模拟反馈中断。

```powershell
foreach ($board in 'f407','dmmc02') {
    $build = "out/build/$board-can-motor"
    cmake --preset "$board-rtos-release" -B $build `
        "-DRMEC_APPLICATION_SOURCE=robots/starter/can_motor_loopback.c" `
        "-DRMEC_APPLICATION_COMPONENTS=can;motor;dji_motor"
    if ($LASTEXITCODE) { throw 'configure failed' }
    cmake --build $build
    if ($LASTEXITCODE) { throw 'build failed' }
}
```

示例通过公共任务组登记一个后台任务。试次结束后查看 `rmec_motor_example_tasks.slots[0]`，确认 `running=false`、`stats.runs=1`，并检查剩余栈字数。耗时覆盖初始化至清理，含反馈和失联等待，不含结束后的空闲循环。315 ms 的观测预算按三轮各 50 ms 反馈时限和 55 ms 失联等待计算，超预算单独记录。

每轮先计算速度控制量，再以本轮反馈为相对零点。位置目标依次为 12、−12、0 个编码器计数，外环每计数对应 2 RPM，限速 ±20 RPM。速度反馈分别为 12、13、14 RPM，因此 `position_effort` 应为 16、−66、−28。第三轮的负值来自零目标速度与正反馈转速之差。反馈超时会清除位置原点，下一轮必须重新归零。所有结果仅写入 RAM。

观察 `rmec_motor_example`。`done` 仅表示试次结束。四项状态均须为 `RMEC_OK`，反馈、使能前拒绝和超时各 3 次，`effort` 应为 36、34、32，三次 `age_ms` 均至少 50。样本年龄从本地提交合成帧时算起，包含排队时间。出队或使能前已满 50 ms 时以 `RMEC_ERROR_TIMEOUT` 结束试次。每次收到新反馈后先验证未使能命令返回零，再显式使能。任务退出试次时先失能电机，停止 CAN，取走可能残留的发送结果，再释放实例。停止失败时保留所有权，禁止另一个任务接管。该例不覆盖真实电机或线侧 ACK。

UART 收发示例共用 L6 任务创建接口，分别登记在 `rmec_starter_uart_rx_tasks` 和 `rmec_starter_uart_diag_tasks` 的槽 0。调度前创建失败可重试，创建成功后再次调用返回 `RMEC_ERROR_BUSY`。后台任务统计从初始化到释放的总耗时（含等待）和栈余量，不计结束后的空闲循环。接收预算按最大轮数乘 10 ms，诊断发送预算为 1000 ms，均用于观察，不改变收发超时。

选择 `uart_async` 时，[`uart_rx_lifecycle.c`](uart_rx_lifecycle.c) 从 [`rmec_board_uart_inputs`](../../components/uart/rmec_uart_inputs.h) 取出 `referee` 和配套的 `referee_profile`。修改配置时先复制 profile。用绑定的 `time` 计算接收事件年龄，`max_age_ms` 是取出 DATA 时观察到的最大毫秒差，不能混用调度器时钟。Board C 使用 USART6，DM-MC02 使用 USART1，均为 115200 8N1。板卡绑定提供中断分发，应用任务持有接收口。示例等待 10 ms 后分批读取，重复 50 轮。每批 16 个事件，出现短批或达到 16 批即让出，避免持续输入独占任务。115200 8N1 连续输入每 10 ms 约 115 字节，实际调度延迟和线路吞吐需另测。硬件错误时结束读取并执行停机与释放。初始化报告硬件错误时，或停止失败时，仍调用释放接口确认隔离。分别检查 `init_status`、`stop_status` 和 `deinit_status`，释放失败时驱动继续持有该端口。观察 `rmec_starter_uart_rx_observation` 的状态、接收字节和断流计数。仅在 `final_status_result == RMEC_OK` 时读取停机后的 `known_dropped`（含未读尾部字节）及 `unknown_loss_events`。零 GAP 不能单独证明无丢失，仍需对照发送端记录。当前接口支持 RX，现场的有效收发和异常恢复另行验收。

```powershell
cmake --preset f407-rtos-debug -B out/build/f407-uart-rx-example `
  "-DRMEC_APPLICATION_SOURCE=robots/starter/uart_rx_lifecycle.c" `
  "-DRMEC_APPLICATION_COMPONENTS=uart_async"
cmake --build out/build/f407-uart-rx-example
```

DM-MC02 外置应用可选择 `rs485`，使用现有 P4/USART2 公共异步实例。 [`rs485_rx_lifecycle.c`](rs485_rx_lifecycle.c) 启动纯接收并记录启动 GAP，随后最多监听 5 秒，收到首字节、超时或出错后停止并释放资源。查看 `rmec_starter_rs485_observation`，仅当 `byte_status == RMEC_OK` 时读取 `first_byte`（允许零值）。`line_gaps` 保留监听期间的线路异常位。无对端时预期 `RMEC_ERROR_TIMEOUT`。空闲或异常时每次让出一个 tick，适合单字节演示，不保证连续帧无丢失，不发送数据。Board C 的该配置会在 CMake 提示不支持。物理收发与方向切换按[双板验收流程](../../docs/development/dual-board-validation.md#mc02-rs485-与真实输入)测试。

```powershell
cmake --preset dmmc02-rtos-debug -B out/build/dmmc02-rs485-rx-example `
  "-DRMEC_APPLICATION_SOURCE=robots/starter/rs485_rx_lifecycle.c" `
  "-DRMEC_APPLICATION_COMPONENTS=rs485"
cmake --build out/build/dmmc02-rs485-rx-example
```

选择 `adc;algorithms` 时，外置应用可通过 `rmec_board_adc` 启动并采样，无需包含 MCU HAL 头文件。把 [`adc_sampling.c`](adc_sampling.c) 复制到框架目录之外，用 `f407-rtos-release` 或 `dmmc02-rtos-release` 构建。

```powershell
cmake --preset f407-rtos-release -B out/build/team-adc `
  "-DRMEC_APPLICATION_SOURCE=$app/adc_sampling.c" `
  "-DRMEC_APPLICATION_COMPONENTS=adc;algorithms"
cmake --build out/build/team-adc
```

由一个任务独占 ADC。Board C 的通道顺序为 PF10、内部温度及 VREFINT。DM-MC02 为 PC4、PA5。使用配对 ELF 观察 `rmec_starter_adc_observation`，其中每路保存成功次数、失败次数和最后一次成功的原始值。每个通道独立调用 `rmec_lowpass_step`。首次成功时以原始值初始化，随后每次更新四分之一的差值。读取失败时该路 `filtered[i].ready` 变为假，保留上次成功的 `channel[i].last_raw` 供诊断。恢复首样重新初始化。仅在 ready 为真时使用 `filtered[i].value`，单位为 ADC 计数。示例不把名义换算当作实测电压。

[`sensor_guard.c`](sensor_guard.c) 展示两个任务通过 Topic 组合 ADC 和板载 PWM。把示例复制到仓库外，用 `-DRMEC_APPLICATION_COMPONENTS="adc;pwm"` 选择公共组件。生产任务每 25 ms 采 ADC 通道 0，从调用 ADC 读取前开始计时。读取或调度耗时达到 125 ms 时，该读数已过期。生产任务跳过错过的周期，等到下一计划时刻再采样。监控任务独占 PWM，125 ms 无新鲜数据时失能。该示例只使用 Board C 蓝灯或 DM-MC02 蜂鸣器。

监控任务优先启动。PWM 被占用或初始化失败时，采样任务不启动 ADC。监控任务因故障永久退出后，采样任务停止后续周期。若在转换返回时已观察到退出，就丢弃本次结果。已经启动的 ADC 仍按板级接口约定保留到复位。普通安全停机期间继续采样，以便判断恢复条件。

ADC 启动失败时，查看 `adc_start_status`。生产任务不再读取 ADC，监控任务在下一轮检查时丢弃使能请求、进入 `FAULT` 并尝试释放 PWM。单独核对 `pwm_release_status`，只有 `RMEC_OK` 表示 PWM 已释放。暂停发布或调度延迟不会清除启动故障。排除故障后需重新启动应用。

ADC 转换失败时，生产任务把错误和累计失败次数随 Topic 发布。监控任务看到失败次数变化就进入安全停机，无需等到 125 ms 超时。失败时和恢复当次的使能请求都会丢弃。排除故障后，下一次成功采样只能恢复到 READY，需重新显式使能。若通知合并，最新读数可能已经成功，仍需检查 `rmec_sensor_guard_observation.adc_failures` 的变化。`adc_read_status` 表示最近收到的转换结果，`last_raw` 和 `samples` 只在收到成功样本时更新。

监控任务处理首个样本时会丢弃提前写入的使能请求。调试时先确认 `rmec_sensor_guard_observation.samples` 推进且 `state=READY`。将 `rmec_sensor_guard_enable` 置 1 显式启用。将 `rmec_sensor_guard_pause` 置 1 后确认 `SAFE_STOP`、输出许可为 0、板端低电平。监控任务看到暂停标志时会丢弃使能请求，即使最后的样本仍有效。暂停只模拟停止发布，已运行的输出按原来的 125 ms 时限失能。应用就绪后，如果已收到的样本过期，或新样本跨过了完整的超时窗口，也会先进入 `SAFE_STOP`。即使同轮收到使能请求，仍要等下一次新样本恢复到 `READY` 后再发送新请求。解除暂停后确认数据重新推进、状态回到 `READY` 且板端继续保持低电平，再发送下一次显式使能。该步骤模拟采样中断，保留真实 ADC 和 PWM 硬件路径。

运行时，监控任务在每次唤醒且输入仍有效时复核已启用的 PWM。该任务独占通道，其他任务不得通过同一句柄更改使能。若输出检查失败，应用进入 `FAULT`，撤销输出许可并尝试释放通道。此时恢复 ADC 发布或再次写使能请求都不会重启输出。先排除硬件故障，再重新启动应用。

选择 `pwm` 时，[`pwm_lifecycle.c`](pwm_lifecycle.c) 和 [`sensor_guard.c`](sensor_guard.c) 通过 [`rmec_board_pwm_indicator`](../../components/pwm/rmec_pwm.h) 使用板载指示器。Board C 绑定 TIM5 的蓝色 LED，DM-MC02 绑定 TIM12 的蜂鸣器。公共指针与板级名称指向同一实例，交给同一个任务独占。把该文件复制到框架目录之外，使用 `f407-rtos-release` 或 `dmmc02-rtos-release`。示例仅控制板载负载。

```powershell
cmake --preset f407-rtos-release -B out/build/team-pwm `
  "-DRMEC_APPLICATION_SOURCE=$app/pwm_lifecycle.c" `
  "-DRMEC_APPLICATION_COMPONENTS=pwm"
cmake --build out/build/team-pwm
```

`rmec_starter_pwm_observation.phase` 的 1–6 依次为就绪、启用、失能、恢复至就绪、显式重新使能和释放。阶段 2、5 才授予输出许可。`operation_status` 和 `release_status` 均应为 `RMEC_OK`。前五个阶段各保留 500 ms，使用配对 ELF 观察状态，并在板端采集实际输出。

选择 `spi` 时，[`spi_gyro_id.c`](spi_gyro_id.c) 通过 [`rmec_board_gyro_spi`](../../components/spi/rmec_spi.h) 取得 Board C SPI1 或 DM-MC02 SPI2 和陀螺片选。任务按模式 3、时钟上限 500 kHz 申请总线。仅在申请成功后调用可选的 `prepare`，准备失败时释放总线并单独记录释放结果。用 `-DRMEC_APPLICATION_COMPONENTS=spi` 运行示例，观察 `rmec_starter_spi_observation` 中的三项状态、32 次成功计数和 ID `0x0F`。`spi;bmi088` 可共同编译，应用必须为共享总线和片选指定单一所有者。

选择 `bmi088` 时，应用可通过 `rmec_board_bmi088` 使用板载传感器。以 [`bmi088_app.c`](bmi088_app.c) 为装配入口，额外源选择 [`bmi088_example.c`](../../application/bmi088_example/bmi088_example.c)。同一采样任务复用现有 Board C SPI1 和 DM-MC02 SPI2 轮询绑定。该应用拥有采样任务和 SPI 实例，普通诊断与 DMA 台架有各自独立构建入口。观察 `rmec_bmi088_example_output.startup_attempts`、`.status` 和 `.sample.sequence`。样本年龄由 `.timestamp_ms - .sample.completed_ms` 以无符号 32 位计算。

需要查看 Release 应用中的结构体时，用相同配置在独立构建目录追加 `"-DCMAKE_C_FLAGS_RELEASE=-O3 -DNDEBUG -g"`。先逐字节对照两个 HEX，再用带类型的 ELF 观察标准 Release 固件。

[`input_components.c`](input_components.c) 在静态任务中将固定 DBUS 和裁判帧交给公共解析器，再调用 PID 和[麦克纳姆轮逆运动学](../../docs/modules/chassis_example.md)。本例把 PID 输出解释为前进速度，限幅后为 80 mm/s。使用 100 mm 轮半径和 2:1 减速比时，`rmec_starter_input_observation.motor_rpm` 四项均为 15。两板共用同一源文件，结果只写入 RAM。真实 UART 输入、电机转向和带载运行另行验收。

```powershell
cmake --preset f407-rtos-debug -B out/build/f407-input-example `
  "-DRMEC_APPLICATION_SOURCE=robots/starter/input_components.c" `
  "-DRMEC_APPLICATION_COMPONENTS=dbus;referee;algorithms"
cmake --build out/build/f407-input-example
```

## UART 诊断日志

将 `uart_diagnostics.c` 复制到应用目录，选用 `RMEC_APPLICATION_COMPONENTS=uart_console`。包含 [`rmec_uart.h`](../../components/uart/rmec_uart.h) 后可直接向 `rmec_uart_init`、`rmec_uart_write` 和 `rmec_uart_deinit` 传入 `rmec_board_uart_console`。它指向 BSP 的原有实例，不能复制实例或同时选用 `uart_async`。使用任一双板 RTOS Debug 或 Release preset。以 Board C 为例。

任务只需包含 [`rmec_diagnostics.h`](../../middleware/rmec_diagnostics.h) 即可对同一故障槽调用 `rmec_fault_report` 和 `rmec_fault_recover`。由拥有该槽的任务串行调用。首次恢复返回 `true`，保留最后一条故障记录和恢复时间。再次恢复返回 `false`，不会改写时间。只有使用中断事件队列时才需包含 `rmec_isr_diagnostics.h`。

示例每轮最多提交 8 字节。忙时保留未发后缀。每个字节提交前，任务根据调度 tick 检查距上次成功提交的时间。五条消息共用同一个计时起点，每次成功提交才更新，换行时不重置。若间隔达到 10 ms，任务停止发送，保留已接受字节数并报告 `stalled=true`、`done=false`。硬件错误立即停止。这个期限只适用于示例任务，不改变公共 UART 的零等待语义。

```powershell
cmake --preset f407-rtos-release -B out/build/f407-uart-console `
  "-DRMEC_APPLICATION_SOURCE=robots/starter/uart_diagnostics.c" `
  "-DRMEC_APPLICATION_COMPONENTS=uart_console"
cmake --build out/build/f407-uart-console
```

Board C 使用 USART6/PG14 TX，DM-MC02 使用 USART1/PA9 TX。DM-MC02 的同步 UART 后端在该应用运行期间还持有 TIM5。应用任务独占串口，按 115200 8N1 单向发送，不能与同一串口上的异步裁判输入并用。起动时通过公共诊断接口输出一条聚合警告、一条 `recover` 和三条 Daemon 状态记录，只有可接受的字节才从发送缓冲移除；每个任务周期最多提交八字节。

在线侧验收时，用 3.3 V TTL 接收器连接板卡 TX 和 GND。按对应板卡资料核对实际连接器标识，执行器保持隔离。先开始串口采集，再复位，保留原始文本和配对的 HEX SHA-256。预期第一行为诊断六列，级别 `00000002`、来源与代码均为 `00000001`、计数 `00000002`。第二行为 `recover <毫秒> 1`。随后三行格式为 `link <毫秒> <来源> <状态>`，十进制来源为 1，状态按上线、离线、重新上线依次为 1、2、1。后两次转换由示例模拟失联和新样本触发，不能作为真实断线恢复证据。`rmec_diag_link_write` 按从旧到新的索引导出一条事件，不清空日志。遍历期间由同一任务保持日志不变，出口拒收时保留当前索引。`rmec_starter_uart_diag_observation` 记录启动、写入、释放状态和外设接受的字节数。任务在五行均排空且 `deinit_status == RMEC_OK` 时才置 `done`。若末字节未完成，任务在 10 ms 内等待释放。持续 BUSY 时置 `stalled` 并保留所有权，不可交给下一使用者。最后按双板验收流程回退并核对。板内 TX 完成位与接收端记录分别验收。

### 双板接收诊断消息

在接收板的外置 `uart_rx_lifecycle.c` 第一行加入 `#define RMEC_UART_PEER_CAPTURE 1`，仍选 `uart_async`。发送板使用上面的 `uart_diagnostics.c` 和 `uart_console`。两个方向分别构建。互换角色时保持两份应用源码不变，按目标板重新构建并更换两板镜像。默认不定义该宏，短时接收示例保持 50 轮。

按[双板验收流程](../../docs/development/dual-board-validation.md)核对供电、隔离和写前备份。断电时连接 Board C USART6 与 MC02 USART1 的 3.3 V TTL，TX 对 RX、RX 对 TX、共地，不连接电源脚。使用 OpenOCD 从暂停状态做双板试验时，先按以下顺序启动，避免反向试验中观察到的额外前缀。

1. 两板写入和读回核对后，先后对发送端、接收端执行 `reset halt`，分别核对 PC 与 MSP 对应各自镜像的复位入口和初始栈顶。
2. 只对接收端执行 `resume`。确认 `peer_ready` 为真、尚未完成且接收字节和丢失计数为零。若启动前已收到数据，保留该轮记录，重新建立干净的接收窗口。
3. 复核发送端仍停在已核验的入口，执行一次 `resume`。接收窗口开启后不要对暂停中的发送端执行 `reset run`。实测差异见[双板诊断收发记录](../../docs/development/HARDWARE_ACCEPTANCE.md#2027-01-01-双板-uart-诊断收发)。

接收任务每轮约 10 ms，最多等 12000 轮。首批数据到达后最多再收 100 轮，连续 50 轮无新数据时置 `peer_complete`。无数据或持续输入耗尽窗口时，该标志保持假。

完成后检查接收端 `done`、`peer_complete`、各步骤状态、GAP 及两项丢失计数。只有状态全为 `RMEC_OK`、无缺口或丢失、`peer_overflow` 为假，且 `bytes` 与发送端 `bytes_accepted` 相等时，才按实际长度读取 `peer_bytes` 并逐行核对上述五行内容。缓冲区保留前 256 字节，不附加结束符。超长时继续计数，不覆盖前缀。空闲结束仅表示收到一段数据，不能单凭该标志判定内容正确。此示例不验证持续吞吐量或真实裁判协议。
