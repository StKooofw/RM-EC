# RA-02 第一阶段 · DM-MC02 Flash 异常离线复核

2026-11-29（Asia/Shanghai）。**Host 离线复核 PASS。历史异常根因 UNKNOWN。DM-MC02 新镜像实板验收和 Flash 写入门禁 BLOCKED。** 两个恢复写入会话分别在 CMSIS-DAP 返回计数失配后报 `0x20000074` 读取失败，并在同会话 Verify 前退出。之后的普通镜像整扇区恢复有独立会话证据。最近归档的两笔现场备份均与历史双探针普通镜像一致，当前实物路径只复核到 Horco 对 Sector 0 的只读采集。

## 范围与交付

- 独立工作树 `C:/Users/HP/.codex/worktrees/8126/RM-EC`。开工 `git status --short --branch` 为干净的 detached HEAD，`git rev-parse HEAD` 为 `dec3f19a43d989d71e7ebb23f793b2b6a5302774`。`git worktree list` 同时列出 `H:/rm27/RM-EC` 的 `main` 和 `3e7d` detached 工作树。核对既有本地分支指向同一 SHA 后切换到 `codex/ra-02-flash-offline`。
- 原树 `H:/rm27/RM-EC` 为只读来源。下文 `out/` 原始取证路径均以该树为根。本轮的重放文件只在独立树的 ignored `out/ra02-flash-offline/`。依据项目 `AGENTS.md`、两项项目技能、`docs/development/dmmc02_debug_workflow.md`、`docs/development/dual-board-validation.md`、`docs/architecture/execution-log.md` 与实际配置检查任务边界。接管摘要仅用于找档。未使用 RA-01，实板、串口和调试器操作次数均为 0。
- 本地提交只含本报告。提交 SHA 从 `git rev-parse codex/ra-02-flash-offline` 取，完整 diff 入口为 `git diff dec3f19a43d989d71e7ebb23f793b2b6a5302774 codex/ra-02-flash-offline -- docs/development/ra02-flash-offline-review.md`。

## 1. 擦除态尾部差异与传输日志

归档物证都是 131,072 B。初版 SPI 诊断参考 `out/phase092/candidate/sector0-readback.bin` 的 SHA-256 为 `0dfbe99c0ec6a1b3270e3c872de21d0832a1fe26b1c2e611c9930608da07be59`。09.2 第一次、09.2R R1–R4、09.2V 两笔独立 ST-LINK 采集，以及 09.2W 的三份候选写前备份与其逐字节一致。

| 会话与原始命令 | 原件与完整 SHA-256 | 全部差异（参考 → 实采，XOR） |
|---|---|---|
| 2026-11-25 约 19:15，09.2 `candidate-fixed` 会话先 `reset halt`，同一 OpenOCD 进程两次 Tcl `dump_image <sector0-before-{1,2}.bin> 0x08000000 0x20000`。两次均打印 `OK dumped 131072 bytes`。原件同目录 `openocd-command.json`、`openocd.log`、`monitor.txt`，脚本失败记录 `out/phase092/exercise-fixed.log`。OpenOCD 数值退出码缺档。 | `out/phase092/candidate-fixed/sector0-before-2.bin` `21e6a8a83fc74d5c17c57d735430e341a7bc24f81f5e20203772a59c33514170` | `0x08014B40 FF → F7 XOR 08`，`0x08014B50 FF → EF XOR 10` |
| 09.2R 第五次独立进程 `dump_image out/phase092r/R5.bin 0x08000000 0x20000`。读前后 CPU running，输出完整，退出 0，无该次传输报错。原件 `out/phase092r/R5-command.json`、`R5.cfg`、`R5.log`、`R5.json`。 | `out/phase092r/R5.bin` `9a93d43eff1cb32bdf681bcc7814d3e2a4532bedd433547627bc5b8f5d66674f` | `0x08007FE1 FF → DF XOR 20`，`0x08007FF1 FF → BF XOR 40` |

