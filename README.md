# RMEC · RoboMaster Embedded Control

RMEC 是 RoboMaster 团队的嵌入式控制框架。团队通过统一的 VS Code、CMake 和 Ninja 工作流选择平台、编译、测试，并在板端工程验证后进行烧录和调试。通用模块可以先在主机开发和测试，再由具体机器人组合使用。

核心固件从[电控六层架构与各层验收状态](docs/architecture/overview.md#电控六层架构)进入。新队员入组、模块开发、评审和版本交接见[电控组开发流程](docs/development/team_workflow.md)。

## 当前状态

首版面向开发板 C 和 DM-MC02，交付全流程 VS Code + CMake 开发环境、公共模块库和独立台架示例。[首版范围与验收标准](docs/architecture/overview.md#首版交付范围)

当前仓库已接入 L1–L6 双板软件框架、公共设备组件、诊断与独立台架。各模块的板卡范围、实测结果和待验项见[能力矩阵](docs/architecture/capability-matrix.md)和[执行记录](docs/architecture/execution-log.md)。Phase 14 已实测两板的静态 FreeRTOS 和 BMI088。

| 目标 | 构建入口 | 支持状态 |
| --- | --- | --- |
| Windows 主机 | `host-debug` | MSVC C11，CTest 覆盖 System Core、通用驱动和设备组件 |
| RoboMaster 开发板 C | `f407-bmi088-debug` | 静态 FreeRTOS，SPI1 BMI088，历史 I2C3 IST8310 已验收 |
| 达妙 DM-MC02 | `dmmc02-bmi088-debug` | 静态 FreeRTOS，SPI2 BMI088，历史 I2C2 外接 VL53L0X 已验收，I2C1 实板待测 |
| STM32G431 | 平台扩展目录 | 等待具体板型及 BSP |

Horco 是 Board C、DM-MC02 及后续板卡默认的烧录器和调试器。ST-LINK 用于 Horco 不可用、操作不兼容或需要备用链路的场景，使用时记录原因。VL53L0X 是测试期间外接到 DM-MC02 I2C2 的模块，普通固件可在未安装该模块时运行。

普通固件仍可用 `f407-debug` 和 `dmmc02-rtos-debug` 构建。Phase 14 实板使用诊断镜像。本轮团队示例验收覆盖干净构建与链接。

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

## Windows 快速开始

安装 Git、CMake 3.21 或更新版本、Ninja 和 Visual Studio 2022 的 C++ 桌面开发组件。从 **Developer PowerShell for VS 2022** 进入仓库。VS Code 用户可以从同一个终端运行 `code .`。

```powershell
cmake --preset host-debug
cmake --build --preset host-debug --parallel 2
ctest --preset host-debug
```

### 双板 BMI088 示例

安装 xPack ARM GCC `13.3.1-1.1`。将变量指向解压后的 `bin`，也可从 PATH 提供同版工具链。首次运行依赖准备命令需要访问 GitHub。

DM-MC02 的依赖准备和 ARM 配置均校验 H7 SDK 的 SHA-256。可复用与固定版本摘要一致的本地缓存。若校验失败，按错误中的路径保留并移开异常文件，再运行依赖准备命令获取同版本副本。

```powershell
$env:ARM_GNU_TOOLCHAIN_BIN = 'C:/Tools/xpack-arm-none-eabi-gcc-13.3.1-1.1/bin'
cmake -P tools/setup/board-c-deps.cmake
cmake -P tools/setup/dmmc02-deps.cmake
cmake -P tools/setup/dmmc02-freertos.cmake
cmake --preset f407-bmi088-debug
cmake --build --preset f407-bmi088-debug --parallel 2
cmake --preset dmmc02-bmi088-debug
cmake --build --preset dmmc02-bmi088-debug --parallel 2
```

只构建一块板时，运行该板的依赖脚本与两板共用的 FreeRTOS 脚本。脚本使用固定版本的 Board C 官方参考、STM32H7 CMSIS/HAL 和 FreeRTOS V11.3.3。已有 `reference/board_c/` 克隆需保持干净并位于指定版本。

| 板卡 | ELF 路径（同目录有同名 MAP 和 HEX） | 绑定 |
| --- | --- | --- |
| Board C | `out/build/f407-bmi088-debug/platform/stm32f407/firmware/rmec_board_c_rtos_bmi088_example.elf` | SPI1、PA4/PB0 双片选 |
| DM-MC02 | `out/build/dmmc02-bmi088-debug/rmec_dmmc02_rtos_bmi088_example.elf` | SPI2、PC0/PC3 双片选 |

加载对应 ELF 的符号，运行后暂停，在调试器 Watch 中查看 `rmec_bmi088_example_output`。`timestamp_ms` 是本次读取完成时的板载启动毫秒计数。`valid=true` 表示本次六轴数据可用。`status` 提供读取结果，BUSY 表示数据尚未就绪。`accel_m_s2[3]` 为 m/s²，`gyro_rad_s[3]` 为 rad/s，均按芯片 X/Y/Z 排列。`valid_samples` 统计有效读取。应用负责芯片坐标到安装坐标的变换。 [组件说明](docs/modules/bmi088.md) · [共享示例](application/bmi088_example/bmi088_example.c)

双板 Classic CAN 台架使用 `f407-can-bench-debug` 和 `dmmc02-can-bench-debug`，默认静默监听。 [CAN 台架用法和接线验收范围](docs/modules/can_bench.md)

GitHub Actions 使用相同 presets 执行 Host CTest 和两板 Debug 构建。 [CI 配置](.github/workflows/build.yml)

团队协作流程见 [CONTRIBUTING.md](CONTRIBUTING.md)，项目许可状态见 [LICENSE](LICENSE)。

双板轮式机器人入口为 `f407-robot-debug` 与 `dmmc02-robot-debug`。沿用上面的固定依赖准备命令。 [机器人组装、串口映射和限制](robots/wheeled/README.md)

## 团队台架构建与调试

源码 ZIP 解压后，在 Visual Studio Developer PowerShell 中进入根目录。按上文准备固定依赖并运行 Host CTest，再运行以下命令。

```powershell
cmake --preset f407-robot-debug
cmake --build --preset f407-robot-debug
cmake --preset dmmc02-robot-debug
cmake --build --preset dmmc02-robot-debug
```

两个入口默认 CAN 静默，使用实际 UART 输入和共享 Middleware。VS Code 的 `Build f407-robot-debug`、`Build dmmc02-robot-debug` 以及对应 `Attach` 配置与产物匹配。这两个构建任务会依次准备所选板卡的 SDK 和共用的 FreeRTOS，再配置并编译。首次获取依赖需要网络。两板的默认入口使用 Horco。设置 `RMEC_OPENOCD`、`RMEC_OPENOCD_SCRIPTS`、`ARM_GNU_TOOLCHAIN_BIN`，多探针使用各板的 USB 序列号变量。 [探针配置](tools/debug/README.md)Attach 前确认板上镜像与 ELF 匹配。下载前按项目 Flash 门禁识别目标与保护状态，确认 HEX 覆盖范围，对所有受影响扇区独立读取两份完整备份并核对可信基线，写后 Verify 和完整读回。 [调试与下载流程](docs/development/dmmc02_debug_workflow.md) · [Flash 门禁](.agents/skills/rmec-flash-readback/SKILL.md)

## Team engineering tools

In a Visual Studio Developer PowerShell, run `tools/setup/check-tools.ps1` to list available tools. Use Python 3.10 or newer. The candidate records tool and dependency versions. [Toolchain baseline](tools/team/toolchain.json)

```powershell
python tools/team/engineering.py config robots/wheeled/bench.json robots/wheeled/bench.inc
python -m unittest discover -s tools/team
cmake --preset host-debug
cmake --build --preset host-debug
ctest --preset host-debug -R rmec_robot_control_chain -V
python tools/team/release.py pack out/team/RM-EC-A-source.zip --version A-engineering-1
python tools/team/release.py verify out/team/RM-EC-A-source.zip --rebuild out/team/unpacked
```

Use `python tools/team/engineering.py timeline capture.txt` for the six hexadecimal columns emitted by the diagnostic UART. The result keeps capture order and raw board millisecond values. The optional `drop`, `recover` and `timeout` lines carry externally observed counters or events, followed by decimal milliseconds and the observed value. UART fault lines alone cannot establish those events. Set `ARM_GNU_TOOLCHAIN_BIN` before rebuilding. The source archive includes a version manifest and file digests. Review the manifest before sharing a working-tree candidate.

For a fast source-archive check from an empty directory, use `python tools/team/release.py verify out/team/RM-EC-A-source.zip --rebuild out/team/unpacked-host --host-only`. This configures and builds `host-debug` and requires CTest to run at least one test. The full rebuild checks the ELF, MAP and HEX for each ARM configuration, re-exports the HEX using the build's `objcopy`, and requires an exact byte match.

For a team release candidate, set `$sha` to the reviewed full Git commit from the handoff record. Run both commands from a checkout that has fetched that commit.

```powershell
python tools/team/release.py pack out/team/RM-EC-source.zip --version A-engineering-1 --commit $sha
python tools/team/release.py verify out/team/RM-EC-source.zip --check-commit $sha --rebuild out/team/release-rebuild
```

`--commit` 从指定 Git 提交读取清单和源文件。`--check-commit` 在解包前对照本地可信提交，核对文件集合、正文摘要和工具链元数据。普通 `pack` 仍打包当前工作区。

#### 仅收到源码包时复建

从发布记录取得源码提交和可信 ZIP SHA-256。将 `RM-EC-source.zip` 与同名 `.zip.sha256` 放在工作目录，安装上文的构建工具并打开已加载 MSVC 环境的 PowerShell。复建 ARM 时仍须安装 Git 命令行以下载固定依赖。

```powershell
$archive = (Resolve-Path -LiteralPath '.\RM-EC-source.zip').Path
$expectedSha = '<发布记录中的 64 位 ZIP SHA-256>'
if ($expectedSha -notmatch '^[0-9a-fA-F]{64}$' -or
    (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -ine $expectedSha) {
    throw '源码包 SHA-256 与发布记录不符'
}

$bootstrap = Join-Path $PWD.Path 'rmec-release-bootstrap'
$rebuild = Join-Path $PWD.Path 'rmec-release-rebuild'
if ((Test-Path -LiteralPath $bootstrap) -or (Test-Path -LiteralPath $rebuild)) {
    throw '请使用尚无 bootstrap 和 rebuild 子目录的工作目录'
}

Expand-Archive -LiteralPath $archive -DestinationPath $bootstrap
$releaseTool = Join-Path $bootstrap 'tools/team/release.py'
python $releaseTool verify $archive --rebuild $rebuild
if ($LASTEXITCODE -ne 0) { throw '源码包复建失败' }
```

将发布记录的提交、ZIP 摘要、复建日志和产物摘要一并归档。此流程以可信 ZIP 摘要确认收到的包。需要独立对照 Git 提交时，在有该提交的仓库按上文运行 `--check-commit`。

For a source candidate that includes the isolated Robot + BMI088 profiles, add `--with-robot-bmi088` to `release.py pack`. The ZIP records the admitted profile IDs, presets, dedicated build directories and configure options. A full `verify --rebuild` runs the base matrix plus six mixed builds. These cover both boards in Debug, ordinary Release and Release with debugger types. Verification requires fresh System Core prelink and postlink reports, verifies the output hashes, and checks that adding debugger symbols leaves each board's Release HEX unchanged. Existing ZIPs retain the base matrix. `--host-only` still runs Host tests only. Physical board acceptance remains separate.

## 服务与诊断工具

任务登记表为固定八槽，支持周期、事件、后台三类。正常机器人入口登记控制周期并采集运行时间、栈余量及超预算数。跨任务消息包装用 FreeRTOS 临界区保护拷贝，通知位仅提示读取最新值。每个消费者保留自己的游标，通知可能合并。

诊断台架的 UART 在六列故障记录之外发送 `drop`、`recover`、`timeout` 三种行。两种累计计数可合并到最新值。两板 INFRA 任务通过 `rmec_diag_outbox_t` 保存一条待发记录，每轮最多向 UART 提交八字节，TX 忙时从原偏移继续。应用可向同一接口注入自己的非阻塞字节出口；生产者负责保留未被接受的关键记录。用 `python tools/team/engineering.py timeline capture.txt --html timeline.html` 生成可离线打开的时间线。HTML 输出使用新文件路径，以保留原始采集和已有报告。运行 `tools/team/check-increment.ps1` 对选定增量执行 clang-format 和 Clang 静态分析。 [模块成熟度](docs/modules/maturity.md)

### RTOS 任务占用与机器人诊断导出

常规 RTOS 镜像默认启用 `RMEC_CPU_PROFILE`。Bootstrap 每约 1 秒从 FreeRTOS 任务表采样，包括 Idle 和当前镜像启用的任务。`rmec_cpu_profile` 最多容纳 16 项。`permille` 是该任务两次累计周期差除以同窗 DWT 总周期差后乘 1000、向下取整。`UINT32_MAX` 代表首窗、新任务、空窗或不一致的窗口。DWT 32 位差值扩展为 64 位累计值，相邻取样必须短于一次硬件计数回绕。中断时间可能归到被中断的任务。

暂停目标后，在 GDB 执行固件同版本的 `source tools/debug/robot-diagnostics.gdb`。`rmec-task-profile` 导出任务名、占用和栈余量。正式机器人用 `rmec-robot-log` 按写入顺序导出最近 16 条完整记录，可交给 `engineering.py timeline`。收到 `Robot log write in progress` 时，恢复运行后重新暂停并导出。保留条数或记录长度超出缓冲区容量时，导出命令报告原因并跳过整次输出。诊断经 SWD 内存读取，可在 `robot.log` 检查离线和恢复状态转换。 启动阶段的来源 `4` 记录 CAN 启动失败和重试恢复，`5` 记录监督服务启动失败，`6` 单独记录终止启动时 CAN 未能确认隔离或释放。目标停止且 `rmec_robot_critical.writing` 为零时，`p rmec_robot_critical` 可读取本次上电后的首条 FATAL、最近一条 FATAL 和最近一条已提交的 ERROR。计数为零表示尚无对应记录。普通日志环覆盖和输出阻塞不会清除这份内存记录。复位后从空记录开始。

使用具有调试类型的 Robot ELF，在控制周期之间暂停并运行 `rmec-robot-link-log`。该命令按写入顺序导出 `robot.log` 的最近链路转换。来源 `0` 是遥控，`1–8` 是 CAN 电机 ID，`9` 是裁判状态，`10` 是裁判功率。`engineering.py timeline` 可将这些记录转成带在线状态和板端时标的事件。保留同次暂停的原始输出，并用外部采样核对实际停机时序。

ADC 和 RS485 的独立候选、资源所有权及验证范围见 [ADC、TIM 与 RS485](docs/modules/adc_rs485.md)。工作区快照的 `git_base` 表示起点提交。采用 `--commit` 的源码包由所选提交、版本和归档 SHA-256 共同标识。正式 tag 由团队发布流程创建。
