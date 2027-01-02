# ADC、TIM 与 RS485 交付

Board C 固定参考 `59d12b1adcd321dbf1f9e9166aef5eb95ab657bf` 的 `7.ADC_24V_power/Src/adc.c` 与 `bsp/boards/bsp_adc.c` 给出 PF10／ADC3_IN8 电源分压采样，以及 ADC1 内部温度和 VREFINT 通道。公共 `rmec_adc_port_t` 按索引返回原始计数。Board C 索引 0、1、2 对应分压、温度传感器和内部参考。Board C 采用 12 位及长采样窗口。 Board C 转换超时会停止本次实例并清除标志，保留共享配置和另一转换器；下次读取先重新使能该实例，沿用启动稳定等待，再发出新的软件触发。用指定参考电压调用 `rmec_adc_pin_mv` 可换算 ADC 输入等效电压。实板以假设 VREF+ = 3300 mV 换算，32 轮末帧三通道状态均为 OK，计数 2892、934、1478，对应 2331、753、1191 mV。分压前电压及摄氏温度缺少独立计量和校准，本轮保留原始值与等效电压。

DM-MC02 固定参考 `0ad8a919495c6da38f36b9352ca1118e490ef4c2` 的 `CtrBoard-H7_ADC` 确认 ADC1_IN4／PC4 与 ADC1_IN19／PA5。候选依此顺序提供 12 位原始计数。 转换超时后限次等待 ADC1 停止，确认后返回 `TIMEOUT`。未能确认则返回 `HARDWARE`，停转换仍在进行时后续读取返回 `BUSY`，保持原通道配置。停止完成后，下一次读取可开始新转换。实际输入网名、分压和参考精度尚未取得充分证据，接口以通道命名。2026-12-13，`de08c07` 单 ADC 候选实板首次启动成功。完成 32 轮后末帧两路状态为 OK，原始计数为 1312 和 942。外部电压响应及启动故障恢复尚待验。 [现场记录](../development/HARDWARE_ACCEPTANCE.md#2026-12-13-dm-mc02-adc1-双通道转换)

同快照 `CtrBoard-H7_RS485/Core/Src/usart.c` 确认 USART2 的 PD4 DE、PD5 TX、PD6 RX 均为 AF7，DE 高有效。独立 `dmmc02_rs485` 采用 115200 8N1 字节接口，候选默认接收并保持 DE 低。调用者显式选择发送。V1 在启动时等待接收应答，启用发送时同时等待发送应答。事务超时、USART2 失钟或接收应答丢失会停止并释放 V1 端口，排障后须重新启动。异步接口在检测到接收器失效后锁定 FAULTED，先取回可能存在的发送结果，再调用 recover_quiesce、deinit 并重新初始化。协议、对端、终端与实际线速待现场验证。USART3 参考另占 PB14 DE、PD8 TX、PD9 RX，本阶段交付 USART2。

P4 发送模式在连接 PD4 前、发送轮询和接收取字节前检查硬件自动 DE 及高有效极性。若运行中极性反转，V1 停止端口，异步路径隔离并报告故障，不以本次 TC 更新已确认前缀。寄存器检查无法证明物理总线已释放，仍需现场波形。自有异步后端的 `receive` 回调增加第二个参数 `bool tx_enabled`，取自启动配置。应用层 API 不变。

TIM 所有权继续沿用现有入口。Board C TIM7 为 RTOS HAL Tick，SysTick 为调度时基。H723 TIM23 为 RTOS HAL Tick，TIM5 属于 UART V1，TIM12 CH2 属于蜂鸣器 PWM。P11 TIM2 CH1 的先前波形证据限于对应独立诊断。定时调用复用 System Core 时间与延时接口。 [计时器审计](../architecture/timer-resource-audit.md)

```powershell
cmake --preset f407-release -B out/adc-c -DRMEC_ADC_BENCH=ON
cmake --build out/adc-c
cmake --preset dmmc02-debug -B out/peripherals-h -DRMEC_ADC_BENCH=ON -DRMEC_RS485_BENCH=ON
cmake --build out/peripherals-h
```

候选执行 `dmmc02_rs485.start(false)`，启动后持续轮询，按键保持 20 ms 采样节拍。观测 `rmec_rs485_start_status`、`rmec_rs485_rx_bytes`、`rmec_rs485_rx_gaps`、`rmec_rs485_last_rx_byte` 和 `rmec_rs485_last_rx_error`。计数按 `uint32_t` 回绕。ADC 观察变量为 `rmec_adc_observation`。既有 ADC 实板记录归档于 `out/peripheral-closeout/`。

`components/rs485/rmec_rs485_port.h` 定义无 STM32 依赖的静态端口。应用依赖 `rmec_rs485_port_t`，由 BSP 提供实例。`start(false)` 可接收，`start(true)` 显式开启方向控制及发送。USART2 后端每次发送支持 1–256 字节并等待 TX 完成，发送超时关闭端口。恢复由同一所有者调用 `start`。`stop` 将 DE 拉低并关闭 USART2。

协议解析器通过 `middleware/rmec_rs485_rx.h` 注册 `on_byte` 和 `on_gap` 回调，由端口所有者调用 `rmec_rs485_rx_poll`。回调在该所有者上下文同步运行，`on_gap` 应清除半帧。`budget` 限制每次处理字节数，收到 BUSY 表示当前读空。任何其他接收错误调用 `on_gap` 后返回。具体帧格式、帧时限、地址、CRC 和重试由设备协议确定。Board C 无该板载端口。当前接收候选已有 Host 替身回归和 ARM Debug/Release 构建，物理收发与设备协议待对端。

### RS485 工装

V1 和异步回显工装以软件读取字节的毫秒时标计算间隔。相邻字节间隔达到 10 ms 时丢弃未完成的请求，当前字节可作为新帧起点。静默过期不增加硬件断流计数。

在独立构建目录同时设置 `RMEC_RS485_BENCH=ON` 和 `RMEC_RS485_ECHO_BENCH=ON`。连接已确认的隔离 RS485 对端并用 115200 8N1 顺序发 `A5 5A 52 <序号>`，每次等待 `A5 5A 72 <同一序号>`。按对端实际能力和接线选定终端与偏置。记录两侧序号和应答时刻，同时用示波器确认 PD4 在 TX 期间为高，线端发送完成后回到低，接着可接收下一帧。观察 `rmec_rs485_echo_sent`、`rmec_rs485_echo_tx_status` 与接收断流计数。此四字节格式用于通信工装，实际设备的协议验收随其型号和协议定义执行。
