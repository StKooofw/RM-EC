# 官方参考工程许可审查

本次按 [参考基线](../../reference/README.md) 检查根级声明、代表性源码头、第三方目录许可证和官方手册。下表的 C 板路径相对于 `reference/board_c/`，MC02 的 `ALL/` 指 `reference/dmmc02/例程/CtrBoard-H7_ALL/`。完整 Git 镜像还包含历史中的文档、模型及二进制。

| 快照 | 官方上游 | 固定提交 | 根级审计 |
| --- | --- | --- | --- |
| RoboMaster 开发板 C | `https://github.com/RoboMaster/Development-Board-C-Examples.git` | `59d12b1adcd321dbf1f9e9166aef5eb95ab657bf` | `license.txt` 为唯一单独命名的许可文件，`readme.md` 为例程索引 |
| 达妙 DM-MC02 | `https://gitee.com/kit-miao/dm-mc02.git` | `0ad8a919495c6da38f36b9352ca1118e490ef4c2` | 根 README 提供中英版本，无统一许可证。快照文件清单含 60 个 `*LICENSE*`，主要为重复分发的 HAL、CMSIS、USB 和 FreeRTOS 许可 |

| 材料 | 许可分类 | 文件依据与处理 |
| --- | --- | --- |
| RoboMaster 自有示例程序 | 允许修改和分发，有 GPL 条件 | 根 `license.txt` 声明 Copyright (C) 2019 RoboMaster，GPL v3 或更新版本。根 `readme.md` 说明项目与例程，无另行授权。分发按 GPL 核对对应源码、版权及许可声明，合入 RMEC 前需评估衍生代码和拟用许可证的兼容性。 |
| C 板 ST STM32F4 HAL / CMSIS Device | 有条件允许 | `20.standard_robot/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal.c` 为 BSD-3-Clause，`Drivers/CMSIS/Device/ST/STM32F4xx/Include/stm32f4xx.h` 有三条 BSD 型分发条件。保留逐文件声明。生成的 `Src/main.c:9–16` 标 © 2019 STMicroelectronics 并引用 SLA0044。 |
| C 板 CMSIS-Core 和 FreeRTOS | 有条件允许 | `20.standard_robot/Drivers/CMSIS/Include/core_cm4.h` 为 Apache-2.0。`Middlewares/Third_Party/FreeRTOS/Source/include/task.h` 文件头为 MIT 条款。核对各附带适配层文件并保留对应声明。 |
| 两库 STM32 USB Device | 有条件允许 | C 板 `20.standard_robot/Middlewares/ST/STM32_USB_Device_Library/Core/Src/usbd_core.c` 引用 SLA0044。MC02 `ALL/Middlewares/ST/STM32_USB_Device_Library/LICENSE.txt` 提供 SLA0044 Rev5 回退条款，包含 ST 器件用途条件。引入时核对实际包许可并保留文本。 |
| C 板嵌入式教程、第三方二进制和编译产物 | 参考，授权范围待确认 | 根许可文字针对程序。教程 PDF 页脚注明 © 2020 大疆创新。教程 PDF、`doc/` 文档以及 `20.standard_robot/components/algorithm/arm_cortexM4lf_math.lib` 没有从根声明得到可单独证实的再分发许可。`components/algorithm/Include/arm_math.h:2–38` 为 Arm 2010–2015、CMSIS-DSP 1.4.5，附 BSD 型三条条款。预编译库及 `0.new_cubemx_program/user_program.bin` 各需核对所用代码和分发条件。 |
| 达妙例程自有代码、图纸、模型、图片和二进制 | 本地参考，许可不明确 | `reference/dmmc02/README.md` 说明为对外资料，根目录没有 LICENSE。`ALL/App`、`Bsp` 和 `Algorithm` 的代表性源码未提供可适用于整套例程的许可证。图纸、模型、图片和 `.hex` 各需权利来源。 |
| 达妙使用说明书 | 本地参考，复制需许可 | `说明书/达妙科技DM-MC-Board02电机开发板使用说明书V1.1.pdf` 的版权声明注明达妙所有，并限制未经许可复制翻印。第三方数据手册也按各自版权与分发条件处理。 |
| MC02 ST H7 HAL / CMSIS Device | 有条件允许 | `ALL/Drivers/STM32H7xx_HAL_Driver/LICENSE.txt` 与 `ALL/Drivers/CMSIS/Device/ST/STM32H7xx/LICENSE.txt` 优先引用包级条款，缺少适用包条款时分别回退 BSD-3-Clause、Apache-2.0。移植时可从 ST 对应上游包获取并保留来源和适用条款。`ALL/Core/Src/main.c:9–14` 独立标 © 2024 STMicroelectronics，引用组件根 LICENSE 并写明缺少文件时按 AS-IS 提供。该声明与 HAL 子目录许可分别核对。 |
| MC02 Arm CMSIS 和 FreeRTOS | 有条件允许 | `ALL/Drivers/CMSIS/LICENSE.txt` 为 Apache-2.0，`ALL/Middlewares/Third_Party/FreeRTOS/Source/LICENSE` 为 MIT。`Drivers/CMSIS/DSP/Source/BasicMathFunctions/arm_add_f32.c:12–14` 声明 Arm 版权与 Apache-2.0。FreeRTOS 许可声明 Amazon 版权。附带数学库二进制、字体、图片、模型与示例素材按各自声明核对。 |

## 移植记录要求

- 固定到源文件及提交，记录原作者、版权、许可名称及附带的 LICENSE/NOTICE。生成代码中的 ST 版权声明和应用自有内容分开核对，保留原有署名。
- 优先从已确定条款的原始上游获取可独立验证的 CMSIS、HAL 和 FreeRTOS。按原条款保留源码头、许可证及适用的再分发通知。GPL 示例需要连同 RM-EC 的发布方式与许可证兼容性单独评估。SLA0044 及包级条款按所涉目标和组合分发方式审查。
- 暂缓直接复制示例业务、预编译库、出厂 BIN/HEX、品牌及图纸素材。两库的镜像授权和发布派生工程时的具体许可条款均各自留档。

## 对 RMEC 和镜像的影响

RMEC 目前可引用经核实的芯片型号、接口映射和编译参数。许可已核对的通用依赖可从各自正式上游获取并保留通知。许可不明的源码与素材保留在本地独立参考克隆，后续复用范围由权利人条款决定。

2026 年 11 月 22 日，团队确认两套参考仓库均已获得复制和分发许可，并批准上传完整 Git 历史。两个 GitHub 私有镜像已完成同步，`master` 保留上游原有条款和声明。上述分类记录仓库公开文件中的许可文本和版权声明，可供逐文件复用时查阅。镜像地址及同步基线见 [参考资料索引](../../reference/README.md)。
