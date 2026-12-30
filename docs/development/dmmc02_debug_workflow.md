# DM-MC02 构建与调试工作流

状态更新 · 2026-12-10。Issue #18 已关闭。Horco 是默认主用探针；后续候选按双板验收流程逐次检查目标、供电、隔离、涉写扇区、完整备份、恢复件及写后 Verify 和整扇区读回。额外独立探针不是常规前置条件。

## 环境与构建

在 RM-EC 根目录打开 PowerShell。将 `ARM_GNU_TOOLCHAIN_BIN` 设为 ARM GNU 的 `bin`。将 `RMEC_OPENOCD` 和 `RMEC_OPENOCD_SCRIPTS` 设为 OpenOCD 可执行文件及其配套脚本目录。从这个 shell 打开 VS Code，让任务和 Cortex-Debug 继承同一环境。

```powershell
cmake -P tools/setup/dmmc02-deps.cmake
cmake --preset dmmc02-debug
cmake --build --preset dmmc02-debug --clean-first
cmake --preset dmmc02-release
cmake --build --preset dmmc02-release --clean-first
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/debug/dmmc02-inspect.ps1 debug
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/debug/dmmc02-inspect.ps1 release
```

从 VS Code 运行 `Build DMMC02 Debug` 或 `Build DMMC02 Release` 会先准备 SDK 和配置目标。`Clean` 可按 preset 清理。ELF、HEX、MAP、`size-report.txt` 和 `elf-inspection.txt` 位于 `out/build/dmmc02-<配置>/`。

Phase 05 构建产物与当前已验证的 Phase 04.5 实板固件不同。附加前应为当前实板镜像选择匹配的 ELF。该轮验证保留的 Phase 04.5 Debug ELF 位于 `out/phase05/baseline/debug/`。

## SWD 与调试

Board C 与 DM-MC02 默认使用 Horco。两板分别设置 `RMEC_BOARD_C_PROBE_SERIAL` 和 `RMEC_DMMC02_PROBE_SERIAL`，也可在加载配置前用 `PROBE_SERIAL` 指定目标探针。备用 ST-LINK 使用原因写入现场记录。 [探针配置](../../tools/debug/README.md)Horco 在 DM-MC02 上沿用已验证的 CMSIS-DAP FW 2.1.0 与 SWD 250 kHz 配置。Flash 操作遵循写前备份、整扇区比对、Verify、写后整扇区读回和恢复流程。

1. 按 MC02 原厂手册 §9 对照 SWCLK、SWDIO、GND 和电压参考。接入 Horco 后，运行任务 `Probe DMMC02 SWD (save OpenOCD log)`，查看 `out/phase04/dmmc02-probe.log`。识别顺序为 USB HID、CMSIS-DAP 初始化、SWD DPIDR、STM32 Device ID、Flash 容量。
2. 运行 `Attach DMMC02 Debug (Horco SWD)`。这是附加配置，使用 `dmmc02-debug` ELF 的符号。目标已有匹配的镜像后，使用 Debug Console 的 `monitor reset halt`，在 `main` 和 `rmec_key_high = ...` 循环体行设置硬件断点。
3. 在已烧录对应 Debug 镜像的前提下，继续执行至 `main`，用单步进入或跳过初始化调用。观察 `rmec_clock_hz`、`rmec_startup_status`、`rmec_samples`、`rmec_key_high`，并查看 `pc`、`sp`、`xPSR` 和 Flash 向量表。按下用户键后读取 PA15 输入状态。

若出现 `CMSIS-DAP command CMD_INFO failed`，检查 OpenOCD 实际选择的设备。已在本机验证 xPack 的 HID、Horco VID/PID `0xEF1A:0x74E5` 配置。若 OpenOCD 可读 ID，但 VS Code 附加失败，单独运行 ARM GDB 并检查 `serverpath`、脚本目录、ELF 路径和端口是否被其他调试会话占用。

### 运行态采样

从仓库根用已验证的 xPack OpenOCD 运行 `openocd -s . -f tools/debug/dmmc02-runtime-snapshot.cfg`，并通过 `RMEC_DMMC02_PROBE_SERIAL` 指定已确认的目标探针。入口关闭目标工作区，在确认停核后读取核心状态，并恢复原先处于运行状态的核心。若采样中断且调试链路丢失，核心可能仍处于暂停状态。恢复链路后重新核验板卡身份及核心状态，对本次采样暂停的核心执行 `resume`，随后用非停机计数验证任务继续推进。

