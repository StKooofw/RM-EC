# RM-EC 全项目架构审计

审计日期为 2026-11-28。基线为 `main` 的 `31da83748c49fa4c6b9d5dd4aac3f0ee9e6c6274` 加当前工作树。Git 历史只有两笔提交。双板及组件等后续实现主要存在于工作树。逐文件基线快照、SHA-256、Git 状态、历史报告清单和本轮日志位于 `out/architecture-audit-20261128-203805/`。

| 区域 | 当前职责与证据 |
|---|---|
| `platform/` | F407/H723 启动与时钟、芯片后端、FreeRTOS 适配、向量表和内存脚本。G431 仅有说明。`robot_serial.c` 复用两个 MCU 的字节和时标队列 |
| `bsp/` | 两板实例、引脚、总线所有权与外部设备适配。Board C 使用 CAN1、SPI1、I2C3。MC02 使用 FDCAN1 经典模式、SPI2、I2C1/2，另有 USART2/DE |
| `components/` | `system` 提供生命周期、时间、板卡身份、错误。GPIO/UART/SPI/I2C/PWM/ADC/CAN 为端口。Motor、DJI、达妙、BMI088/IMU、IST8310、VL53L0X 为设备。DBUS、Referee 解析字节流。`algorithms` 提供 PID、滤波、CRC |
| `middleware/` | 静态 Message Center、Daemon、Logger、Motor Service、任务登记、ISR/任务诊断、FreeRTOS 通知适配。Motor Service 当前依赖 DJI |
| `application/` 与 `robots/` | BMI088 示例、CAN 台架和达妙监听、轮式控制与自定义 Motor 示例。轮式配置和板级端口注入在 `robots/wheeled/` |
| `cmake/`、`tools/`、`.vscode/`、`.github/` | CMake/Ninja presets、SDK 固定、OpenOCD/GDB、源码包、配置生成、增量构建检查和 CI。源码包依赖显式清单 |
| `tests/unit/`、`tests/hardware/` | Host 88 项基线覆盖纯逻辑与多组 HAL 替身。硬件候选各自启用，见能力矩阵 |
| `docs/`、`reference/`、`.agents/` | 正式架构、硬件依据、移植和调试约定。两个参考快照用于板级事实 |
| `out/` | 历史阶段报告、构建产物、硬件原始读回、源码交付包、复建日志和依赖。构建与板端结论按镜像与测试边界引用 |

## 跃鹿参考与取舍

实际读取 `HNUYueLuRM/basic_framework` 固定提交 `c1394f37123a36f58a02cf3ddc60db69725bbd35` 的树和源码。`README.md` 的架构、执行顺序和数据流章节描述 BSP、实例模块与应用。`application/robot.c` 先初始化 BSP，再组合各应用。`application/robot_task.h` 分配控制、离线守护、姿态等任务。`bsp/can/bsp_can.c` 在 `CANRegister` 注册时分配实例、配置过滤并按 ID 回调，`modules/can_comm/can_comm.c` 在其上实现通信和失联监测。`modules/message_center/message_center.c` 按话题登记发布和订阅，`modules/daemon/daemon.c` 提供离线回调，`modules/motor/DJImotor/dji_motor.c` 复用 CAN 实例与离线守护。

对照同一远端实际取得的 HEAD `27b903b615b3bf8bbb7b3f404baf0b36ed6d3080`。README、装配、任务和守护入口的四份文件与固定提交相同，CAN BSP、CAN 通信、消息中心和 DJI 电机实现有差异。文件对象对照见 `yuelu-comparison.txt`，取舍仍以项目固定参考为准。

RM-EC 采用实例配置、板级绑定、通信分发、失联监督和显式整机装配。延续 RM-EC 的静态资源、单任务总线所有权、保守时标和显式输出授权。设备协议取用已有许可及固定样本，板级资源继续回到两份原厂快照。 [跃鹿固定源码树](https://github.com/HNUYueLuRM/basic_framework/tree/c1394f37123a36f58a02cf3ddc60db69725bbd35) · [板卡来源](../../reference/README.md)

## 历史路线判断

早期以 MC02 外设和 Flash 异常为主。Phase 11–14 引入 Board C、双板 FreeRTOS 和传感器组件。后续 `team-delivery`、`core-can-input`、`can-freshness` 和 `a-layer-acceptance` 已把设备、服务、控制和双板装配串起来。当前主要偏差是正式应用借用台架入口、通用通信端口覆盖不对称，以及历史板端证据和当前交付版本间存在差距。

`application/can_bench/can_bench.c` 仍有依赖 `RMEC_WHEELED_ROBOT` 的历史串口分支，`robots/wheeled/robot_serial.h` 仍保存同名旧接口。正常构建都未选择这条分支，后续维护可按调用方清单清理。

[能力矩阵](capability-matrix.md) · [架构差距](architecture-gap-analysis.md) · [路线图](roadmap.md) · [执行日志](execution-log.md)
