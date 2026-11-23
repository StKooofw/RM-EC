# DM-MC02 最小固件记录

本页记录 Phase 04/04.5 镜像和实板证据。当前 preset 构建的是集成 [Phase 05 System Core](../architecture/system_core.md) 的镜像，符号地址和用量应以新 ELF/MAP 为准。原实板镜像可用本轮本地备份 `out/phase05/baseline/debug/` 与本页记录对应。

## 接入前检查

以 RM-EC `5a73a3b` 为基线，主仓库初始工作树干净，参考索引指向 `reference/dmmc02/`，核对其 HEAD 为 `0ad8a919495c6da38f36b9352ca1118e490ef4c2`，工作树干净。原有 H7 Platform 和 BSP 只有文档入口，Debug / Release preset 已存在。原有 Host 路径独立。Windows 识别 Horco 的 HID 接口及 COM5，最初 OpenOCD 自动选取接口时 `CMD_INFO` 失败。

## 固件与来源

原厂 `例程/CtrBoard-H7_ALL/CtrBoard-H7_ALL.ioc` 的 `Mcu.CPN` 与 V1.0 原理图 U14 标注 STM32H723VGT6。DS13313 Rev 4 标称最高 550 MHz，480 MHz 是原厂 `ALL` 的配置值。实际连接目标的交叉核对见下文。

- `platform/stm32h7/firmware/` 构建 `rmec_dmmc02_minimal`。依赖准备脚本按 ST Git 提交下载所需部分到 `out/deps/dmmc02/`，保留各上游许可。
- CMSIS Device v1.10.3 提交 `6dac8c24d7b38ab20806d27dd7d8285a6433b8f7` 提供 `Source/Templates/gcc/startup_stm32h723xx.s` 及 `system_stm32h7xx.c`。CMSIS-Core 使用 STM32CubeH7 1.11.1 提交 `ed7d3d4a8e0961ad2bcb21ba7681d5443964253c`，HAL 1.11.1 提交为 `b716379524ba3549e4db11804889776ffeb239d1`。构建仅编译 HAL 核心、Cortex、GPIO 和 RCC。
- 启动由 Flash 向量表读取初始 MSP 和 Thumb Reset Handler。ST 启动设置 SP，调用 `SystemInit` 设置 FPU 和 VTOR，复制 `.data`，清零 `.bss`，调用 newlib `__libc_init_array` 和 `main`。异常入口来自 H723 向量表，SysTick 由本固件接管并更新 HAL tick。
- `main` 调用 `HAL_Init`，确认 RCC 仍选择 ST 复位路径使用的 HSI/div1，并核对 `SystemCoreClock` 为 64 MHz。这个值是软件按 RCC 配置计算的名义值。HSE 和 PLL 不参与启动。Flash、SRAM 和寄存器的实板状态以日志为准。
- `bsp/dmmc02/` 只将 PA15 配为浮空输入。原厂 `CtrBoard-H7_KEY/Core/Src/gpio.c` 和 `CtrBoard-H7_KEY.ioc` 配置相同，原理图网名为 `USER_KEY(PA15)`。主循环每 20 ms 更新 `rmec_samples` 和 `rmec_key_high`。UART 暂未接入。固件不启用 I/D-Cache、MPU、DMA 或 RTOS。

## 链接布局

`stm32h723vg.ld` 依据 ST DS13313 Rev 4 §3.3.2、图 3 和 `stm32h723xx.h` 的区域基址。Flash 自 `0x08000000` 起 1 MiB。设备实际划分为 8 个 128 KiB 扇区。链接器声明固定的 64 KiB ITCM、128 KiB AXI、128 KiB DTCM、两块各 16 KiB D2 SRAM、16 KiB D3 SRAM4 和 4 KiB Backup SRAM。ITCM/AXI 共享的 192 KiB 取决于实板配置，本固件未分配该部分。

`.isr_vector` 位于 `0x08000000`，`.text`/`.rodata` 及 `.data` 初值位于 Flash。链接脚本为 `.ARM.exidx` / `.ARM.extab` 提供位置，当前产物无相应装载内容。运行时 `.data` 和 `.bss` 位于 DTCM，4 KiB 栈为 `0x2001F000–0x2001FFFF`，初始 MSP 为 `0x20020000`，堆大小为零。链接器检查向量对齐、内存区域容量、栈与静态数据不重叠、Flash 装载范围。

| 构建 | Flash payload | `.data` | `.bss` | 栈 | 堆 | 静态 SRAM 含栈 | ELF 入口 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| Debug | 3364 B | 16 B | 20 B | 4096 B | 0 B | 4132 B | `0x080003AD` |
| Release | 3400 B | 16 B | 20 B | 4096 B | 0 B | 4132 B | `0x080003A9` |

工具为 xPack ARM GNU GCC 13.3.1、CMake 4.4.0-rc2 和 Ninja 1.13.2。两个配置均完成 clean rebuild、ELF32 ARM EXEC、符号、段、向量字和 HEX 校验。完整报告位于各 preset 输出目录。Host Debug / CTest 通过。

## 实板与日志

