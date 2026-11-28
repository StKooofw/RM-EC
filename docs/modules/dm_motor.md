# 达妙 CAN 协议适配

组件 `rmec_dm_motor` 实现跃鹿 `HNUYueLuRM/basic_framework` 固定提交 `c1394f37123a36f58a02cf3ddc60db69725bbd35` 的 `modules/motor/DMmotor/dmmotor.c` 和 `dmmotor.h` 所定义的标准 CAN 力矩路径，来源许可随组件提供。

- 配置须显式提供发送和反馈的标准 CAN ID、对称正量程和反馈时限。位置用 rad、速度用 rad/s、力矩用 N·m。测试量程 12.5 / 45 / 18 来自跃鹿示例，实机量程由调用者依据设备资料填写。
- 反馈 DLC 8。位置占字节 1–2，速度和力矩分别占字节 3–5 的高低 12 位，按配置线性反量化。头字节及末尾两字节原样保留，上游未解释头字节的状态编码，温度字段的实机单位待核实。组件依赖 CAN 端口过滤扩展帧和远程帧。
- 力矩命令沿用 16 位位置、12 位速度、12 位 Kp、12 位 Kd、12 位力矩的打包。位置与速度写对称量程的零点码，Kp/Kd 为零。力矩越界和非有限值返回错误。软件实现只提供力矩与 `FC`/`FD` 使能操作。

调用方链接 `rmec_dm_motor`，由同一任务持有静态 `rmec_dm_motor_t`。启动时调用 `rmec_dm_init`，初始软件使能为关。接收回调交给任务调用 `rmec_dm_receive`，每轮调用 `rmec_dm_poll`，即使没有收到帧。收到新鲜反馈后由操作者显式调用 `rmec_dm_enable`，返回成功才调用 `rmec_dm_torque`。超时会撤销软件使能并由 `poll` 重试禁用帧。反馈恢复后须再次显式使能。重新配置前先关闭当前实例，等待禁用操作成功后再初始化。

发送成功表示 CAN 端口接受了帧。共享总线的既有队列由调用方管理，设备实际禁用、停转、反馈启动条件及特定型号兼容性待实机验证。默认固件仅编译独立库，调用方自行选择链接。原 DJI 公开接口继续适用。

## 双板只收台架

依赖按项目 README 准备。以下数值用于复现软件夹具，上板观察前按设备资料填写实际 ID、量程和超时。Board C 使用 `f407-dm-listen-debug`，DM-MC02 使用 `dmmc02-dm-listen-debug`，参数相同。

```powershell
$preset = 'dmmc02-dm-listen-debug'
cmake --preset $preset '-DRMEC_DM_COMMAND_ID=0x31' '-DRMEC_DM_FEEDBACK_ID=0x19' '-DRMEC_DM_POSITION_MAX=12.5' '-DRMEC_DM_VELOCITY_MAX=45' '-DRMEC_DM_TORQUE_MAX=18' '-DRMEC_DM_TIMEOUT_MS=20'
cmake --build --preset $preset
```

两板在 CAN1 / FDCAN1 上选择标准数据帧的精确反馈 ID。台架启用控制器静默模式，仅配置接收管脚，公开端口只绑定 `start_listen` 和 `receive`。外部总线的 ACK 由其他活动节点提供。用调试器观察 `rmec_dm_listen_output` 中的启动状态、接收和拒绝计数、总线错误及 `motor.feedback`。`motor.online` 表示样本仍在时限内。`motor.feedback.time_ms` 取前一轮确认 FIFO 为空之前的任务时刻，作为硬件入队时刻的保守下界。首次采集、已检测的接收故障或超过配置时限后，先丢弃积压直至确认空队列。持续无法读空时保持离线。细节见 [CAN 接收时效](can_bench.md#can-rx-freshness)。
