---
name: rmec-development
description: Develop, port, review, or validate RM-EC embedded modules and board support. Use for peripheral work on DM-MC02, Board C, or future STM32 targets, including official reference audits, host and firmware regression, and board validation.
---

# RM-EC 项目开发

## Official Reference First

开发新外设前先从指定官方参考快照定位初始化、传输和错误处理源文件。按 MCU、外设实例和板级连线核对 CubeMX 配置、时钟选择、GPIO AF、DMA、IRQ 与初始化顺序。对照对应 MCU 的参考手册、数据手册和硅修订勘误。优先采用有依据的 HAL、LL 或寄存器配置。记录仓库、完整提交、文件路径和行号，以及每项采用、适配或偏离的原因。参考树用于只读分析。

| 板卡 | 指定团队镜像与审计提交 | 本地克隆 |
|---|---|---|
| DM-MC02 | `RM-EC-DMMC02-Reference` `0ad8a919495c6da38f36b9352ca1118e490ef4c2` | `reference/dmmc02/` |
| Board C | `RM-EC-Board-C-Reference` `59d12b1adcd321dbf1f9e9166aef5eb95ab657bf` | `reference/board_c/` |

参考索引记录上游和许可。未有目标板官方快照时，明确标记证据缺口，使用适用芯片官方资料核对。移植只引入所需配置与行为，按 RM-EC 的现有接口和边界适配。 [参考索引](../../../reference/README.md)

Board C 的原厂上游为 RoboMaster `Development-Board-C-Examples`。需要复核时查询 `upstream` 官方 HEAD，与本地固定审计提交对照。存在差异时记录当前版本及所用快照。 [官方参考索引](../../../reference/README.md)

## 分层与验证

保持 Platform → BSP → Components → Middleware → Application → Robots 的职责。Platform 处理 MCU 时钟、寄存器和 HAL，BSP 绑定板级实例、引脚及资源所有权，Components 暴露不含 HAL 句柄的通用 C11 接口。优先使用静态内存，保持 CMake、Host CTest 和 ARM GCC 构建。

新增 BSP 绑定前，分别核对芯片能力、板级实际连线和 RM-EC 当前占用。检查共享时钟、复位及 IRQ 的影响，尤其留意系统时基和其他驱动持有的资源。

按任务运行受影响的 Host、ARM Debug/Release、ELF/MAP/HEX 检查及历史镜像对照。Host PASS 与实板 PASS 分别记录。实板证据包含目标型号/修订、镜像、运行状态、测试次数、错误和恢复结果。已经有充分证据的实板测试沿用原始记录。需要新增采证时，写明本轮验证的变化或缺口。 [架构](../../../docs/architecture/overview.md)

未执行的验证标为 NOT TESTED。证据不足以判定的事实标为 UNKNOWN。

## 调试与 Flash

常规读写、Verify、Reset、Halt/Resume、调试、UART/GPIO/SPI 实板验证及恢复默认采用 Horco CMSIS-DAP FW 2.1.0、项目 OpenOCD 配置和 250 kHz。适用于现有及后续板卡。Horco 不可用、操作不兼容或需要备用链路时使用 ST-LINK 并记录原因。新板速率按目标验证。日常开发遵循既有备份、擦除范围与恢复规则。异常调查按专项门禁升级取证。 [DM-MC02 工作流](../../../docs/development/dmmc02_debug_workflow.md) · [Flash 专用技能](../rmec-flash-readback/SKILL.md)

已明确授权的常规实板操作按当前阶段范围和门禁执行，沿用该授权。
