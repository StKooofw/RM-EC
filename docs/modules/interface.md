# 模块接口约定

## 外置应用接口索引

从[可复制的应用模板](../../robots/starter/README.md)开始。用板卡 preset 选择 BSP，用 `RMEC_APPLICATION_SOURCE` 指定唯一装配入口，其他任务文件放入 `RMEC_APPLICATION_EXTRA_SOURCES`。下表中的可选组件名取自[根构建配置](../../CMakeLists.txt)。设备实例由 BSP 提供，应用决定使用哪些设备、由哪个任务持有、故障时怎样停止。

| 目标 | 入口或组件选择 | 最小消费者与边界 |
|---|---|---|
| 启动、创建任务 | [System Core](../../components/system/rmec_system.h)、[任务创建与计量](../../robots/framework/rmec_application_tasks.h) | [application.c](../../robots/starter/application.c) 定义 `rmec_application`。调度器启动前创建任务，静态存储按任务独占，创建失败向上传递。 |
| 状态和安全 | [应用运行时](../../robots/framework/rmec_application_runtime.h)、[故障诊断](../../middleware/rmec_diagnostics.h) | [sensor_guard.c](../../robots/starter/sensor_guard.c) 注入输出失能与恢复条件。恢复到 READY 后仍需显式启动。首次就绪前失败必须重新启动应用。 |
| 消息、事件与超时 | [Topic、事件记录与 Daemon](../../middleware/rmec_common_services.h)、[跨任务 Topic](../../middleware/rmec_topic_rtos.h)、[消息中心](../../middleware/message_center/rmec_message_center.h) | [topic_daemon.c](../../robots/starter/topic_daemon.c) 演示跨任务发布、订阅和过期。每个订阅者保有独立游标。 |
| 板载输入与指示 | [gpio](../../components/gpio/rmec_gpio.h)、[adc](../../components/adc/rmec_adc.h)、[pwm](../../components/pwm/rmec_pwm.h) | [gpio_key.c](../../robots/starter/gpio_key.c) 取原始电平。[sensor_guard.c](../../robots/starter/sensor_guard.c) 选择 `adc;pwm`。指示通道与原蓝灯或蜂鸣器共用资源。 |
| 同步总线与传感器 | [i2c](../../components/i2c/rmec_i2c.h)、[spi](../../components/spi/rmec_spi.h)、[bmi088](../../components/bmi088/rmec_bmi088_port.h) | 把 [I2C 入口](../../robots/starter/i2c_lifecycle_app.c) 作为主源，另把[启停任务](../../robots/starter/i2c_lifecycle.c) 放入 `RMEC_APPLICATION_EXTRA_SOURCES`。[陀螺 ID](../../robots/starter/spi_gyro_id.c) 在取得总线后准备片选。与 BMI088 驱动共用同一 SPI。 |
| 选择具体 I2C 设备 | [ist8310](../../components/ist8310/rmec_ist8310.h)、[vl53l0x](../../components/vl53l0x/rmec_vl53l0x.h) | [i2c_device_id.c](../../robots/starter/i2c_device_id.c) 按实际器件选择总线和复位。MC02 示例使用外接 I2C2，默认 I2C1 不替代该接线。 |
| 串口和半双工 | [uart_console](../../components/uart/rmec_uart.h)、[uart_async](../../components/uart/rmec_uart_inputs.h)、[rs485](../../components/rs485/rmec_rs485_async.h) | [轮询发送](../../robots/starter/uart_diagnostics.c)和[异步接收](../../robots/starter/uart_rx_lifecycle.c)分开构建。[P4 接收](../../robots/starter/rs485_rx_lifecycle.c)只适用 [MC02](../../bsp/dmmc02/rmec_rs485.h)。 |
| 解析输入 | [dbus](../../components/dbus/rmec_dbus.h)、[referee](../../components/referee/rmec_referee.h) | [input_components.c](../../robots/starter/input_components.c) 选择 `dbus;referee;algorithms` 验证协议与算法。接入真实串口还需配置对应端口并处理断流。 |
| CAN、设备与反馈监督 | [can](../../components/can/rmec_can_instance.h)、[motor](../../components/motor/rmec_motor.h)、[dji_motor](../../components/dji_motor/rmec_dji_motor.h)、[dm_motor](../../components/dm_motor/rmec_dm_motor.h)、[motor_supervision](../../middleware/rmec_motor_supervision.h) | [CAN 电机内环回](../../robots/starter/can_motor_loopback.c)选择 `can;motor;dji_motor`。[反馈监督](../../robots/starter/motor_supervision.c)演示反馈到期、拒绝旧反馈和新反馈恢复在线。两者均不能替代外部设备验收。 |
| 通用计算 | `algorithms` 提供 [PID](../../components/algorithms/rmec_pid.h)、[滤波](../../components/algorithms/rmec_filter.h)、[运动学](../../components/algorithms/rmec_mecanum.h)和[功率限制](../../components/algorithms/rmec_power_limit.h) | [底盘示例](chassis_example.md)说明参数、控制周期和输出归属。具体设备分配留在应用。 |

## 接口定义要求

模块在对外头文件或同目录文档中记录以下信息。

1. **用途和依赖**。列出输入、输出、单位、范围、典型更新周期，以及调用端需要提供的能力。
2. **生命周期**。说明初始化顺序、实例和缓冲区的所有者、回调上下文的有效期，以及重置和停止行为。
3. **返回状态**。说明成功、可恢复错误和不可用状态。描述错误发生后实例和输出的状态。
4. **执行上下文**。说明调用者是主循环、任务还是 ISR，是否阻塞，是否可重入，有哪些共享资源约束。
5. **验证**。列出主机用例。涉及板端外设或时间行为时，补充实板验收条件。

由组件定义自身需要的硬件接口契约。当同一模块需要适配硬件或由主机测试替换该依赖时，通过实例注入对应操作和上下文。纯算法模块直接使用 C 类型。
