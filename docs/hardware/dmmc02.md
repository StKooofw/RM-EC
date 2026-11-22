# 达妙 DMMC02 · STM32H7

当前状态为 STM32H7 平台入口已建立，待确认板卡版本和完整 MCU 料号。以达妙提供的板卡资料、原厂工程和对应 MCU 的 ST 技术资料作为参数依据。

## 待确认资料

- [ ] 板卡版本、MCU 完整料号、封装、核配置、Flash 和 RAM 容量。
- [ ] 原理图或接口手册，包含供电和时钟源、引脚复用、收发器及 SWD/复位接线。
- [ ] 匹配的原厂工程、`.ioc`、STM32CubeH7 版本、CMSIS、HAL、启动文件和中断向量表。
- [ ] 对应芯片的参考手册、勘误、SVD、原厂 linker script 及必要的 bootloader/应用区边界。
- [ ] 原厂 FreeRTOS 配置、CPU/中断优先级假设，以及外设使用的 DMA 控制器与内存限制。

## 导入时核验

1. **时钟与启动**。核对电源和电压档、时钟树、各外设 kernel clock、供电和复位流程。按料号确定编译选项、HAL 宏、启动文件、向量表及链接布局。
2. **内存与 DMA**。建立 CPU、DMA 控制器和内存区域的可达性表。确认 DMA 要使用的缓冲区、段、对齐和边界与 linker script、链接 map 和运行时地址一致。
3. **MPU 和 D-Cache 一致性**。按 DMA 缓冲区选择 MPU 非缓存区，或在 CPU 与 DMA 交接时使用适当的 Cache 维护。对缓存区明确 TX 清理和 RX 无效化的时机、缓冲区独占的缓存行以及 CPU/DMA 的所有权，避免共享行上的相邻数据被误处理。用对应芯片资料核对缓存行大小和 DMA 可访问范围，并在开启 D-Cache 的条件下实测。
4. **IRQ 与 FreeRTOS**。核对 NVIC 优先级位数、优先级分组和 RTOS 端口。记录哪个 ISR 使用 `FromISR`，核对其优先级符合 `FreeRTOSConfig.h` 的系统调用阈值，并验证 RTOS 的 tick 来源和堆配置。

可参考 ST 应用笔记 AN4839 *Level 1 cache on STM32F7 Series and STM32H7 Series*。导入入口为 `platform/stm32h7/firmware/CMakeLists.txt`，板级资源适配放入 `bsp/dmmc02/`。