两批均用 xPack OpenOCD `0.12.0+dev-02228-ge5888bda3-dirty`、Horco FW `2.1.0`、CMSIS-DAP HID VID:PID `EF1A:74E5`、SWD 250 kHz 和 H7 Cortex-M 目标。09.2R 日志有 DPIDR `0x6BA02477`、AP0 IDR `0x84770001`、DBGMCU `0x10016483`（DEV `0x483`，REV `0x1001`）、1024 KiB。四个差异地址都在初版、修正版和普通 HEX 载荷之外。09.2R `windows.cfg/.log` 的 8-bit、32-bit、64 B 窗口，以及 09.2V/W 的独立探针转储均读到参考字节。原始文件和重放可确认间歇性读回不一致。两批的 4 KiB 块相对位置不同，缺少 DAP 包、USB 抓包及物理信号记录，Flash 本体、MEM-AP、探针固件、无线段、USB 和主机队列的故障归属 **UNKNOWN**。

另有显式传输异常。`out/phase073s/rate-125-command.json` 和 `rate-125.cfg/.log` 记录同类 xPack/Horco 以 **125 kHz** 测试 DPIDR 和 Flash 向量窗口，向量输出之后是 `expected 4, got 11` 与 Cortex-M polling 重审查。`out/phase083/observe-retry/openocd.log:72` 记录 **250 kHz** 的 GDB 连接后 `expected 6, got 38` 和 Flash 地址 `0x08000C00` 读取失败。`out/phase063b3/scheduler-retry/openocd.log:123`、`out/phase064d/restore/openocd.log:30` 和 `out/phase064d/normal-runtime/openocd.log:147` 均记录 **250 kHz** 下 `expected 2, got 54` 后 polling 重审查。`out/phase073r/live-read.log:45` 保存 **250 kHz** 窗口读中的 DAP 命令 `0x05`/`0xFF` 失配及 DP 重连失败。这些是传输层异常的旁证。对两个静默差异样本和两次 `0x20000074` 失败，现有日志无法建立共同根因。

## 2. 编程 RAM 读取失败

两份恢复 `.cfg` 都导入 `tools/debug/dmmc02-openocd.cfg`，空置 CPU0 的 `examine-end` 与 `reset-init`，使用 `reset_config none`，关闭 Tcl、Telnet、GDB 端口，选择项目单核单 Bank STM32H7 Cortex-M7 target、CMSIS-DAP HID SWD 250 kHz。两次进程的启动方式见 `out/phase124/board.py:29` 和 `out/release-a/board-a.py` 调用的 `out/phase14/dmmc02-board.py:29`，均为 `C:/Users/HP/Tools/xpack-openocd-0.12.0-7/bin/openocd.exe -s <同套件>/openocd/scripts -f <当次 cfg>`。日志报告相同的 xPack 版本、FW 2.1.0、DPIDR `0x6BA02477`、STM32H72x/73x、M7 r1p2、1024 KiB 单 Bank。脚本的身份条件是 `0x5C001000 == 0x10016483` 及 `0x1FF1E880 == 1024`，实际执行推进到写入。临近只读日志的 CPUID 为 `0x411FC272`。两个写入日志的 AP2 和 CPU0 examination 成功，CPU0 配置指向 AP0。两会话打印相同的 `OPTSR_CUR=0x0306AAD0`、`PRAR_CUR1=SCAR_CUR1=WPSN_CUR1=0xFF`、`BOOT_CUR=0x1FF00800`、`OPTSR2_CUR=0`。所查故障及相关基线会话没有 MCU 96-bit UID 或实板序列号，跨阶段可核对型号、修订、保护、镜像和现场记录，物理个体的 UID 关联 **UNKNOWN**。

