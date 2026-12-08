# RoboMaster 开发板 C · STM32F407

当前裸机 Debug/Release 已集成，Phase 11.3 实测普通启动和 I2C3 IST8310。UART 诊断使用三针接口，板壳丝印 UART1，对应 MCU USART6 TX PG14 AF8。板卡资料以具体硬件版本为准。 [实板报告（归档索引）](../development/evidence-index.md#evidence-18)

Board C 默认使用 Horco。ST-LINK 作为备用，使用时记录原因。 [探针配置](../../tools/debug/README.md)

- [ ] 板卡型号、PCB 版本与完整 MCU 料号，确认实际 Flash、RAM 和封装。
- [ ] 官方手册、接口图或原理图，以及与板卡版本对应的原厂工程或 `.ioc`。
- [ ] 时钟源、晶振、时钟树和启动设置。
- [ ] 引脚复用、外设及板级连接。涉及 CAN 时，确认收发器连接、外设实例和总线配置。
- [ ] 对应的 STM32CubeF4、CMSIS、HAL、启动文件、向量表及 linker script。
- [ ] SWD 接口、复位接线、SVD 和 OpenOCD 目标配置的核对记录。引入 FreeRTOS 时补充端口和中断优先级设置。

导入入口为 `platform/stm32f407/firmware/CMakeLists.txt`，板级资源适配放入 `bsp/board_c/`。启动、链接、SWD 和实板验收记录见 [硬件验证记录](../../tests/hardware/README.md)。
