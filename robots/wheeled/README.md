# 双板轮式机器人交付

使用 README 的固定依赖步骤，再执行 `cmake --preset f407-robot-debug` 或 `cmake --preset dmmc02-robot-debug`，以及对应的 `cmake --build --preset`。VS Code 提供两板 Build 与 Attach 入口。默认 CAN 静默监听。独立台架的主动构建另设 `RMEC_CAN_BENCH_ACTIVE=ON`，下载按板卡调试文档的备份、地址范围、Verify、读回及恢复流程执行。

正式应用另有 `f407-robot-release` 和 `dmmc02-robot-release`。产物分别为 `rmec_board_c_rtos_robot.elf` 和 `rmec_dmmc02_rtos_robot.elf`，对应目录同时生成 MAP 和 HEX。固件入口通过应用回调调用 `rmec_wheeled_robot_create_task`。在调度器启动前，`assembly.c` 的唯一启动调用方从 BSP 的 `rmec_board_uart_inputs` 取得时基、两路 UART 和默认配置。`assembly_board_c.c` 或 `assembly_dmmc02.c` 提供 `rmec_wheeled_configure_board`，填入 CAN 绑定。MC02 的高速选项只修改本应用的裁判配置副本。整机参数、输出模式和装配结果一并交给 `rmec_robot_create_task`。

控制任务在调度器运行后独占 CAN 实例。`rmec_robot_can_status` 报告控制器启动或恢复结果，`rmec_robot_can_generation` 记录成功启动的代次，`rmec_robot_can_last_fault` 保留最近观测到的实例故障。初次启动超时且已确认隔离时按 100 ms 退避重试。资源占用、其他硬件初始化错误及配置错误保持停用。CAN 和反馈监督就绪后启动 UART 输入。

运行期控制器故障撤销使能并清除反馈的有效边界。任务按至少 100 ms 间隔尝试恢复。成功隔离后取走旧发送终态，再释放并用同一实例重新认领和启动。FIFO 溢出按接收重同步处理。主动模式下，每个配置的发送组须取得该代次安全帧的控制器终态和总线 ACK。恢复输出还需可信空 FIFO 边界后的新反馈、有效输入和新的显式使能。实板状态为 **HARDWARE VERIFICATION PENDING**。

| 用途 | Board C | DM-MC02 |
|---|---|---|
| DBUS | USART3 PC11 AF7，100000 8E1 | UART5 PD2 AF8，100000 8E2 |
| 裁判接收 | USART6 PG9 AF8，115200 8N1 | USART1 PA10 AF7，115200 8N1，示例绑定，需确认外部裁判串口连接 |

DM-MC02 的裁判对端使用 921600 时，执行 `cmake --preset dmmc02-robot-referee-921600-debug` 和 `cmake --build --preset dmmc02-robot-referee-921600-debug`。该 preset 选用 USART1 / PA10 / AF7、921600 8N1，DBUS 继续使用 UART5 / PD2 / AF8、100000 8E2。官方 DM-MC02 快照 `0ad8a919495c6da38f36b9352ca1118e490ef4c2` 的 `例程/CtrBoard-H7_ALL/Core/Src/usart.c:89`、`:304`、`:316` 给出 USART1 波特率、PCLK2 时钟源和接收引脚。跃鹿 `basic_framework_MC02` 的 `14ea0f490ba984015f775c39da75887b6cfe446c` 在 `Core/Src/usart.c:234` 设置 921600，并在 `application/chassis/chassis.c:106` 将 `huart1` 交给裁判模块。921600 实际接收与持续吞吐待实板验证。

DBUS 使用末字节接收时标，裁判使用 CRC 尾字节接收时标，两者都来自 ISR 的 HAL 毫秒时钟。裁判接收错误或队列溢出会清空积压并报告断流，控制任务丢弃半帧并将两种裁判状态置离线。可观察 `rmec_referee_rx_dropped`、`rmec_referee_rx_high_water`、`rmec_referee_rx_gaps`、`rmec_robot_input_stats` 和 `rmec_robot_tasks`。目前软件台架允许每轮最多取 384 字节，实际持续吞吐、调度抖动与 ISR 对时标的影响仍需量测。

DBUS 使用 UART IDLE 对齐 18 字节原始帧，坏帧和 UART 错误会丢弃。同一轮收到有效的遥控撤销帧时，底盘当轮撤销使能。后续使能帧可以更新遥控数据，恢复输出仍需新的显式使能。之前的附加 CRC 邮箱继续用于 `*-chassis-debug`。Board C 参考配置采用 `UART_WORDLENGTH_8B` 加偶校验，示例选择 9 位寄存器字长以容纳八位数据和校验，实物帧格式须复核。裁判解析支持跃鹿固定参考的 13 字节 0x0201 与 16 字节 0x0202，并验证头 CRC8 与整帧 CRC16。任一数据超过 500 ms、裁判关闭输出或有效功率上限为零，底盘撤销使能。有效时按实测功率与缓冲能量同比衰减电流命令。该算法的实际功率约束与响应待台架标定。

DJI 反馈字段提取适配自 HNUYueLuRM/basic_framework `c1394f37123a36f58a02cf3ddc60db69725bbd35`，MIT 许可见组件目录。GM6020 提供旧版电压组帧和反馈解码接口。GM6020 的独立发送台架及型号协议实测待完成。传感器继续使用已有 BMI088、IST8310 和外接 VL53L0X 路径。实际底盘尺寸、轴向、接线、裁判协议版本、掉线与限功率效果待现场核验。

`*-robot-debug` 使用 Message Center 发布遥控命令，Daemon 监督遥控、两种裁判帧和四路电机，Logger 记录状态转换，Motor Service 分发反馈并组帧。调试符号 `robot` 保存状态与事件，`rmec_robot_arm` 默认为零。超时后重新获得输入仍需重新使能。功率比例缩小 PID 电流上限，其实物响应待标定。示例采用 X 型麦克纳姆、50 mm 轮半径、180 mm 半轴距、160 mm 半轮距和 19:1 假设，真实几何和电机方向需据实配置。

## 装配选项

正式 preset 使用 `robots/wheeled/assembly.c` 的台架配置。轮序为左前、右前、左后、右后。用独立构建目录配置 `-DRMEC_ROBOT_FIXTURE=ON` 可启用第二套合成验收夹具。夹具使用 ID `7, 2, 5, 4`、方向 `− + + −`、80 mm 半径、210 mm 半轴距、190 mm 半轮距和 12:1 减速比。实际接线与实物尺寸应从装配记录取得。跨组装配在上个票据终态取回后轮转 `0x200` 和 `0x1FF`，每组发送确认时限为 20 ms。按任务收取终态的时间判断，达到时限的迟到结果不能刷新许可。恢复期间每组安全帧须在提交后 20 ms 内确认，解除故障时各组确认年龄也须小于 20 ms。过期组须重新确认，恢复后仍需显式使能。默认镜像静默监听。