| 会话（本地归档末写时间） | 真实命令顺序及错误 | 写后证据 |
|---|---|---|
| Phase 12.4，2026-11-27 21:56:15。`out/phase124/restore-program.cfg/.log/.exit` | `halt 1500`（PC `0x08001F02`，PSP `0x20000230`）、`poll off`、探测 Bank 0、校验写前候选整扇区、`flash erase_sector 0 0 0`、`flash write_image out/phase124/build/dmmc02-rtos-debug/rmec_dmmc02_rtos.hex 0 ihex`。日志 35–39 行为 24 B 写对齐、`expected 4, got 54`、再次显示 DPIDR、读 `0x20000074` 失败、写命令报错。脚本第 27 行异常，退出 1，恢复后的 Verify 未到达。 | `restore-before-{1,2}.*` 与 VL53L0X 候选整扇区一致。`horco-recovery-inspect-{1,2}.*` 和独立复位后的 `normal-postreset.*` 均匹配普通基线，`normal-runtime-closeout.*` 记录正常运行。 |
| Release A，2026-11-28 01:18:56。`out/release-a/h-restored.cfg/.log/.exit` | `reset halt`（PC `0x080005F4`，MSP `0x20020000`）、探测 Bank 0、校验写前候选整扇区、`flash erase_sector 0 0 0`、`flash write_image out/release-a/h-restore-payload.bin 0x08000000 bin`。随后同样的 24 B 对齐和错误序列。脚本第 23 行异常，退出 1，恢复后的 Verify 未到达。`board-a.log:71` 是同会话输出的转录。 | `h-restore-before-{1,2}.*` 与 Release A 候选整扇区一致。`h-recovery-inspect-{1,2}.*` 及复位后 `h-recovery-postreset.*` 匹配普通基线，`h-normal-runtime-{1,2}.log` 记录运行。 |

两次烧录输入分别为 HEX 和 BIN，复算得到相同的 8,296 B 恢复载荷。Phase 12.4 写前 VL53L0X 扇区 SHA-256 为 `5e7695a83070c166e4641da9b90deb53b22548f4d3c75939326b0d1cdb57ea4a`。Release A 写前候选扇区 SHA-256 为 `d2c9c72a83e852b42de482eebd08e41f3f1282580c804a601469d9e115137948`。两组已实采的 131,072 B 写前样本各与对应候选预期零差异。前置 Verify 及擦除命令均排在已到达的 `flash write_image` 之前，两次日志的简洁模式没有保留这两个成功返回的详细耗时。错误所标的 `0x08000000` 是 Flash 写调用报告的目标起始地址，故障时已编程的字数 **UNKNOWN**。后续整扇区及复位后的证据确认恢复结果。同阶段的 `out/phase124/component-program.cfg/.log/.exit` 在 `reset halt` 后、`flash probe` 之前出现 `expected 2, got 54` 和 polling 重审查。随后该会话达到 `PROGRAM_VERIFIED` 并退出 0，独立整扇区也与候选一致。这是 polling 路径出现同一返回计数的直接证据。

**最窄可确认边界。** 写命令内的一次 H7 调试目标 RAM 读取失败，时间上紧接 CMSIS-DAP 计数检查。归档 `out/phase092r/openocd-cmsis_dap.c:942` 的处理分支在响应校验通过至计数检查时，用待处理请求计数比对响应计数字段，失配即取消队列并返回失败。此处的 `54` 是主机解码结果。日志没有原始 DAP 响应、请求类型、USB 帧或 SWD 波形。`0x20000074` 的日志粒度不足以确认具体调用、算法是否已结束或哪一段产生异常响应。

**工作区选择与实测证据缺口。** 随 `-s` 使用的本机 `openocd/scripts/target/stm32h7x.cfg:54` 和 `:88` 默认 CPU0 物理工作区 `0x20000000`，长度 `0x10000`，`-work-area-backup 0`。项目配置及两个失败 `.cfg` 均无此项覆盖。当前安装脚本 SHA-256 `7af442b5e64edd9dc864228d24bcce5c5afa4bdc894af862fc8438fafc81a3ae`，当前 `openocd.exe` SHA-256 `10567f01d37c66a0975537960d66e61f7b4e2a17eb2c9637e2c2cbc569f70c79`。历史进程未记录这两个文件的哈希。

