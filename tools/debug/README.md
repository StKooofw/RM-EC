# 板端调试与烧录探针

Horco CMSIS-DAP 是 Board C、DM-MC02 及后续板卡的默认烧录器和调试器。ST-LINK 用于 Horco 不可用、操作不兼容或需要备用链路的场景。记录使用原因和实际探针。后续板卡按其 MCU、接线和已验证参数选择 OpenOCD target。

## 默认入口

- Board C 与 DM-MC02 的 VS Code Cortex-Debug 和 OpenOCD TCP 配置默认选择 Horco HID，SWD 250 kHz。环境变量 `RMEC_BOARD_C_PROBE_SERIAL` 和 `RMEC_DMMC02_PROBE_SERIAL` 用于绑定各板的 Horco USB 序列号。即使只有一只 Horco 也要绑定。未指定或只含空白时，配置在连接前退出。启动 VS Code 前设置对应环境变量。单次命令可在载入配置前用 `-c 'set PROBE_SERIAL {序列号}'` 覆盖。串口编号用于串行采集，SWD 使用对应 USB 父设备的序列号。
- TCP 调试入口分别监听本机 Board C 的 3341 和 DM-MC02 的 3342。手动 GDB 客户端也要选对应端口。确认服务器成功启动且属于目标板后再附加，端口占用时不要连接已有的未知服务器。每只探针同时只运行一个会话。
- VS Code 中的三个 OpenOCD TCP 附加入口均不自动复位或继续执行。连接时要求调试器保持暂停（stopAtConnect），检查目标状态后按需手动继续。需要保持任务连续运行时使用 MEM-AP 只读采样。
- 启动前核实目标供电、接线与执行器隔离。调试时使用与板上镜像匹配的 ELF。命令行从仓库根启动并加 `-s .`，VS Code 入口已设置搜索路径。
- `read-sector.cfg` 默认使用 Horco。两板均须显式传入已核实的 `PROBE_SERIAL` 或设置对应板卡的序列号环境变量。缺失或空白时，脚本在连接前退出。脚本使用 MEM-AP 读取身份、保护与整扇区。Flash 擦除、写入、Verify、回退及 MC02 #18 单独按[双板验收流程](../../docs/development/dual-board-validation.md)执行。
- `dmmc02-runtime-snapshot.cfg` 在禁用目标工作区的会话中读取核心状态。需要确认 Flash 时，先用 `read-sector.cfg` 读取并在主机比较，避免目标 CRC 程序覆盖运行态 RAM。

## 备用 ST-LINK

在配置之前传入 `-c 'set PROBE stlink'` 和 `-c 'set PROBE_REASON {实际原因}'`，原因会写入 OpenOCD 日志。需要按 USB 序列号绑定 ST-LINK 时另传 `PROBE_SERIAL`。同一时刻每个目标只连接一只探针。

硬件验收按[实板记录模板](../../tests/hardware/README.md)保存固件 SHA、目标、探针及现场日志。分别记录实际运行、工具 Verify 和整扇区读回的覆盖范围。
