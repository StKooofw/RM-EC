# 达妙 CAN 协议适配

组件 `rmec_dm_motor` 实现跃鹿 `HNUYueLuRM/basic_framework` 固定提交 `c1394f37123a36f58a02cf3ddc60db69725bbd35` 的 `modules/motor/DMmotor/dmmotor.c` 和 `dmmotor.h` 所定义的标准 CAN 力矩路径，来源许可随组件提供。

- 配置须显式提供发送和反馈的标准 CAN ID、对称正量程和反馈时限。位置用 rad、速度用 rad/s、力矩用 N·m。测试量程 12.5 / 45 / 18 来自跃鹿示例，实机量程由调用者依据设备资料填写。
- 反馈 DLC 8。位置占字节 1–2，速度和力矩分别占字节 3–5 的高低 12 位，按配置线性反量化。头字节及末尾两字节原样保留，上游未解释头字节的状态编码，温度字段的实机单位待核实。组件依赖 CAN 端口过滤扩展帧和远程帧。
- 力矩命令沿用 16 位位置、12 位速度、12 位 Kp、12 位 Kd、12 位力矩的打包。位置与速度写对称量程的零点码，Kp/Kd 为零。力矩越界和非有限值返回错误。软件实现只提供力矩与 `FC`/`FD` 使能操作。

调用方链接 `rmec_dm_motor`，由同一任务持有静态 `rmec_dm_motor_t`。启动时调用 `rmec_dm_init`，初始软件使能为关。接收回调交给任务调用 `rmec_dm_receive`，每轮调用 `rmec_dm_poll`，即使没有收到帧。收到新鲜反馈后由操作者显式调用 `rmec_dm_enable`，返回成功才调用 `rmec_dm_torque`。超时会撤销软件使能并由 `poll` 重试禁用帧。反馈恢复后须再次显式使能。重新配置前先关闭当前实例，等待禁用操作成功后再初始化。

`RMEC_DM_LISTEN` 只收消费者另串接通用 `rmec_motor_supervision`。该实例由监听任务独占，使用固定 owner/device key；驱动在暂存 `rmec_dm_motor_t` 中解码真实协议帧，只有监督服务接受基于 CAN FIFO 空边界的样本后才提交反馈。普通 FIFO 空且时间仍新鲜时不触发离线；采样超时或接收硬件错误时记入对应监督原因，建立恢复屏障，恢复时须先确认 FIFO 为空，再接收严格晚于屏障的新帧。该路径不使能、不发送力矩或模式帧。Host 验证覆盖初始启动失败、首个有效样本、超时、硬件接收错误、积压丢弃、恢复屏障和禁用状态。

发送成功表示 CAN 端口接受了帧。共享总线的既有队列由调用方管理，设备实际禁用、停转、反馈启动条件及特定型号兼容性待实机验证。默认固件仅编译独立库，调用方自行选择链接。原 DJI 公开接口继续适用。

## 双板只收台架

依赖按项目 README 准备。命名 preset 自带软件夹具参数 `command_id=49`、`feedback_id=25`、量程 `12.5 / 45 / 18`、超时 `20 ms`，这些值与文档中的 Host 向量一致，仅用于复建与 Host/ARM 回归。Board C 使用 `f407-dm-listen-debug`，DM-MC02 使用 `dmmc02-dm-listen-debug`。实际板端观察不得沿用夹具参数。使用真实设备参数前，按设备资料更新 `CMakePresets.json`、对应 System Core 候选矩阵及生成表，再验证解析后的 profile。

```powershell
cmake --preset dmmc02-dm-listen-debug
cmake --build --preset dmmc02-dm-listen-debug
```

两板在 CAN1 / FDCAN1 上选择标准数据帧的精确反馈 ID。台架启用控制器静默模式，仅配置接收管脚，公开端口只绑定 `start_listen` 和 `receive`。外部总线的 ACK 由其他活动节点提供。用调试器观察 `rmec_dm_listen_output` 中的启动状态、`supervision_status`、`supervision_state`、接收和拒绝计数、总线错误及 `motor.feedback`。Motor Supervision 是当前 DM 接收消费者的通用时效判定来源，只有监督接受可信 FIFO 批次时间戳后才提交暂存反馈到 `motor`。`motor.online` 与监督快照须同时为在线状态。`motor.feedback.time_ms` 取前一轮确认 FIFO 为空之前的任务时刻，作为硬件入队时刻的保守下界。首次采集、已检测的接收故障或超过配置时限后，先丢弃积压直至确认空队列。传输恢复后仍须接收严格晚于恢复屏障的新反馈。细节见 [CAN 接收时效](can_bench.md#can-rx-freshness)。

双板现场包 `RM-EC-dm-listen-aa99996.zip` 固定组合源码 `aa9999676ee77444315017016161339855e608a8`。包内包含两板 Debug 和 Release 的 ELF、MAP、HEX，两份与标准 Release 载荷一致的调试 ELF，以及逐镜像的扇区范围和 `FIELD.md`。归档 SHA-256 为 `44b5e4eeec76d5321beac96b706c22ad87f9144b2286df27897195e523062234`，证据批次名为 `dm-listen-aa99996`。

六套 ARM 构建和达妙、DJI 及通用监督的九项 Host 专项均通过。四份标准固件的反汇编记录了监听任务调用协议解析与通用监督的路径。双板实际对端、失联、溢出和恢复仍为 **HARDWARE VERIFICATION PENDING**。Issue #18 已关闭，MC02 新候选按正常 Horco Flash 操作流程核对供电、隔离、写入范围和恢复材料。 [组合候选 CI](https://github.com/StKooofw/RM-EC/actions/runs/47288526052)