Windows 识别 Horco CMSIS-DAP（`EF1A:74E5`，FW 2.1.0）。xPack OpenOCD `0.12.0+dev-02228-ge5888bda3` 指定 HID 和 VID/PID 后，SWD 在 1000 kHz 连接成功。读到 SWD DPIDR `0x6BA02477`，AP0 ID `0x84770001`，Core 为 Cortex-M7 r1p2，`DBGMCU_IDCODE=0x10016483`。DEV_ID `0x483` 对应 STM32H72x/H73x，OpenOCD 标为 Rev Z。Flash 容量寄存器为 `0x0400` KiB，OpenOCD 也探测为 1 MiB 单 Bank。

`FLASH_OPTSR_CUR=0x0306AAD0`，读保护字段为 `0xAA`。`FLASH_BOOT_CUR=0x1FF00800`，BOOT_ADD0 指向 `0x08000000`，BOOT_ADD1 指向 `0x1FF00000`。Flash 首字包含现用向量，读取旧程序 `PC=0x08000EF2`。`reset halt` 后实际从内部 Flash 的旧向量进入，`PC=0x080025E0`，`MSP=0x24020000`。

新镜像写入涉及完整首扇区 `0x08000000–0x0801FFFF`。250 kHz 下，独立首扇区转储 `sector0-250.bin` 和两次整片读回提取的首扇区逐字节一致。已将 128 KiB 备份的 SHA-256 保存至 `sector0-sha256.txt`。整片备份的两次 250 kHz 读回在擦写范围之外仍有 2 个字节差异，整片一致性为 FAIL。

| 实测 | 状态 | 本地证据（`out/phase04/`） |
| --- | --- | --- |
| CMSIS-DAP、SWD、DAP、芯片组 ID、Flash 容量 | PASS | `dmmc02-probe.log`、`target-read.log` |
| Halt、Reset、启动位置和首扇区备份 | PASS | `reset-and-sector0.log`、`sector0-sha256.txt` |
| ARM GDB，旧固件 Continue / 硬件断点 / 指令单步 | PASS | `arm-gdb-step.log`、`gdb-step-openocd.log`。复位后从 `0x080025E0` 命中 `0x080025E4`，`stepi` 也到达 `0x080025E4` |
| ARM GDB，旧固件寄存器与内存 | PASS | `arm-gdb-step.log`。读出 PC、SP、xPSR 和 Flash 向量表 |
| 板卡与芯片 | PASS | 用户确认目标为 DM-MC02。SWD 的 DEV_ID 识别 STM32H72x/H73x 芯片组，具体料号依据原厂资料。PCB 版本和完整 MCU 丝印未单独核验 |
| 写入、Verify、运行、GPIO 及新固件调试 | PASS | Phase 04.5 实测记录如下 |
| UART、VS Code 调试界面 | NOT TESTED | 本阶段选择 GPIO 输入作为板级验证，Cortex-Debug 配置已准备 |

构建与产物审查见 [开发工作流](../development/workflow.md)。后续 System Core 镜像的受控烧录、调试和运行结果见 [Phase 05.5 验证记录](dmmc02_system_core_verification.md)。

## Phase 04.5 首扇区烧录与运行

用户确认板卡并授权 Bank 0 Sector 0。重新读取 `DBGMCU_IDCODE=0x10016483`、SWD DPIDR `0x6BA02477` 和 1024 KiB Flash。250 kHz 下重新转储首扇区，131072 字节与原备份逐字节一致，SHA-256 为 `2B9EC31EA04E2C4864797DAB7715E222C3ADE6409B8F3E9C83C06F9FC35D00E5`。烧录前同次连接再次用 `verify_image` 验证完整首扇区。

OpenOCD 用 `flash erase_sector 0 0 0` 擦除 `0x08000000–0x0801FFFF`，再用 `flash write_image` 写入审过的 Debug HEX。日志显示写入 3392 字节，其中 28 字节为对齐填充，校验通过的镜像载荷为 3364 字节。烧录后读取 `OPTSR_CUR=0x0306AAD0` 和 `BOOT_CUR=0x1FF00800`，与预检一致。

| 实测 | 证据 |
| --- | --- |
| Reset / Vector | `0x08000000` 读出 `0x20020000` 和 `0x080003AD`。复位 `MSP=0x20020000`，`PC=0x080003AC`，命中 `Reset_Handler`。 |
| Breakpoint / Continue | 依次命中 `main.c:21` 和 `main.c:40`。 |
| Step / 局部变量 | `next` 越过 `HAL_Init()`，`step` 进入 `SystemCoreClockUpdate()`。在 BSP 观察到 `key.Pin=0x8000`、`Mode=0`、`Pull=0`。 |
| Watch / Register / Memory | 读到 `rmec_clock_hz=64000000`、`rmec_startup_status=0`，查看了 PC、SP、xPSR、VTOR 和 DTCM。计数从 0 增至 1，清除断点后自由运行增至 52。 |
| PA15 | 只读 `GPIOA_MODER`、`GPIOA_PUPDR` 和 `GPIOA_IDR`。PA15 为输入、无内部上下拉，采样为 1。 |

完整日志位于 `out/phase045/` 的 `program-sector0.log`、`runtime-gdb.log`、`runtime-openocd.log` 和 `postflight-gdb.log`。结束时目标恢复运行，OpenOCD 会话已关闭。
