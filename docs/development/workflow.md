# Windows 和 VS Code 工作流

## 环境

| 用途 | 工具 |
| --- | --- |
| 基础构建 | Git、CMake 3.21+、Ninja，CTest 随 CMake 安装 |
| 主机测试 | 支持 C11 的 MSVC、Clang 或 GCC |
| 板端构建 | STM32CubeMX、匹配平台的 STM32Cube 固件包、ARM GNU Toolchain |
| 板端调试 | CMSIS-DAP、OpenOCD、ARM GDB 和 Cortex-Debug |

使用 MSVC 时，打开 **Developer PowerShell for VS 2022**，切换到仓库根目录，再运行 `code .`。如果 VS Code 已在其他终端启动，先关闭原实例再启动，让任务继承开发环境。使用 Clang 或 GCC 时，确保其命令和所需的本机 SDK、链接器在当前 shell 中可用。需要明确选择主机编译器时，在首次配置前设置 `CC`，更换编译器时重新建立对应的构建缓存。

ARM GCC 默认从 PATH 查找。多版本并存时，可将 `$env:ARM_GNU_TOOLCHAIN_BIN` 设为所选 ARM GNU Toolchain 的 `bin` 目录，并从该 shell 启动 VS Code。该变量优先于 PATH。切换 ARM 编译器版本后，重新建立板端 preset 的缓存。项目的环境检查为只读操作，检查当前 shell 和指定的 ARM 工具链目录。

## VS Code 入口

- 在命令面板运行 `Tasks: Run Task`。`Build Host Debug`、`Build F407 Debug`、`Build F407 Release`、`Build DMMC02 Debug` 和 `Build DMMC02 Release` 都先运行同名目标的配置任务。
- `Unit Test` 运行 `Build Host Debug`，成功后执行 CTest，包含独立时间源驱动的 System Core 用例。`Clean` 对所选已配置 preset 执行 Ninja 的 `clean` 目标，保留 CMake 缓存。
- 也可以在 CMake Tools 中选择对应的 Configure Preset 和 Build Preset。STM32CubeMX 用于生成与板卡对应的工程输入，ARM preset 作为本仓库的板端构建入口。
- DM-MC02 构建前执行 `cmake -P tools/setup/dmmc02-deps.cmake`，准备固定版本的 ST SDK。对每套产物执行 `powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/debug/dmmc02-inspect.ps1 debug` 或 `release`，检查 ELF、HEX 和 MAP。附加调试时使用与已烧录镜像匹配的 ELF，镜像标识见 [Phase 05.5 验证记录](../hardware/dmmc02_system_core_verification.md)。

在命令行使用 `cmake --list-presets=all` 查看入口。配置板端目标失败时，先检查 ARM GCC 是否可用，再按 CMake 给出的硬件清单补齐真实工程。对同一 preset 使用 `cmake --build --preset <preset>` 需要先成功配置。
