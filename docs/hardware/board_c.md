# RoboMaster 开发板 C · STM32F407

当前状态为平台入口已建立，真实工程待导入。板卡资料以具体硬件版本为准。

- [ ] 板卡型号、PCB 版本与完整 MCU 料号，确认实际 Flash、RAM 和封装。
- [ ] 官方手册、接口图或原理图，以及与板卡版本对应的原厂工程或 `.ioc`。
- [ ] 时钟源、晶振、时钟树和启动设置。
- [ ] 引脚复用、外设及板级连接。涉及 CAN 时，确认收发器连接、外设实例和总线配置。
- [ ] 对应的 STM32CubeF4、CMSIS、HAL、启动文件、向量表及 linker script。
- [ ] SWD 接口、复位接线、SVD 和 OpenOCD 目标配置的核对记录。引入 FreeRTOS 时补充端口和中断优先级设置。

导入入口为 `platform/stm32f407/firmware/CMakeLists.txt`，板级资源适配放入 `bsp/board_c/`。启动、链接、SWD 和实板验收记录见 [硬件验证记录](../../tests/hardware/README.md)。
