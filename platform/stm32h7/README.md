# STM32H7 Platform

DMMC02 是首个计划接入的 H7 目标。`firmware/CMakeLists.txt` 将承载按实际 MCU 构建的固件入口。启动、时钟、链接布局、MPU 和 Cache 策略在此平台定义。见 [DMMC02 资料和核验清单](../../docs/hardware/dmmc02.md)。

Phase 12.0 增加 H723 I2C1 后端。采用 64 MHz D2PCLK1、标准模式时序和轮询，调用约束与既有裸机 SysTick、RTOS TIM23 HAL Tick 兼容。初始化和释放范围为 I2C1 及其绑定引脚。 [后端审查（归档索引）](../../docs/development/evidence-index.md#evidence-29)