运行态取证时用 [`read-sector.cfg`](../../tools/debug/read-sector.cfg) 经 MEM-AP 读取 Flash，并在主机逐字节比较。OpenOCD 的 H7 默认 CRC 工作区与固件 DTCM `.data` 重叠，停核后执行 `verify_image` 仍会覆盖应用数据。编程流程如执行目标算法 Verify，须按写入方案重新初始化目标，再采集运行证据。 [CRC 现场证据](https://github.com/StKooofw/RM-EC/pull/134)

CMSIS-DAP `command mismatch` 或 transfer count 错误应保存完整 OpenOCD 日志、配置、二进制版本、探针序列号和 SWD 速率。若日志没有原始 USB 请求/响应，则命令 ID 和响应字节只能按 OpenOCD 的错误文本记录，不能从高层日志推断更低层 USB 或探针原因。 日常运行证据只需状态和计数时，优先用同一身份核验的非停机 MEM-AP 读取，按匹配 ELF 解释数据。对连续停核试次保留第一个传输错误；重新连接后以核心状态和任务计数确认恢复。 [USB/HID 复现](cmsis-dap-command-framing-investigation.md#windows-hid-原始报告与-usb-控制器同步取证)

## Flash 操作条件

按 [RM-EC Flash 读回技能](../../.agents/skills/rmec-flash-readback/SKILL.md) 执行备份、异常复核及写入门禁。先读 `DBGMCU_IDCODE`、Flash SIZE、`OPTSR_CUR`、`BOOT_CUR`，再检查首扇区和写入范围。仅在当前阶段授权覆盖目标板和地址范围、完整备份门禁通过后，才能烧录经过 ELF/HEX 审查的镜像。

Phase 04.5 Debug ELF 的装载范围为 `0x08000000–0x08000D23`。当前镜像的地址必须按实际 HEX 检查。擦写单位为 128 KiB，在镜像全部位于首扇区的情况下，确认授权并核对首扇区备份后，使用 `flash erase_sector 0 0 0` 只擦除首扇区，再用 `flash write_image <HEX> 0 ihex` 写入、`verify_image <HEX> 0 ihex` 校验，最后 `reset run` 并保存日志。禁止执行全片擦除或写 Option Bytes。当前附加调试配置不提供自动下载。

目标已隔离、整扇区备份和恢复件已锁定时，若既有 Horco 块写报错，可以用当前 xPack OpenOCD 的直接写入路径完成受控试次。对本次写入和回退配置，在加载 `target/stm32h7x.cfg` 前加入 `set WORKAREASIZE 0`。保持原探针、后端、SWD 速率和涉写扇区，检查日志实际出现 `falling back to single memory accesses`，再分别执行 Verify、独立 MEM-AP 整扇区对账和复位运行。此前写入失败时先停止并独立双读界定已写范围。2026-12-14 的外置 PWM Release 完成候选和原镜像回退验证。 [现场证据](HARDWARE_ACCEPTANCE.md#2026-12-14-dm-mc02-同一外置-pwm-release-flash-补测)

Phase 09.2V 在备用 C 板完成不暂停预检后，用独立有线 ST-LINK/V2 `V2J46S7`、240 kHz、OpenOCD `st-link` SWD 驱动和 AP0 `mem_ap` 目标读取 DM-MC02。连接配置使用 `reset_config none`，禁用调试服务，无默认 H7 `examine-end` 事件及 Flash 算法工作区。ST-LINK 与 Horco 分开接入，同一时刻仅一只探针连接目标。实测两次完整 Sector 0 一致，双时基推进。只读命令、运行状态与适用范围见本机 `out/phase092v/phase092v-report.md`。

Phase 09.2W 专项恢复与验收使用 Horco、250 kHz 显式擦除首扇区、烧录和 Verify，并用 ST-LINK/V2 在 240 kHz 交叉读回。常规开发执行现有备份门禁及恢复规则，双探针证据用于有明确调查目标的异常诊断或专项验证。出现差异时停止写入并保存原件。写前备份、工具 Verify、整扇区比较和应用运行各自留档。
