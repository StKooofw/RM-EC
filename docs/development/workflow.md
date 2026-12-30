# Windows 和 VS Code 工作流

使用 MSVC 和 Ninja 时，CMake 在配置 Host 工程时读取编译器实际输出的头文件依赖前缀。早期版本创建的 Host 构建目录可能记录了零个头文件依赖。首次切换到修复后的版本，在 Developer PowerShell 中依次运行 `cmake --preset host-debug`、`cmake --build --preset host-debug --clean-first` 和 `ctest --preset host-debug`。此后可继续增量构建。

## 2026-11-28 接手记录

首版以 Host 单元测试和双板 BMI088 独立示例作为开发环境基线。本次在当前工作区实跑，Host CTest 70/70，`f407-bmi088-debug` 与 `dmmc02-bmi088-debug` 均编译、链接成功。现有工作区含未提交源码，Git HEAD 为 `31da837`；单独检出该提交不能代表这次验收的文件集合。

本机使用 VS Code 1.122.1、CMake Tools 1.25.10、C/C++ 1.35.6、Cortex-Debug 1.12.1、VS 2022 Community/MSVC 14.44、CMake 4.4.0-rc2、Ninja 1.13.2、xPack ARM GCC 13.3.1-1.1 和 OpenOCD 0.12.0。此处的 CMake 版本记录本机现状；项目要求见根 CMakeLists.txt。

本机从 Developer PowerShell for VS 2022 打开仓库，以便 VS Code 继承 MSVC 环境。ARM 工具路径在当前会话设置：

```powershell
$env:ARM_GNU_TOOLCHAIN_BIN = Join-Path $env:USERPROFILE 'Tools\xpack-arm-none-eabi-gcc-13.3.1-1.1\bin'
code .
```

从仓库根目录按 README 准备固定依赖。VS Code 的 CMake Tools 选择对应 Configure Preset 并构建，集成终端也可按以下顺序复核：

```powershell
cmake --preset host-debug
cmake --build --preset host-debug
ctest --preset host-debug
cmake --preset f407-bmi088-debug
cmake --build --preset f407-bmi088-debug
cmake --preset dmmc02-bmi088-debug
cmake --build --preset dmmc02-bmi088-debug
```

双板台架环节尚需补齐独立示例的 VS Code 下载和调试入口。现有三个 Cortex-Debug 配置均为 Attach，选择的是最小镜像或机器人示例 ELF。需为两板 BMI088 目标绑定各自 ELF，按当前接线选择探针并接入项目下载流程。实板验收记录能否停在 `main()`、继续运行后 `rmec_bmi088_example_output.valid_samples` 是否增长。本次只验证了本地软件构建。团队接手和发布演练见[电控组开发流程](team_workflow.md)。

## 环境

| 用途 | 工具 |
| --- | --- |
| 基础构建 | Git、CMake 3.21+、Ninja，CTest 随 CMake 安装 |
| 主机测试 | 支持 C11 的 MSVC、Clang 或 GCC |
| 板端构建 | STM32CubeMX、匹配平台的 STM32Cube 固件包、ARM GNU Toolchain |
| 板端调试 | Horco CMSIS-DAP、OpenOCD、ARM GDB 和 Cortex-Debug |

使用 MSVC 时，打开 **Developer PowerShell for VS 2022**，切换到仓库根目录，再运行 `code .`。如果 VS Code 已在其他终端启动，先关闭原实例再启动，让任务继承开发环境。使用 Clang 或 GCC 时，确保其命令和所需的本机 SDK、链接器在当前 shell 中可用。需要明确选择主机编译器时，在首次配置前设置 `CC`，更换编译器时重新建立对应的构建缓存。

ARM GCC 默认从 PATH 查找。多版本并存时，可将 `$env:ARM_GNU_TOOLCHAIN_BIN` 设为所选 ARM GNU Toolchain 的 `bin` 目录，并从该 shell 启动 VS Code。该变量优先于 PATH。切换 ARM 编译器版本后，重新建立板端 preset 的缓存。项目的环境检查为只读操作，检查当前 shell 和指定的 ARM 工具链目录。

## VS Code 入口

- 在命令面板运行 `Tasks: Run Task`。`Build Host Debug`、`Build F407 Debug`、`Build F407 Release`、`Build DMMC02 Debug` 和 `Build DMMC02 Release` 都先运行同名目标的配置任务。
- `Unit Test` 运行 `Build Host Debug`，成功后执行 CTest，包含独立时间源驱动的 System Core 用例。`Clean` 对所选已配置 preset 执行 Ninja 的 `clean` 目标，保留 CMake 缓存。
- 也可以在 CMake Tools 中选择对应的 Configure Preset 和 Build Preset。STM32CubeMX 用于生成与板卡对应的工程输入，ARM preset 作为本仓库的板端构建入口。
- DM-MC02 构建前执行 `cmake -P tools/setup/dmmc02-deps.cmake`，准备固定版本的 ST SDK。对每套产物执行 `powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/debug/dmmc02-inspect.ps1 debug` 或 `release`，检查 ELF、HEX 和 MAP。附加调试时使用与已烧录镜像匹配的 ELF，镜像标识见 [Phase 05.5 验证记录](../hardware/dmmc02_system_core_verification.md)。

在命令行使用 `cmake --list-presets=all` 查看入口。配置板端目标失败时，先检查 ARM GCC 是否可用，再按 CMake 给出的硬件清单补齐真实工程。对同一 preset 使用 `cmake --build --preset <preset>` 需要先成功配置。

### VS Code C/C++ 的 OpenOCD TCP 入口

在仓库根目录用 `$env:RMEC_OPENOCD` 启动默认 Horco 服务器。先设置目标板的 Horco USB 序列号。 [探针配置](../../tools/debug/README.md)Board C 使用 `-f tools/debug/board-c-tcp.cfg`，DM-MC02 使用 `-f tools/debug/dmmc02-tcp.cfg`。设置 `ARM_GNU_TOOLCHAIN_BIN` 后，从 VS Code 的 Run and Debug 选择对应的 `OpenOCD TCP` 配置。Board C 使用本机 3341，DM-MC02 使用本机 3342。附加前确认对应服务器已启动，每只探针仅允许一个会话。BMI088 示例需先依项目门禁下载并核对匹配 ELF。三个 TCP 入口连接后保持暂停，不自动复位。断开时调试器可能再次暂停处理器。按[断开后的状态检查](../../tools/debug/README.md#断开后的状态检查)处理。需要连续运行时使用 MEM-AP 读回。
