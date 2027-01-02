# RM-EC 板卡与设备移植

以 [架构审计](../architecture/architecture-audit.md) 核对层级，以 [能力矩阵](../architecture/capability-matrix.md) 确认现有 API、绑定和验证范围。从 [外置应用接口索引](../modules/interface.md#外置应用接口索引) 找到现有消费者，按 [接口约定](../modules/interface.md#接口定义要求) 定义返回值、完成量、所有者和释放语义。

1. 锁定板卡版本、MCU 和原厂工程。按 [项目参考索引](../../reference/README.md) 记录占用的外设实例、引脚 AF、共享时钟、DMA、IRQ、总线电气与启动顺序。
2. 新 MCU 的启动、堆栈、时钟、寄存器和链接脚本放入 `platform/<mcu>/`。板卡端口和资源绑定放入 `bsp/<board>/`。核对静态内存、DMA 可达性和缓存一致性。
3. 从实际设备电气与协议需求选用 `rmec_{gpio,uart,spi,i2c,pwm,adc,can}.h`。MC02 RS485 使用 `rmec_rs485_port.h` 与 `rmec_rs485_rx.h`。板级层注入端口，组件持有设备状态和样本时间。按总线 API 的所有权调用；ISR 只发布必要的数据和事件。
4. 共用 System Core 时间、错误和启动状态。板端选择裸机或静态 FreeRTOS。RTOS 入口完成板级初始化后创建应用任务，任务使用已注入的端口。组件返回错误，由明确的端口所有者决定重试、释放和恢复。
5. 以 `robots/wheeled/` 为装配参照，复用应用源码。先在 Host 测纯协议、超时、回绕、断流和重复初始化。再为目标板构建 Debug 和 Release，查看 ELF、MAP 与 HEX 覆盖的 Flash 范围，确认正常应用入口实际链接使用新端口。
6. 用独立、可恢复的候选验证引脚、真实对端和错误恢复。按 `rmec-flash-readback` 技能记录探针、目标身份、保护、写前备份、候选读回和正常镜像恢复。分别登记 Host、ARM 和实板证据。

从零创建 RTOS 应用时，可复制[双板应用模板](../../robots/starter/README.md)，用 `RMEC_APPLICATION_SOURCE` 指定自己的装配源码和独立构建目录。

设备合同及调用例分布在 [模块目录](../modules/maturity.md)、[CAN](../modules/can_bench.md)、[ADC 与 RS485](../modules/adc_rs485.md)、[BMI088](../modules/bmi088.md)、[达妙电机](../modules/dm_motor.md) 和 [整机装配](../../robots/wheeled/README.md)。
