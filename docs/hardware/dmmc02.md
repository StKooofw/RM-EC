# 达妙 DMMC02 · STM32H7

DM-MC02 原厂资料标注 STM32H723VGT6。裸机 `rmec_dmmc02_minimal` 支持 DMMC02 Debug 和 Release preset。构建和启动来源见 [最小固件记录](dmmc02_minimal_firmware.md)，System Core 的实板结果见 [Phase 05.5 验证记录](dmmc02_system_core_verification.md)。原厂资料与板级参数见 [参考工程审计](dmmc02_reference_analysis.md)。

I2C1 的 P16 针 22 / 24 分别为 PB8 SCL / PB9 SDA，与摄像头 SCCB 共线。Phase 12.1 确认普通 RTOS Debug 正在运行且 I2C1 门控关闭。P16 电气和 I2C 通信尚待实测。 [Phase 12.1 记录（归档索引）](../development/evidence-index.md#evidence-19)

Phase 12–14 的 VL53L0X 通过 PB10/PB11 外接到 I2C2。普通 RTOS 固件默认不启动 VL53L0X 诊断，移除模块后仍可使用。

## 待确认资料

- [ ] 核对当前连接实板的 PCB 版本与完整 MCU 丝印。
- [x] 核对原厂原理图、SWD 接线和 `.ioc`。
- [x] 固定 ST 的 CMSIS Device、GNU 启动和必要 HAL，建立基于 DS13313 的 RM-EC 链接脚本。
- [ ] 确认现有用户程序和启动区是否允许首扇区擦写。

## 导入时核验

1. **时钟与启动**。核对电源和电压档、时钟树、各外设 kernel clock、供电和复位流程。按料号确定编译选项、HAL 宏、启动文件、向量表及链接布局。
2. **内存与 DMA**。建立 CPU、DMA 控制器和内存区域的可达性表。确认 DMA 要使用的缓冲区、段、对齐和边界与 linker script、链接 map 和运行时地址一致。
3. **MPU 和 D-Cache 一致性**。按 DMA 缓冲区选择 MPU 非缓存区，或在 CPU 与 DMA 交接时使用适当的 Cache 维护。对缓存区明确 TX 清理和 RX 无效化的时机、缓冲区独占的缓存行以及 CPU/DMA 的所有权，避免共享行上的相邻数据被误处理。用对应芯片资料核对缓存行大小和 DMA 可访问范围，并在开启 D-Cache 的条件下实测。
4. **IRQ 与 FreeRTOS**。核对 NVIC 优先级位数、优先级分组和 RTOS 端口。记录哪个 ISR 使用 `FromISR`，核对其优先级符合 `FreeRTOSConfig.h` 的系统调用阈值，并验证 RTOS 的 tick 来源和堆配置。

可参考 ST 应用笔记 AN4839 *Level 1 cache on STM32F7 Series and STM32H7 Series*。导入入口为 `platform/stm32h7/firmware/CMakeLists.txt`，板级资源适配放入 `bsp/dmmc02/`。
