# CMSIS-DAP 板端调试接入

双板正式镜像的身份识别、扇区读回、写入及恢复流程见[双板正式固件与台架验收](../../docs/development/dual-board-validation.md)。

Flash 和 Debug 当前处于待接入状态。配置由板端工程提供可链接的 ELF 后启用。

1. 核实 MCU 与板卡版本、SWD 接线、复位方式和适配器速率，选择 OpenOCD 的 `interface/cmsis-dap.cfg` 与经实板验证的 target 配置。
2. 完成目标识别、下载和校验后，再将共享 `Flash` 任务加入 `.vscode/tasks.json`。从对应的板端构建任务获取 ELF。
3. 在 `.vscode/launch.json` 接入 Cortex-Debug，使用 OpenOCD 和 ARM GDB，引用相同的 ELF 及板级配置。需要查看外设时关联与 MCU 匹配的 SVD。
4. 验证复位后能停在断点，并可查看调用栈、局部变量、寄存器和内存。接入 FreeRTOS 后，用实际固件验证任务列表和任务状态。

记录实板验证结果时使用 [硬件验证记录](../../tests/hardware/README.md)。