归档 `out/phase092r/openocd-stm32h7x.c:551` 可见 loader 和 FIFO 依次分配，`openocd-target.c:940` 定义 FIFO 写指针、读指针和数据区的布局，分配逻辑在 `:1980`。从上游所报修订 `e5888bda3` 的 `contrib/loaders/flash/stm32/stm32h7x.inc` 得到 108 B，在当前 xPack 可执行文件中只命中一次，文件偏移 `4267360`，且 PE 中引用该数组的调用点给出长度 `0x6C`。按工作区从基址顺序分配和上游 4 B 对齐推演，loader 起于 `0x20000000`，写指针在 `0x2000006C`，读指针在 `0x20000070`，FIFO 数据起点为 `0x20000074`。实际失败会话的分配基址、地址对应字段及调用点依旧 **UNKNOWN**。旧日志无 allocator 调试输出，无 `failed to get read pointer` 文本，无 RAM/DAP 序列。仅凭 `0x20000074` 不能把失败归入 FIFO 读指针，也不能诊断 DTCM 硬件故障。完整 H7 target 的写入及部分 Verify 会使用目标算法工作区。`tools/debug/read-sector.cfg` 的 AP0 `mem_ap` 和 09.2V 的专用只读脚本没有配置目标程序工作区。

## 3. 普通恢复镜像、近期基线与 09.2V/W

| 归档基线 | 有效载荷及完整 Sector 0 SHA-256 | 独立性和适用范围 |
|---|---|---|
| 普通 RTOS Debug | HEX 23,403 B，SHA-256 `ea32d49c292a9c9d0418bf8e4aa71cc3ee9095e524463019acea25d6e63f8b73`。8,296 B 有效地址 `0x08000000–0x08002067`。裸载荷 SHA-256 `300adebbac1db37e7a61c3c4f083cea881d19218a6855c3e6d509d193eaff54c`。完整 `0x08000000–0x0801FFFF`，131,072 B，SHA-256 `5e141bdeb51c463b441a63bec420aef7aa444d4b4328ea4498e1ef57d166f0ec`。`0x08002068–0x0801FFFF` 共 122,776 B，逐字节为 `FF`。 | Phase 07.3T 与 Phase 12.4 归档普通 HEX 重建一致。`out/release-a/h-restore-payload.bin` 与 `out/device-closeout/h-baseline-elf.bin` 同裸载荷。尾部预期由 09.2W 两探针全扇区和之后的实采共同支持。Sector 1–7 的内容及恢复完整性 **UNKNOWN**。 |
| 09.2 初版 SPI | `out/phase092v/initial-build-archive/initial-relinked.hex`，33,430 B，SHA-256 `9feed7feb51e9b4f433b878f88dcf0b40ae2c995a7c26b8374ff72dd7dfe163c`。11,860 B，`0x08000000–0x08002E53`。完整扇区 `0dfbe99c0ec6a1b3270e3c872de21d0832a1fe26b1c2e611c9930608da07be59`，比普通基线差 10,720 B。 | 09.2V `out/phase092v/stlink-sector0-0{1,2}.cfg/.log/.json/.bin` 分别启动进程，在 C 板预检后，以有线 ST-LINK/V2 `V2J46S7`、`st-link` 驱动、SWD 240 kHz、无复位 AP0 `mem_ap` 读取。两份都匹配初版和历史 Horco。DHCSR `0x01010001`、双时基推进、Fault 为零。探针、布线、适配器独立，共用 OpenOCD 核心及目标 SWD/DAP/AP。覆盖当时初版的只读路径。 |
| 09.2W 修正版 SPI | `out/phase092s/candidate-build/rmec_dmmc02_rtos_spi.hex`，33,430 B，SHA-256 `b1f65cff2352c59c5fddd8a6d08df95aa75728acd1ba78e6a2b1443978ee16b4`。11,860 B，`0x08000000–0x08002E53`。完整扇区 `fa1aa684777f8e9d2ac5ed703d5eb07b5d7a99f02d358cec436e473f2a29db54`。 | 09.2W Horco 250 kHz 先核对跨探针备份，再分别限定擦除 Sector 0、写修正版和恢复普通镜像。`out/phase092w/{candidate,restore}/` 的 `openocd-command.json`、`flash-requests.log`、`*.json`、`postwrite-horco.bin` 记录进程退出 0、候选编程 11,872 B／Verify 11,860 B、普通镜像编程 8,320 B／Verify 8,296 B。`candidate-stlink.*`、`restore-stlink.*` 提供独立整扇区对照，后者记录恢复启动和双时基。验证的是 2026-11-25 的两次 Horco 编程及 ST-LINK 读回。ST-LINK 编程 **NOT TESTED**。 |

