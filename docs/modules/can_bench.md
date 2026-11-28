# 双板 Classic CAN 电机台架

| 板卡 | 资源 | 1 Mbit/s 定时 |
|---|---|---|
| Board C | CAN1 bxCAN，PD0 RX／PD1 TX，AF9。原厂 CAN1 接口接板上收发器，当前资料未核定料号 | APB1 42 MHz，分频 3，1+10+3 TQ |
| DM-MC02 | FDCAN1 Classic，PD0 RX／PD1 TX，AF9。原理图显示板上 U1 收发器连接 CAN1_H/L、P2，并有 120 Ω 支路。实板终端装配待确认 | 24 MHz HSE 专供 FDCAN，分频 1，1+17+6 TQ。系统时钟仍用 HSI |

Board C 固定原厂版本 `59d12b1adcd321dbf1f9e9166aef5eb95ab657bf`，`14.CAN/Src/can.c` 提供复用和 bxCAN 时间参数，`20.standard_robot/application/CAN_receive.c` 提供 0x201–0x204 反馈与 0x200 电流分组证据。DM-MC02 固定版本 `0ad8a919495c6da38f36b9352ca1118e490ef4c2`，`CtrBoard-H7_CAN/Core/Src/fdcan.c` 和 `CtrBoard-H7_V1.0-240124.pdf` 核对 Classic 模式、AF 和收发器。采用板上 24 MHz HSE 为当前时钟树提供 CAN 内核时钟。跃鹿参考 `c1394f37123a36f58a02cf3ddc60db69725bbd35` 的 `bsp/can/bsp_can.c` 与 `modules/motor/DJImotor/dji_motor.c` 用于核对按 ID 分发与分组命令，本实现使用四个静态槽位和单任务轮询。

```powershell
cmake -P tools/setup/board-c-deps.cmake
cmake -P tools/setup/dmmc02-deps.cmake
cmake -P tools/setup/dmmc02-freertos.cmake
cmake --preset f407-can-bench-debug
cmake --build --preset f407-can-bench-debug
cmake --preset dmmc02-can-bench-debug
cmake --build --preset dmmc02-can-bench-debug
```

两个 preset 默认静默监听。调试器观察 `rmec_can_bench_diag` 的启动状态、收到的有效反馈数、各电机反馈与新鲜度。先在已确认的 1 Mbit/s 隔离台架验证已供电 C620 的 ID、终端与反馈。需要电机闭环时，使用独立构建目录和 `-DRMEC_CAN_BENCH_ACTIVE=ON`。主动镜像启动时目标全零，正常模式会发送零电流帧。先确认反馈有效，再设置 `target_rpm` 并置 `armed=1`。任务对每个电机独立计算，目标限于 ±300 rpm，输出限于 ±2000 命令单位。四个命令槽均属于专用台架。反馈年龄达到 50 ms 时撤销使能、清 PID、取消排队发送并尝试发送零电流组帧。链路不可用时实物停车仍取决于控制器的失联行为，需台架验收。

Board C Debug 台架镜像跨出 Sector 0。台架刷写应采用能放入单扇区的镜像，或为所有涉及扇区另行完成备份门禁。

## 多电机反馈与掉线定位

每条 CAN 总线持有一个静态 `rmec_dji_bank_t`。槽位 0–7 对应电机 ID 1–8，反馈 ID 为 `0x201`–`0x208`。台架在 `rmec_can_bench_diag.feedback.slots` 发布逐路状态、最后反馈时间、状态变更时间、超时及恢复次数。`rejected` 计入软件收到的无效或无关帧。台架的四路 PID 继续消费 ID 1–4。ID 5–8 可独立观测。

轮询先更新超时，再处理接收帧。首个有效帧将槽位置为 ONLINE。50 ms 无有效帧后置为 TIMED_OUT。失效样本保留用于诊断，损坏帧不会刷新时间。新有效帧恢复遥测。目标电机即便在同一轮收到恢复帧，台架仍撤销使能并清除 PID，之后须显式重新使能。

发送辅助函数支持 ID 1–4 的 `0x200` 和 ID 5–8 的 `0x1FF`。同组各槽可指定 C620 或 C610，分别限幅至 ±16384 或 ±10000 命令单位。C610 槽位的温度字段置零。当前台架只发送第一组。协议对照跃鹿固定版本 `c1394f37123a36f58a02cf3ddc60db69725bbd35` 的 `modules/motor/DJImotor/dji_motor.c` 和 `dji_motor.md`。

<a id="can-rx-freshness"></a>

## 正式 Robot、DJI 台架与达妙监听的接收时效

Board C 的 bxCAN FIFO0 深度为 3，使用 `FOVR0` 检测溢出。DM-MC02 的 FDCAN FIFO0 配置为 8 项，使用 `RF0L` 检测消息丢失。接收端还检查 bus-off，并在读取帧期间检查新出现的故障。普通 DJI 筛选与达妙精确 ID 筛选均使用各自现有的 CAN 端口。

正式 Robot、DJI 台架和达妙监听共用有界采集规则。每轮最多接受 8 帧，并额外检查一次 FIFO 是否为空。启动、故障、达到采集时限或未能在预算内读空都会隔离该轮积压。首次读空建立边界，该轮丢弃的帧无法恢复在线。后续批次的反馈时标取前一轮读空前的任务时刻，作为硬件入队的保守下界。正式 Robot 和 DJI 台架使用 50 ms，达妙使用实例的反馈超时配置。毫秒差以 `uint32_t` 计算。接收时标的精度限于任务轮次，编码器逐帧到达间隔与设备发送时刻仍需独立采证。

已使能的 Robot 撤销使能后会取消旧发送请求并重试对所有配置组入队零命令。`BUSY` 保留该组待发送状态，恢复期间收到的使能请求会清除。可信反馈恢复且各组完成零命令入队后仍需显式重新使能。CAN 入队完成和设备实际停止分别验收。

FIFO 深度仍限制有效处理速率。连续满载时若达不到读空边界，软件保持离线。现场帧率、任务抖动和实际 bus-off 恢复待实测。
