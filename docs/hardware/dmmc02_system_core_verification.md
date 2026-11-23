# Phase 05.5 · DM-MC02 System Core 实板验证

本页汇总 Phase 05.5 的实际日志。Phase 05.6 核对该证据并重新执行软件回归。证据目录 `out/phase055/` 由 Git 忽略，原始 Flash 备份、调试记录和二进制保存在本地。

## 镜像与目标

DM-MC02 的原厂料号为 STM32H723VGT6。实板经 Horco CMSIS-DAP FW 2.1.0、250 kHz SWD 读到 DPIDR `0x6BA02477`、`DBGMCU_IDCODE=0x10016483`、单 Bank 1 MiB Flash。OpenOCD 将目标识别为 STM32H72x/H73x Rev Z。

- Debug HEX SHA-256 为 `E9AC2E6212D3F8EE332855FD484A366F2C21C43E8B6D4CB55ED92D4BF4B25751`。装载地址为 `0x08000000–0x08000F33`，共 3892 字节。向量表的 MSP 为 `0x20020000`，复位向量为 `0x080003F5`。
- 擦写前读取 131072 字节的 Sector 0，与 Phase 04.5 镜像及擦除态填充重建的扇区逐字节一致。备份 SHA-256 为 `CD56037CE40632F044DB65C65924489E6FECA381B524B72781B1EB46BBF3219B`。
- 受控烧录只擦除 Bank 0 Sector 0，即 `0x08000000–0x0801FFFF`。OpenOCD 写入 3904 字节，包含 12 字节对齐填充，3892 字节镜像载荷全部通过 Verify。烧录后 `OPTSR_CUR` 和 `BOOT_CUR` 与预检一致。

## 实测结论

| 范围 | 结果 | 本地证据 |
| --- | --- | --- |
| 启动与生命周期 | PASS。复位 PC `0x080003F4`。GDB 命中 `main`，依次观察 `RESET → INITIALIZING → PLATFORM_READY → BOARD_READY → READY → RUNNING`。Platform、Board、System Init 和 System Start 均返回 `RMEC_OK`。 | `lifecycle-gdb.log` |
| 重复初始化 | PASS。运行态再次调用 Init 返回 `RMEC_ERROR_BUSY`，状态仍为 `RUNNING`，错误槽仍为空。 | `board-duplicate-gdb.log` |
| Error、Trap、复位恢复 | PASS。通过 GDB 替换 Board Init 返回值，记录 `RMEC_ERROR_TIMEOUT`、`BOARD`、`FATAL`、0 ms 有效时间戳，状态为 `ERROR`。执行 `UDF` 后 `CFSR=0x00010000`，记录保留。复位恢复 `RUNNING`。 | `error-path-gdb.log` |
| Tick Progression | PASS。目标未停机的主机窗口为 1000.238 ms 和 9999.844 ms，对应 1001 和 10014 tick。Tick Accuracy 为 **NOT VERIFIED**，SWD 端点估计不确定度约 7.5 ms，未做独立时钟校准。 | `free-run-summary.txt` |
| Delay 10 / 100 / 500 ms | PASS。调用期间 CPU 自由运行，返回前后分别相差 11、101、501 个 HAL tick。独立墙钟延时精度未验证。 | `delay-gdb.log` |
| PA15 Input | PASS。输入、无内部上下拉。Board API 与 `IDR[15]` 同为 1，625 次轮询均为高。约 10 秒观测窗内应用计数增加 477 次，平均约 20.96 ms/次。Physical Press / Release 为 **NOT TESTED**。 | `lifecycle-gdb.log`、`board-duplicate-gdb.log`、`free-run-summary.txt` |
| 自由运行 | PASS。调试会话关闭前以只读方式确认向量匹配、CPU 仍在运行，应用计数及 HAL tick 持续增长。 | `final-runtime.txt` |

实板证据适用于上述 Debug 镜像。`rmec_system_get_state` 和 `rmec_system_is_ready` 由主机测试覆盖，并在实板通过直接读取状态字段观察生命周期。这两个 API 的 ARM 直接执行为 NOT TESTED。Release 完成构建与静态审查，板上运行 Release 为 NOT TESTED。