普通镜像组共复算 20 份完整扇区，含预期构造和多阶段实采，长度都为 131,072 B 且逐字节零差异。直接来源如下。

- `out/phase092w/restore-stlink.bin`、`restore/postwrite-horco.bin`；`out/phase102/restore-runtime/independent-readback.bin`；`out/phase124/initial-readonly.bin`、`dmmc02-rtos-debug-expected.bin`、`horco-recovery-inspect-{1,2}.bin`、`normal-postreset.bin`；`out/release-a/h-before-{1,2}.bin`、`h-recovery-inspect-{1,2}.bin`、`h-recovery-postreset.bin`。
- `out/device-closeout/h-current.cfg/.log/.exit/.bin` 及 `h-live-{1,2}.log` 记录普通镜像 Horco 只读。`out/dual-board-20261128/mc02-horco-{1,2,final}.bin` 及 `mc02-horco-{1,2}.log`、`mc02-final-read.log` 为三笔普通镜像只读。`out/dual-board-live-20261128-232222/mc02-horco.*` 为另外一笔，`mc02-runtime-{1,2}.log` 支持当时普通固件正常运行。
- 最新归档 `out/takeover-20261129/mc02-s0-{a,b}.{log,exit,bin}` 为独立会话及输出，分别完成于 2026-11-29 01:34:45、01:34:59，两次退出 0，含 `READ_COMPLETE 08000000 131072`，用 Horco 250 kHz AP0 `mem_ap`。实际命令的参数由日志头和 `tools/debug/read-sector.cfg` 交叉定位，为 `BOARD=dmmc02`、`PROBE=horco`、`SECTOR=0`、分别指定输出后调用 `dump_image`。该环节未找到单独 argv 清单。`mc02-runtime-{1,2}.log` 记录 HAL `0x7ACE34 → 0x7ACEB6`、RTOS `0x7ACE37 → 0x7ACEB9`、CFSR/HFSR 都为 0。两次实采共用同一 Horco 和 SWD 物理路径。同期 `c-s0.log` 的 `V2J29S7`/240 kHz 是 Board C，DPIDR `0x2BA01477`、DBGMCU `0x100F6413`。截至这些归档，当前普通镜像仍缺独立探针实采及当前编程链专项复核。

## 4. 当前候选 HEX 覆盖

使用项目 `tools/debug/firmware_evidence.py` 验证记录长度、校验和、EOF、重叠及地址范围，直接按有效地址与普通原件对比。复算了接管的 6 个 `out/takeover-20261129/dmmc02-*-from-elf.hex` 和上轮 10 个 `out/dual-board-20261128/build/*/rmec_dmmc02_*.hex`，其中 Robot 两版及 BMI088 Debug 与接管副本的 HEX SHA-256 相同。下表首址均为 `0x08000000`，各镜像仅涉及 Sector 0。载荷差字节按 HEX 实际地址统计。区间内的洞仅作覆盖记录，候选写后真实值留待实际擦除、写对齐与读回核验。四个历史尾部异常地址也在这些候选的有效地址之外。

