# 开发板 C BSP

接入后负责开发板 C 的外设实例、连接器映射、初始化顺序及板级接口实现。引脚、外设与初始化参数以 [板卡资料清单](../../docs/hardware/board_c.md) 核实的资料为准。

Phase 14 可用独立 `RMEC_BOARD_C_RTOS` 构建。TIM7 提供 HAL Tick，SysTick 提供 FreeRTOS Tick。打开 `RMEC_BOARD_C_SENSOR_DIAGNOSTIC` 后，静态测试任务绑定板载 BMI088 SPI1、IST8310 I2C3、PA0 用户键和 PG14 诊断发送。普通裸机镜像仍用 `f407-debug`／`f407-release` 默认选项。

```powershell
cmake --preset f407-debug -B out/build/f407-rtos-debug -DRMEC_BOARD_C_RTOS=ON
cmake --build out/build/f407-rtos-debug
cmake --preset f407-release -B out/build/f407-sensors-release -DRMEC_BOARD_C_RTOS=ON -DRMEC_BOARD_C_SENSOR_DIAGNOSTIC=ON
cmake --build out/build/f407-sensors-release
```

[Phase 14 BSP 资源与验收（归档索引）](../../docs/development/evidence-index.md#evidence-1)
