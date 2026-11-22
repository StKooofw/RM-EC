# RMEC · RoboMaster Embedded Control

RMEC 是 RoboMaster 团队的嵌入式控制框架。团队通过统一的 VS Code、CMake 和 Ninja 工作流选择平台、编译、测试，并在板端工程验证后进行烧录和调试。通用模块可以先在主机开发和测试，再由具体机器人组合使用。

## 当前状态

| 目标 | 构建入口 | 初始化阶段状态 |
| --- | --- | --- |
| Windows 主机 | `host-debug` | 构建并运行 C11 冒烟测试，为独立模块预留 CTest 入口 |
| RoboMaster 开发板 C | `f407-debug`、`f407-release` | STM32F407 平台入口已建立，待接入已核实的板端工程 |
| 达妙 DMMC02 | `dmmc02-debug`、`dmmc02-release` | STM32H7 平台入口已建立，优先核实准确料号及板级资料 |
| STM32G431 | 平台扩展目录 | 随首块具体板卡接入建立 BSP 和构建入口 |

## 目录

```text
RMEC/
├── .vscode/       VS Code 任务、设置和扩展推荐
├── application/   可复用的机器人业务模块
├── bsp/           开发板 C 和 DMMC02 的板级适配位置
├── cmake/         ARM GNU 交叉工具链配置
├── components/    通用驱动、算法、通信、系统服务和工具
├── docs/          架构、开发、代码规范、硬件和模块接口
├── middleware/    FreeRTOS 等第三方中间件的集成位置
├── platform/     MCU、启动、时钟、HAL 和内存布局
├── robots/       机器人和台架的模块组合位置
├── tests/        主机单元测试与硬件验收
└── tools/        环境检查和板端调试接入
```

从 `robots` 选择整机配置，由 `application` 实现业务，由 `components` 提供可测试的通用能力。`bsp` 将板级接口连接到 `platform` 的硬件实现。依赖关系及接口所有权见 [架构说明](docs/architecture/overview.md)。

## Windows 11 快速开始

1. 准备 Git、CMake 3.21 或更高版本、Ninja 和支持 C11 的主机编译器。使用 MSVC 时，从 **Developer PowerShell for VS 2022** 启动 VS Code。
2. 用 VS Code 打开仓库根目录并安装推荐扩展。板端开发还需要 STM32CubeMX、ARM GNU Toolchain，以及 CMSIS-DAP 与 OpenOCD。
3. 在仓库根目录检查环境并验证主机链路。

```powershell
.\tools\setup\check-tools.ps1
cmake --preset host-debug
cmake --build --preset host-debug
ctest --preset host-debug
```

也可以运行 VS Code 的 `Unit Test` 任务，它会先配置再构建。`Clean` 可以清理已成功配置的 preset 的产物。全部 preset 的输出分别位于 `out/build/<preset>/`。

ARM 工具链从 `ARM_GNU_TOOLCHAIN_BIN` 指定的 `bin` 目录或 PATH 查找。配置前在同一个开发环境中设置变量。板端工程接入后的构建命令如下，当前配置阶段会指出缺失的工程入口。

```powershell
cmake --preset f407-debug
cmake --build --preset f407-debug
cmake --preset dmmc02-debug
cmake --build --preset dmmc02-debug
```

Release 对应 `f407-release` 和 `dmmc02-release`。环境配置和任务入口见 [开发环境](docs/development/workflow.md)，Flash 和 Debug 的接入条件见 [调试工作流](tools/debug/README.md)。

## 后续路线

1. 优先收集 [DMMC02](docs/hardware/dmmc02.md) 和 [开发板 C](docs/hardware/board_c.md) 的板卡版本、MCU 料号及原厂工程。
2. 接入与板卡版本匹配的 CubeMX、HAL、CMSIS、启动文件及 linker script，完成最小固件的配置、链接和实板调试，再接入板端的 FreeRTOS 配置。
3. 逐个设计和测试独立模块，通过 `robots` 集成。在确定具体 G431 板卡后补充对应 BSP。

团队协作流程见 [CONTRIBUTING.md](CONTRIBUTING.md)，项目许可状态见 [LICENSE](LICENSE)。