| 候选 | 闭区间末址 | 有效载荷 B | 地址区间数 | 与普通基线的载荷差 B |
|---|---:|---:|---:|---:|
| 裸机 Debug / Release | `0x08000FC3` / `0x08001017` | 4,036 / 4,120 | 1 / 1 | 3,548 / 3,624 |
| 正式 Robot Debug / Release | `0x08005B63` / `0x08007097` | 23,393 / 28,817 | 2 / 3 | 22,114 / 27,643 |
| BMI088 Debug / Release | `0x08004053` / `0x08004477` | 16,468 / 17,528 | 1 / 1 | 15,337 / 16,636 |
| 普通 RTOS Release | `0x08002E4B` | 11,852 | 1 | 10,999 |
| CAN 台架 Debug / Release | `0x08003D2B` / `0x080043BB` | 15,660 / 17,336 | 1 / 2 | 14,481 / 16,217 |
| RS485 Observe Debug / Release | `0x080013CB` / `0x0800153B` | 5,068 / 5,436 | 1 / 1 | 4,536 / 4,871 |
| RS485 Echo Debug / Release | `0x080014AB` / `0x0800161F` | 5,291 / 5,663 | 2 / 2 | 4,760 / 5,080 |

Robot Debug 的洞为 `0x08005AA5–0x08005AA7`。Robot Release 为 `0x080002CC–0x080002CF` 和 `0x08006FD9–0x08006FDB`。CAN 台架 Release 为 `0x080002CC–0x080002CF`，RS485 Echo Debug 和 Release 分别在 `0x08001497`、`0x0800160B`。候选完整范围及 SHA-256 保留在独立树的 `out/ra02-flash-offline/replay.json` 和原归档的 `*-image.json`。接管的 Robot Debug / Release HEX SHA-256 分别为 `e2107d52bae7e60dbcebfd0ad7901c9281d3056e42ac8d185668ac5ca3aec7c5`、`97233093effcc89dbf3fd329db3ab181a5ee9ab2df25474d04d0d0a90be1b563`。

## 5. 本轮验证和门禁所需证据

- **Host PASS。** 在独立树执行 `python -B -m unittest tools.team.test_firmware_evidence -v`，3/3 通过。使用 `python -B tools/debug/firmware_evidence.py compare-sector dmmc02 <参考> <读回...>` 验证普通镜像组退出 0，已知异常组退出 1，输出为 `cli-normal.json` 和 `cli-anomaly.json`。`python -B out/ra02-flash-offline/replay.py` 重放两份错误日志、复算原始 BIN、校验四个异常地址、核对 HEX 载荷及工作区 loader。`out/phase092t/B8.log:49` 中 `User : … handle_echo(): DATA0` 的旧行首解析得到 0 条。用 `out/phase092t/isolate.py:58` 的规则重放得到 64 B，与已存 `B8-csw-0.bin` 和初版 `0x08007FE0–0x0800801F` 一致，SHA-256 `8667e718294e9e0df1d30600ba3eeb201f764aad2dad72748643e4a285e1d1f7`。B8 是 `read_memory 0x08007FE0 8 64` 的文本解析。两份异常 BIN 由 OpenOCD `dump_image` 直接写文件，均未经过 B8 文本解析器。
- **ARM 构建／远端 CI／实板 NOT TESTED（本轮）。** 候选 HEX 为历史构建归档。接管的 `host-ctest.log` 为 89/89，`ci-runs.json`、`ci-jobs.json`、`ci-host-failed.log` 记录起点提交的历史运行 `46166471010`，ARM jobs 成功，Host 因既有 clang-format 检查失败。实板仅引用上述 09.2V/W、恢复和近期 Horco 归档。
- **剩余离线项。** 若能补到两次出错时刻的 OpenOCD `-d3`/`-d4` 调试日志、实际二进制及脚本指纹或抓包，先离线关联 allocator、loader/FIFO 指针、读请求和 DAP 响应。现有日志可校验错误顺序、几何和写后状态。实际分配与响应来源需要新增证据，继续重算相同文件不会填补。
- **现场第一步按只读授权执行。** 在现有接线记录下，结束旧会话，仅接一只探针。用可用的独立有线 ST-LINK 预检，若需借用 `V2J29S7`，先记录 C 板原接线并安排换接，核对当前固件支持、安全接入、SWCLK/SWDIO/GND、目标参考电压及无暂停配置。按 09.2V 的 AP0 `mem_ap` 路径，从同一当前普通镜像独立采集两次完整 Sector 0，并与可信原件和最新 Horco 结果逐字节比对。留存实际工具及 FW、接线、时钟、DP/AP、DBGMCU、可读 UID、容量、保护、DHCSR、双时基、Fault、退出码与原始文件。任一差异、身份变化或传输报错即止于只读复核。历史 `V2J46S7` 成功记录可用于配置验证，现场可用性以实查为准。
- **编程路径另行资格验证。** 拿到独立只读一致性后，优先在同型号备用或可牺牲的目标上，经该阶段授权，记录单变量比较的实际工作区分配与 `0x20000074` 对应访问。固定工具版本、镜像及目标状态，取带时间的 allocator、loader/FIFO 阶段、CMSIS-DAP 请求/响应、错误后状态。目标算法及工作区写入可改变程序 RAM，安排在具备复位、暂停或写 RAM 权限的环境。若需要验证备用 writer 的编程覆盖，先在受控板上验证限定扇区的写、载荷 Verify、完整读回和恢复。只读合格本身只支持读取路径与当前镜像。
- **放行与恢复条件。** 当前 **BLOCKED**。现场独立复核、当前编程路径资格及阶段写入授权齐备后再审查。拟写入范围须按锁定的候选 HEX 单独确认。每个受影响扇区须有两次新的独立完整读取，匹配可信预期和实际尾部，锁定完整原件、恢复载荷及哈希。本次普通镜像的可核定恢复范围是 Bank 0 Sector 0。若写入、Verify 或读回报错，先结束候选流程，留存日志及现场字节，复核目标身份、保护、链路和实际受影响扇区。只有在恢复范围明确且获得恢复授权时才用已核准镜像。恢复验收应含载荷 Verify 的实际范围、另一会话的完整扇区读回、复位后的固件身份、时基和 Fault。维持项目对 Mass Erase、Option Bytes、Boot、RDP、WRP、PCROP 修改的禁止规则。
## 2026-12-10 当前 Issue #18 门禁说明

本报告中的状态和现场条件是 2026-11-29 离线复核快照。Issue #18 于 2026-12-04 采用 Horco 单工具路径，取消额外独立有线探针的强制前置条件。因此，本报告所述“独立路径 NOT TESTED / BLOCKED”仅是当时的历史判断，不再阻止 DM-MC02 其他工作，也不再作为新镜像写入的准入条件。

Issue #18 已于 2026-12-10 关闭。历史备份、只读转储、恢复镜像和哈希继续保留为审计证据。后续 MC02 写入按项目正常 Horco 操作流程，针对每次候选核对目标身份、供电和保护、执行器隔离、每个涉写扇区的两次独立会话完整读回、可信基线及锁定的恢复镜像与完整预期。历史 3.29 V 与历史 S0/S1 读回应归档证据，不能替代当次状态核验。传输或字节异常时停止受影响的该次操作并保留证据。额外独立探针不是常规前置条件，只在 Horco 不可用、操作不兼容或需要备用链路诊断时选用并记录原因。MC02 Topic/Daemon Debug/Release 已于本日完成实板试次，结果见[集中硬件验收](HARDWARE_ACCEPTANCE.md#2026-12-10-mc02-topicdaemon-debugrelease-实板试次)。
