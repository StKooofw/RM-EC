# 集中硬件验收

## 2027-01-02 MC02 高速 UART 板间实测

[#14](https://github.com/StKooofw/RM-EC/issues/14) · Board C USART6 PG14 → DM-MC02 P10 USART1 PA10，交叉接线、共地，921600 8N1。供电稳定，执行器和负载隔离。两只 Horco HID 2.1.0 按板串行使用，xPack OpenOCD 0.12.0+dev-02228-ge5888bda3-dirty，SWD 250 kHz。板端从 Flash 运行。发送端基于 `48e23f1e7d71a0311d18eca19d85116cc35f88fb` 加外置回放源，源文件 SHA-256 `bc691949ef03eb25a33050b2ffab2be02ce767e126e47cda015b8861062d47ce`，HEX `f244e89d4f91a8c5535a5ecb8758d6388a49d800476d4db7563b0f2b5da44b47`。发送禁用输出的 0x0201 定序帧，每窗 251345 帧、5529590 字节。未连接真实裁判、遥控器或独立采样仪。

### a10bbbe 高速接收与溢出恢复

沿用本节双板、供电、Horco、发送端和接线。接收端 [a10bbbe9a5c39d527d26bbfd84e09d2e699975c5](https://github.com/StKooofw/RM-EC/commit/a10bbbe9a5c39d527d26bbfd84e09d2e699975c5) 使用 RA-03g 诊断任务，以 3 ms 周期运行正式接收路径并统计字节与帧。每次部署只涉及 S0，两遍 128 KiB 备份一致，Verify 和写后独立完整读回匹配。下表每行对应一窗，计时取发送板本地时钟。

| 配置和窗口 | 发送 ms | 接收 DATA / 已知丢弃 B | 有效状态帧 | 窗末累计 FNV-1a | 新增触限 |
|---|---:|---:|---:|---|---:|
| Release 首窗 | 59903 | 5529590 / 0 | 251345 | `4966f00f` | 0 |
| Release 暂停消费 | 59904 | 5523958 / 5632 | 251083 | `43e00fa1` | 1 |
| Release 恢复窗 | 59904 | 5529590 / 0 | 251345 | `a5cc44a3` | 1 |

**Release · PARTIAL**。HEX SHA-256 `234e1f9c67ef409c8d99b7b1d39a3fddf3e474e1b15e648843b564538498b6bb`。首窗水位 216。保持 RX 中断，板端 106201–106261 ms 暂停消费，水位到 511，发生 11 次溢出。每次丢弃 511 个排队字节及 1 个新字节，合并为 1 个 GAP，接收代次从 1 变为 12。119 个过期字节已计入 DATA。独立复核对照了四次原始快照和发送镜像字节，摘要编号 `hpr`，汇总 SHA-256 `ec64b9af867aa93cfc545261d83d577b1b9c0f86a92c32fc7ddf7554144b90af`。

首窗与恢复窗的字节数、帧数和续算哈希都匹配，无新增 GAP、过期、已知或未知丢失。三窗均无拒帧、奇偶、帧格式、噪声或硬件过载计数。恢复窗读满一次 384 字节预算，未满足零触限要求。RA-03g 替换控制任务，不运行生产提交检查。末窗采样时已排空，无法推断触限当周期是否留有软件队列或 FIFO 尾部。未接独立仪器，线速和实际位间隔仍为 NOT TESTED。

**Debug · 诊断接收与溢出恢复分项通过**。HEX SHA-256 `dc9fc083bfe910ec7a9737a163f4e5adfd0b5cda4f895af37c6c5738f1705815`。三窗发送方各计 59904 ms。正常和恢复窗各收齐 5529590 字节、251345 帧，累计 FNV-1a 分别为 `4966f00f` 和 `a5cc44a3`，均无新增丢弃、GAP、拒帧或触限。首窗水位 216。接收时基 106574–106634 ms 暂停消费，11 次溢出合并为 1 个 GAP，已知丢弃 5632 字节。其余 5523958 字节中含 155 个过期字节，接受 251081 帧，累计哈希 `43e00fa1`，该窗口触限 2 次。私有实测编号 `hpd`，三窗汇总 SHA-256 `e7ef6a5b17f8c09ecfd1b4d7732802bd22958f19e34364f23aa0523032838357`。

### a10bbbe 真实帧错误与新流恢复

两板使用本节所列固件和接线。发送板空闲后单次发送 BREAK，保持接收板运行。以下时间和帧数来自板端，无独立波形。各次故障都只增加 1 个 framing 事件、1 个 GAP、1 个已知丢弃，接收代次加 1。端口维持 RUNNING，运行代次保持 1。故障期间没有新增 DATA、有效帧或哈希变化。恢复流按发送端 ELF 中的定序字节继续计算 FNV-1a，结果与板端一致。

| 接收配置 | 错误时刻，接收板 ms | 未知损失事件增量 | 恢复发送 ms | 收到字节 / 有效帧 | 故障前 → 恢复后累计哈希 | 新增触限 |
|---|---:|---:|---:|---:|---|---:|
| 921600 Debug | 605394 | 1 | 59904 | 5529590 / 251345 | `a5cc44a3` → `2968b80d` | 1 |
| 115200 Release | 250899 | 0 | 61098 | 704000 / 32000 | `d71d739f` → `a31e949f` | 0 |
| 115200 Debug | 253514 | 0 | 61097 | 704000 / 32000 | `80c9e5e7` → `6b5cb1e7` | 0 |

三次恢复流均无新增丢弃或 GAP。高速 FIFO 路径在错误时另记未知损失事件，无法推算额外丢字节数。高速 Debug 恢复流读满一次预算，处理余量仍为 **PARTIAL**。本试验仅覆盖双板线路上的帧错误检测、隔离与新流恢复。没有测出首帧恢复时延，不能替代 DBUS、真实裁判设备或独立波形验收。

私有故障与恢复增量记录按下表核对。每行的 `fepulse`、`fereturn` 为两份独立 JSON 的 SHA-256。

| 编号 | fepulse | fereturn |
|---|---|---|
| hpd | `de73dda2e80f19a49242f7274bfd3f08d6a5e0dfc65a492999f693275ade9352` | `830f120b7ee1ce51e315190221095071d203f3795d1bb9e72d10a8a36c0bc912` |
| hlr | `c6204e278eb4f6edcb3397c1ebf75577763369d4924c4a7635df69da0ced512f` | `ff036c0090fdd24ec6d5a57b2e100716cd2b5eebd9fc118313ab34721a6f6065` |
| hld | `4cacc2b9e66d190b931359a8a584d56244a83d661b96f3f43f2023a5844bdcf3` | `4882a68c40aac57548eba8f6c0ef7b8f06d75bda309bcb524fffe079bc5c1471` |

### a10bbbe 115200 接收与溢出恢复

沿用 Board C 定序发送端，改为 115200 8N1。每窗 32000 个 22 字节帧。MC02 运行同提交 RA-03g，在 Flash S0 双读一致后部署，Verify 与写后独立 128 KiB 读回匹配。第一窗和恢复窗各收到 704000 字节、32000 帧，未新增丢弃、GAP、拒帧、过期或触限。

| 配置 | 首窗水位 | 暂停区间，MC02 ms | 暂停窗 DATA / 过期 B | 暂停窗有效帧 | 三窗累计哈希 |
|---|---:|---|---:|---:|---|
| Release | 35 | 96554–96614 | 703488 / 219 | 31966 | `f6161505` → `9dd4529f` → `d71d739f` |
| Debug | 36 | 96837–96897 | 703488 / 219 | 31966 | `f6161505` → `fcd719e7` → `80c9e5e7` |

两档各三窗，发送板每窗计 61097 ms。暂停消费时 IRQ 仍工作，水位达到 511，1 次溢出产生 1 个 GAP，已知丢弃 512 字节，DATA 已含过期字节。无新增拒帧或触限。其后在发送板仍为 115200 时注入上表所列帧错误，重新准备发送期间接收计数保持不变。

Release HEX SHA-256 `a2f1665af4e6b1b89bb99bac391e5284ecb2bcbde80d105f45525b645fed7352`。编号 `hlr`，三窗汇总 SHA-256 `9fe7dd4e7a316d4c9ed85717657073032b799330553bf653929e238f9fa2ca93`。

Debug HEX SHA-256 `0d460955a644edd7d33262c976e0ddc214d9d4eb8c5339062d342f0d0cd7dd5a`。编号 `hld`，三窗汇总 SHA-256 `500244c32f1da355b5c1c95bf74cc8aa7b664f8f1378d5dd44590a47d0e4790b`。

### a10bbbe 正式 Robot 115200 输入

MC02 接收端为 `a10bbbe9a5c39d527d26bbfd84e09d2e699975c5` 正式 Robot，沿用本节接线、发送端、隔离和工具，改用 115200 8N1。每次仅替换 S0，两次 128 KiB 写前读取一致，Verify 与写后独立整扇区比对通过。Board C 每窗发送 704000 字节、32000 个 0x0201 状态帧。每档两次停发后均观察到状态输入离线，第二窗恢复在线。每档 21 组采样，功率和遥控链路均保持 WAITING，CAN 静默、未使能、输出失能、目标为零。拒帧、GAP、已知和未知丢失、过期、排空触限、超预算及截止期故障均未增长。

- **Release** · HEX SHA-256 `f057c5bd5d609f86bf47ceb70e820a3fc21ec61e3362494d25e3a3b9c17db8d7`。发送计时 61098、61097 ms，接收首末有效状态帧跨度 61211、61209 ms，MC02 最后一帧有效状态至离线 501、502 ms。最高水位 35 字节，输入年龄最高 3 ms，剩余栈最少 310 字。
- **Debug** · HEX SHA-256 `7ce4530155431db18fceeeea14b22df3d207b2ca9f7873c8dff76fb8d97342d7`。两窗发送计时均为 61097 ms，接收首末有效状态帧跨度 61216、61223 ms，MC02 最后一帧有效状态至离线 500、502 ms。最高水位 36 字节，输入年龄最高 3 ms，剩余栈最少 350 字。

已验证双板输入和恢复。两板各自计时，首末有效帧跨度与发送计时相差超过 30 ms，未满足跨时钟比对条件。帧数取自发送端，正式应用没有逐帧序号与累计哈希，不能据此证明收端逐帧完整或独立线速达标。真实裁判与 DBUS 另验。

### a10bbbe 正式 Robot 高速输入

接收端为候选 [a10bbbe9a5c39d527d26bbfd84e09d2e699975c5](https://github.com/StKooofw/RM-EC/commit/a10bbbe9a5c39d527d26bbfd84e09d2e699975c5)，含 #393 和 #394。沿用上面的发送端、接线和隔离条件。控制周期 3 ms，执行预算 2 ms，每轮上限 384 个 DATA。每档均在两次写前备份一致后仅写 S0，Verify 后用独立会话逐字节核对整个 128 KiB，再按向量启动。

- **Release · 两窗连续输入的板端采样通过**。HEX SHA-256 `7fdb134aa47481d2c067bbd5babe4da41aa6c095bd31ac9ad80f3d5e3e6b0379`。两窗发送计时 59903、59904 ms，接收端从最后有效帧到离线为 502、500 ms，第二窗恢复上线。21 组样本中 RX 水位最高 243 字节，输入年龄最高 3 ms，任务执行峰值 1 ms，最少剩余栈 215 字。没有触限、超预算、抖动、拒帧、GAP 或已知及未知丢失计数。
- **Release · CRC 故障隔离和恢复通过**。同一 Flash 复位后，64 s 内发送 120320 字节，状态与功率均在线，随后依次仅功率在线、仅状态在线、双在线，最后停发后双离线。状态两次离线延迟均 500 ms，功率分别为 500、502 ms。累计拒绝 1280 帧，新值为 96 W 上限、42 W 功率和 32 J 缓冲。18 组采样中未使能，输出失能且 CAN 静默。
- **Debug · 两窗连续输入的板端采样通过**。HEX SHA-256 `89bfd78a204a63abd0005ebdd165ddf2d9673a171193e918937597e4e3524ddb`。两窗发送计时均为 59904 ms，离线延迟 501、500 ms，第二窗恢复上线。21 组样本中 RX 水位最高 226 字节，输入年龄最高 2 ms，最少剩余栈 265 字。任务执行峰值 2 ms，达到预算，未观测到超预算或触限。抖动、拒帧、GAP 和已知及未知丢失计数均为零。
- **Debug · CRC 故障隔离和恢复通过**。独立复位后使用同样的 64 s 组合帧，拒绝 1280 帧。两路先后独立离线、恢复并接收更新后的值，收尾时均离线。状态和功率两路各自的两次离线延迟均为 501、502 ms。18 组样本均未使能，输出失能且 CAN 静默。

Release 首窗发起前，Board C 探针报告传输计数不符，退出码为零仍判该会话失败。独立核对发送邮箱尚未收到请求，确认时基推进、无故障，再在空闲暂停时核验身份、保护、串口及程序后恢复。两窗各发起一次。未确定探针异常的物理原因。

连续输入计时分别取自两板本地时钟。Release 两窗的接收与发送跨度分别相差 114、124 ms，Debug 相差 119、120 ms，均超出 30 ms 的时钟对照范围。生产路径无累计接收计数，不能从发送总数或采样时无错误推出逐字节无损，也未取得独立 60 s 波形。#14 的真实裁判和 DBUS 仍为 NOT TESTED。

### 正式 Robot 高速输入

接收端使用 [#391](https://github.com/StKooofw/RM-EC/pull/391) 的 `6aa214a1bb97e44b94e8b4638008bf05e498828c`，与合并提交 `1d8c18e4f00556376fd1aee3813593393c1c9dfe` 同树。试次保留 3 ms 周期、2 ms 预算及每轮 384 DATA 上限。生产镜像无逐帧累计计数。发送数与接收完整性分别判定。

- **Release · 连续流 PARTIAL**。HEX SHA-256 `9bb447650b3cd0eeea61c31ae787960b1fb412c751f7854b17ec48630883f350`，Verify 和完整 S0 匹配。两窗发送端计时 59903、59904 ms，接收端离线延迟 500、502 ms。第二窗恢复上线。21 组采样中任务执行峰值 1 ms，抖动、超时、拒帧、已知丢字节、未知丢失及 GAP 均为零。累计接收水位 244 → 253 字节，最少剩余栈 219 字。首窗无触限，第二窗早采时累计触限 1 次，之后未增加。该次提交是否留有未读尾部未测得，无法由毫秒统计推断周期余量。
- **Release · CRC 隔离与恢复通过**。同一 Flash 复位后单独执行 64 s 的状态与功率组合帧试次，四阶段各 640 对，发送 120320 字节。接收状态依次为双在线、仅功率在线、仅状态在线、双在线，停止发送后双离线。累计拒绝 1280 帧。新值为 96 W 上限、42 W 功率及 32 J 缓冲。四次离线延迟 502、500、500、500 ms。18 组采样中无触限、超时、丢字节或 GAP，未使能、输出失能且 CAN 静默。该试次不替代连续流验收。

Board C 空闲等待时，运行中读取保护字段出现不一致。先以只读采样确认程序时基前进、无故障且尚未请求发送，再在空闲暂停时核对器件、保护、程序与邮箱并恢复。首次组合帧发送后读取 UART 寄存器返回异常，保留不完整试次。独立 CRC 试次在发送前及结束后核实寄存器，发送期间只读取运行状态。两项现象的物理原因均未确认。

### 同一版本的 Debug 与插桩对照

同一发送端、接线和隔离条件，接收端基线仍为 #391 的 `6aa214a1bb97e44b94e8b4638008bf05e498828c`。以下数据不移作 #393 或 #394 实测结论。

- **Debug · 连续流 PARTIAL**。HEX SHA-256 `ac97554fba1142492b230b6f28a3ad866fd167e35a84525b7154801bb073e1ec`。两窗均发送 59904 ms，离线延迟 502、500 ms，第二窗恢复上线。21 组采样中水位 243 → 261 字节，执行峰值 2 ms，剩余栈最少 257 字。第二窗早采累计触限一次，此后未增加。无超预算、抖动、拒帧、GAP 或已知及未知丢失计数。
- **Debug · CRC 隔离与恢复通过**。单独复位后发送 120320 字节，状态与功率分别超时和恢复，随后双离线。四次离线延迟为 502、502、500、502 ms，累计拒绝 1280 帧。18 组采样均未使能，CAN 静默，输出失能。
- **插桩对照**。外置记录源 SHA-256 `4b422f2b2e1972fbbe6af026c36014155cb5e0dc24f3286bf48504569384be7e`，HEX `0bbbe13ff96e594e54ff611e7bd4ef1733a05d26d8fad166aff6f592f0833b9b`。两窗均发送 59904 ms，离线延迟 500、502 ms，水位 208 字节。两窗中均采样，触限次数为零。插桩仅在触限时记录尾部，因此本轮没有可用于判断触限后是否留尾的样本。试后恢复原 S0，完整读回匹配，16 组采样任务推进、CAN 静默、输出失能，核心故障寄存器为零。

### 修复前对照

接收端 `2d3519458806847913a35bc94a582753e43abff9`。RA-03g 替换控制任务并在消费路径统计字节。下表的触限次数表示各窗口内单轮读满 384 个数据字节的次数。首窗和恢复窗均未新增 GAP、丢失、过期或拒帧。按发送端 ELF 的定序字节续算 FNV-1a，与接收端一致。**板端对账通过，处理余量不足，独立线侧吞吐仍为 NOT TESTED**。

| 接收端与 HEX SHA-256 | 首窗 | 暂停消费 60 ms，保持 IRQ | 恢复窗 |
|---|---|---|---|
| Release `711a428dd01fe2e54989a7533d56945c8583eebe0fa32efd7ddffef87459fb32` | 251345 帧，FNV `4966f00f`，触限 5632 次 | 251088 帧，过期 512 B，触限 5505 次 | 251345 帧，FNV `d02ba508`，触限 5539 次 |
| Debug `6932dd3522507966d274d856fe9d968f241581216ffe401915f5b36b2be99881` | 251345 帧，FNV `4966f00f`，触限 7474 次 | 251085 帧，过期 566 B，触限 7405 次 | 251345 帧，FNV `cf159fb6`，触限 7363 次 |

两次暂停均产生 10 次溢出及 1 个合并 GAP。每窗交付 5524470 B 加已知丢失 5120 B，与发送总量一致。过期字节包含在已交付数据内。Release、Debug 首窗最大轮询间隔分别为 4、3 ms。暂停后累计峰值 63 ms，不能据此推断恢复窗口的独立峰值。发送端各窗自计 59903–59904 ms，未用于判定位时间。

同一接收源码的独立周期观测镜像 HEX `4c1a0530fbbe286eb62e13ff72b1a5975f2c15ed74ead9313156d0f44557e856` 保留 Robot 任务，另加计时包装。4 组启流与断流，离线延迟依次 502、501、501、501 ms。后三组各出现一次触限，64 MHz 下输入读取用时 129590、132962、129944 周期，提交时软件余量分别为 36、65、13 B，均有 FIFO 尾量并置位失能。尾量条件与禁用帧同时存在。毫秒计数未报告超预算，周期测量仍跨过 2 ms。诊断数据不代替正式镜像的运行判定。

保留 Horco 异常原始记录。Release 入口暂停时传输计数错误，独立核对停机、向量和 PC/MSP 后单次放行。Debug 的一组校验先报告校验和不符，独立反向逐字核对受影响的 4096 B，再次分块 Verify，完整 128 KiB S0 与候选逐字节一致。Debug 首窗发送会话报告传输计数异常，未重发，另一次独立连接三次读取的完成状态、发送计数与后续接收端对账相符。探针物理原因未确认。

## 2027-01-01 双板 UART 诊断收发

[#14](https://github.com/StKooofw/RM-EC/issues/14) · [#383](https://github.com/StKooofw/RM-EC/pull/383) 合入 `ed3af524a0300ba3c2be0059634df2ab574a4b38`。两板均从 Flash 运行[外置示例](../../robots/starter/README.md#双板接收诊断消息)。发送端为 `uart_diagnostics.c`，接收端为启用 `RMEC_UART_PEER_CAPTURE` 的 `uart_rx_lifecycle.c`。Board C（F407，USART6 PG14/PG9）与 MC02（H723，P10 USART1 PA9/PA10）交叉连接，共地，115200 8N1。现场供电稳定，执行器和负载隔离。两只 Horco HID 2.1.0，xPack OpenOCD 0.12.0+dev-02228-ge5888bda3-dirty，SWD 250 kHz。

| 配置与方向 | Board C HEX SHA-256 | MC02 HEX SHA-256 | TX 接受 / RX 记录（字节），通过轮次 |
|---|---|---|---|
| Release · Board C → MC02 | `521ff6b70d145c5bdba1da81b09af0d8f9ad07273c4af76a1ca5aeb9079e9171` | `3f7f3e6e5a6d37fffcfcc301c86cb0dabdb657fe0ad802c4e2a8466f6e139b76` | 107/107，1/1 |
| Release · MC02 → Board C | `809460464391b64169d6ba5d6659a69cb99da9df4cfacaa86e44026c5888abca` | `43dfa00f5e69cbf4977167500a4f768a0671fabdb3bc9c177c651de2abe57e69` | 104/104，单次放行 3/3 |
| Debug · Board C → MC02 | `aacbe5238641706840fd7f524f21e42f7f4264bb7614131a131ec92a95573fe6` | `12e1e0f21cae5c22c903d5cf61a2570d6b710a25216d2b3575a5fda8f9b64646` | 107/107，1/1 |
| Debug · MC02 → Board C | `407ebdee3d84bdafb306629cfa0ed22838b578c92b65d9a002945f7e01785474` | `8a586edc6007847be7305bd3c7ddb6a05b173895e77bd727df3849064c9a776a` | 104/104，1/1 |

**限定通过。** 核对了发送端接受数量、接收端原始字节、五行格式与状态顺序。通过轮次均无 GAP、已知丢失、未知丢失事件或捕获溢出。双板时基推进，核心未报故障。示例通过软件模拟失联与恢复。没有独立线侧采集，未覆盖真实断线、裁判设备、DBUS 或持续吞吐。

首轮 Board C → MC02 Release 使用 `reset run` 并通过。其余表内通过轮次均采用入口停核及单次放行。

**反向 Release 另有三次失败。** 首次发送端报告 104 字节，接收端得到 128 字节。固定固件、接线和就绪条件后，两次 `reset run` 对照均得到 127 字节。三次都有额外前缀，最后 104 字节与通过轮次相同，不能删除前缀后判通过。将两板分别复位停在入口，接收端就绪后仅对发送端执行一次 `resume`，三次均为 104/104。对照支持启动顺序会影响首批数据，未测复位边沿，也未确定探针错帧的物理原因。

Board C 最后一轮写入期间出现 CMSIS-DAP 命令错帧。暂停后检查控制器并重新锁定，两份完整读回相同，前 3074 字节匹配候选，其后为擦除态。只补缺失范围，完成载荷 Verify 和 S0–S1 完整比对。启动前另一次探针连接在 `CMD_INFO` 失败。独立只读确认仍停核、控制器已锁定，再次核对复位入口和栈顶后才启动。两次链路异常均发生在有效收发窗口之前。MC02 仅使用 S0。每次更换镜像均先双读涉写扇区，保留批次原件及对应恢复载荷。

本批回退完成。Board C 校验 17,944 字节，S0–S1 完整读回 SHA-256 `e81a4552e8fa954ffcde8d866f9b498202737a0103041a5de60ac3fb865b2c03`，三次采样见 SysTick 变化，未验证原应用全部任务。MC02 校验 43,520 字节，正向回读在载荷外中断。定点复核后另起会话反向读完整 S0，逐字节匹配[原件](#2027-01-01-mc02-原程序补写)，没有重写。重启后 16 组样本中任务计数 427 → 1165，软件状态保持未使能、输出失能、CAN 静默。两板 CFSR/HFSR 为零。

原始数据由现场负责人独立保管。索引 `final-field-sha256.csv` 共 4285 项，SHA-256 `878b6ec7c97f3bfc6eb80a354dc6807d1c04558041a4930001e1858af90197a3`。表中四个试次依次对应 `first`、`second`、`third`、`fourth`，反向 Release 的 `final`、`controlA/B` 为失败记录，`singleA/B/C` 为单次放行记录。

## 2027-01-01 MC02 原程序补写

针对下方 #366 中断，初次完整读回与后续读回有八字节差异。变更读取方向、分块及访问宽度后，两次完整读回一致，另有 48 次定点核对，确认仅前 576 字节已正确写入，余下为擦除态。沿用同一 Horco，不能据此认定物理链路独立。仅补写原程序缺少的 42,944 字节，没有再次擦除。一次 Verify 会话发生轮询错误，退出码为零亦不采信。后续分段 Verify 覆盖 43,520 字节，另行读取全部 128 KiB 与写前原件逐字节相同。

原程序 `979a11dbfd4776182532ef697893c1106048e01f`，HEX SHA-256 `2db8d269755e011d4abcaaaaa80ed239cb6a184b86406c1041b336c46b4208ee`，S0 SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。16 组运行样本计数推进，软件状态显示输出失能、CAN 静默，CFSR/HFSR 为零。此项仅确认原程序恢复，未补测 #366 Debug。

## 2027-01-01 启动就绪与恢复中断

**历史中断，已恢复。** [12 月 29 日的恢复](#2026-12-29-mc02-robot-release-原程序恢复与持续运行)不覆盖此次故障。回写中断后核心暂停，初始内容、锁定及运行状态未知。后续已重新核实身份、保护、控制器、S0 和原程序运行状态，详见[恢复结果](#2027-01-01-mc02-原程序补写)。#18 保持关闭。

本次核验 #366 的启动就绪条件。源码 `8f541d2a8f2c167a3e38e8802f7c696f4818eeb9` 与合入 `7895a8511a88b121ca89830e59be8dcedcd499c6` 同树。外置应用 SHA-256 `31d3ff52694fec63125c67a170ba6c2568a120fd2e00aff005f6ec3deaa91777`。稳定供电、执行器与负载断开、交叉 UART 保留，Horco 2.1.0，采样 250 kHz。输出使用计数回调。初始化失能失败、首次就绪前故障两例均未放行，已就绪后故障一例须恢复并显式启动才允许输出，随后停止。每个已运行镜像的三次快照均核对 36 个字段，任务心跳递增，核心故障寄存器为零。未测实际负载、线侧收发或后续版本。

| 板卡及配置 | HEX SHA-256 | 启动与回调 | 原程序恢复 |
|---|---|---|---|
| Board C Debug | `dd89b9c76b425d60a83e6f97b98bda607245e8fcb68a8f40e37ce9d1bf122cde` | 3/3 | S0–S1 完整读回，复位后时基推进 |
| Board C Release | `e650362f0e8c99d859e1b742ed06f0c0903a8610577f17fb7debf0b6ee971b74` | 3/3 | S0 完整读回，复位后时基推进 |
| MC02 Release | `bc6cc6c82da049ea8716fd79a361c2271e63c64ee161e8b6137435b4aefadbd5` | 3/3 | 首次回写中断，后续已恢复并单独核验 |
| MC02 Debug | 未写入 | NOT TESTED | 不适用 |

MC02 两份写前完整备份与已知原程序一致。首次回写校验出现两字节差异，定点读取再次出现单比特 ECC 标志。降速后擦除 S0，写首块时 CMSIS-DAP 命令错帧，后续只读连接在探针信息查询阶段失败。物理原因未知。原始日志和恢复件独立保管。

## 2026-12-30 反向 UART 恢复

#14 · 阶段 2–3 · L1、L3、L4 与诊断。基线 `f35f45321646495e5d70c8821c1382495b529b6b`，Horco HID、xPack OpenOCD 0.12.0+dev-02228-ge5888bda3-dirty。Board C 和 MC02 的 SWD 分别为 100 和 250 kHz。现场确认两板稳定供电、交叉 UART、无执行器及负载。MC02 P10 USART1 PA9 → Board C USART6 PG9，115200 8N1。MC02 只装载并核对 SRAM 外置发送应用，未写 Flash。Board C 使用 RA03G 接收镜像，写入前双读 S0/S1，写后核对完整 32 KiB。

| 配置 | Board C HEX SHA-256 | MC02 SRAM BIN SHA-256 |
|---|---|---|
| Debug | `6880acfe98d9f9db8c32380d28758f44db071503aa8ba13f95639eb8372cb7f2` | `e4baa595ffb46790bbb859622a0e92688e245f96842fb0335d2355829e488ba4` |
| Release | `46d44304a8ab21a330806fb37d01383a2178c0ddadb1cdcc2b8ceaba90437c43` | `8664d6cc0be2ece7401dbc0f557f14975bf25515ee4dbf1ca73b4d3d7c9a1802` |

两轮各发送四个 22 字节帧，第二帧 CRC 错误。有效累计为 1、1、2、3，拒绝累计为 0、1、1、1，逐帧核对接收字节数与滚动摘要。随后突发 56,320 字节，接收任务停取 60 ms。各交付 55,808 字节、明确丢弃 512 字节、未知丢失计数 0、峰值 511、软件溢出与数据间断各 1 次。下一帧有效计数增加 1，22 字节摘要匹配，无新增拒绝或间断。**HARDWARE PASS 仅限上述反向恢复**。没有独立波形、持续吞吐或真实裁判系统、DBUS 验收，也不证明 MC02 Flash 发包应用运行。

Release 首帧采样时探针错帧，USB 重连后重新分段读取 Board C 对该首帧的 RA03g 统计快照（每段 13 个字），未重发。回写原程序后首轮读回错帧，改用 64 字节分段时又出现读失败。保留成功批次，从失败批次起重新读取。两轮恢复均逐字节匹配写前双份备份。Board C 重启后各 3 次 SysTick 不同，MC02 重启原程序后各 16 次任务计数前进、未使能、CAN 静默。两板采样均无内核故障。探针异常物理来源未知。

外置发送源码与帧数据摘要分别为 `a2f8187083909421e88672ecf419949d92ed68fd520fb6e6bc8e5d3b6ce36526`、`43eda3e930c74af8dfaf2dfbfcfaf55787d7a53c79dff951cd658582f8a5fc84`。私有试次索引 SHA-256 为 `32dd745fced19fb047a1764db0dd753293edae939ddc2c0f5a0824ee68584e2a`。

## 2026-12-29 MC02 Robot Release 原程序恢复与持续运行

DM-MC02 使用 Horco，目标 STM32H723。现场供电稳定，执行器及外接负载断开，UART 仍连接 Board C。恢复目标为 Robot Release 源码 `979a11dbfd4776182532ef697893c1106048e01f`，HEX SHA-256 `2db8d269755e011d4abcaaaaa80ed239cb6a184b86406c1041b336c46b4208ee`，完整 S0 预期 SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。

最后一次补写前，100 kHz 的两份读回有四处单比特差异，物理来源未知。改用 250 kHz 后正反向完整读取的 S0 均为 `fa9025a04b45e98cc76b9ae5dfcc814b0a6b2bd3562cbea48462706659f0a463`。从 `0x08002240` 起补齐 34,752 字节，无擦除。100 kHz 整包 Verify 发生错帧，250 kHz 分 170 段 Verify 覆盖 43,520 字节并通过。写后另按 16 KiB 分块逆序读回一次完整 S0，131,072 字节与原件逐字节一致。

恢复后复位运行 16/16，加做 60 秒延时运行 16/16。采样中 `ARM=0`、`CAN=0`、`CAN_MODE=0`、`INHIBIT=1`、`ENABLED=0`，CFSR/HFSR 均为零，TICK、HAL 和 Robot 运行计数持续递增。结论为 MC02 Robot Release 原程序恢复与安全静默运行 **HARDWARE VERIFIED**。该记录不代表真实 CAN、UART、RS485 对端或外部负载验收，相关项目仍为 **HARDWARE VERIFICATION PENDING**。私有证据索引 `MC02-RESTORED.json` 的 SHA-256 为 `67fa108de85dd7da348ff003ab8a6e36186ea721ffaca9985a963d45a84cef6c`。

## 2026-12-29 MC02 免擦除恢复中断

在 `eb7d1df405d3922af4f405c541e13969f780efd8` 上继续恢复原 Robot。现场确认供电、隔离及 UART 接线未变。按 USB VID/PID 和序列号找到两只 Horco，分别核对 UID。Board C 正在运行，MC02 暂停，双方 CFSR/HFSR 为零。xPack OpenOCD 0.12.0-7、Horco 2.1.0、HID quirk、100 kHz。MC02 正反向各 32 个 4 KiB 独立只读会话均通过身份、保护、停核检查，CR1/SR1 为 0x32/0x10000。两份 S0 逐字节相同，SHA-256 `dbb398a753dee9beafbec8da7e7b09c60514a7739dc1fbb20f91098cc04f9960`。前 1120 字节匹配下节原件，其余均 FF。

仅计划补写原件 [0x08000460, 0x0800AA00)，未擦除。四个 512 B 块返回后，第五块起址 0x08000C60 出现命令 0x05/0xff 错帧，重新锁定失败。新只读会话 CMD_INFO 失败。**补写后内容、锁定及 CPU 状态 UNKNOWN，Verify、运行 NOT TESTED。** 不复位，不按块计数续写。恢复通信后核查身份、停核、保护、控制器和两次完整 S0。原始记录与下节同目录，post-return-a/b.bin、eb7-tail.cfg、eb7-tail.log，上级 eb7-postfault-uid.log 及 eb7-incident.json（SHA-256 `da29da9fca9291fad5fcfbf6cec879a560a61e23101d1b1e78bc128465840314`）。

## 2026-12-29 MC02 中断 Flash 现场只读复核

COM5 Horco 重新可用后，MC02 只读身份为 STM32H723，CPU halted，CFSR/HFSR 为零。S0 正向和反向各读一遍，共 256 KiB 原始读回。两份 SHA-256 均为 `3390b0b1a0db2c6f9ae57bb12b5ccb38a4d782329f9035c63d6c774f6d060af7`，首个与候选不同的偏移为 `0xB00`，最后一个非 `0xFF` 字节为 `0xAFF`，与候选匹配前缀长度 2816 字节。控制器前后 `CR1=0x32`、`SR1=0x10000`。

以上双读只代表恢复尝试前的现场。UART TX Debug 候选 HEX SHA-256 为 `4bf649652150122245d2f144f1c5b7bd6b4f99999bd01c9f274c821daf148224`。原程序 S0 的两份写前备份 small-a.bin、small-b.bin 各 131072 字节，SHA-256 均为 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。首块 restore-00000.bin 仅 4096 字节，SHA-256 为 `38306c31165166d7e7a3dd46cb6a199848ae265e293f231b88ca4543f15fbcf8`。

Horco 2.1.0、HID quirk、100 kHz、xPack OpenOCD 0.12.0-7，工作区关闭。恢复模板 restore.cfg SHA-256 为 `ee05f6a1d5d15dc47824c59518664c8cb515874050a87f7da9704a804be77473`。实际执行的 incident-return.cfg SHA-256 为 `fafe565574d0896dbfcbd749c8e0765b1bc1ba19da34167f7a4dae79a893bab9`。第 29 行 S0 擦除命令返回后，第 30 行已进入首块写入，随后出现 `Expected 0x5 received 0xff`，重新锁定 Flash 也报错。后续只读会话在 CMD_INFO 失败。未完成 Verify、写后读回或复位。

**恢复前双读 PASS，恢复 NOT COMPLETED，失败后的 S0 内容、锁定状态及当前 CPU 状态 UNKNOWN，运行态 NOT TESTED。** 不得用恢复前转储判断现状。保持供电和执行器隔离，勿复位。重连后重新核对身份、暂停与保护状态，检查控制器并重新双读整个 S0，再决定恢复范围。

原始目录 `H:/rm27/worktrees/RM-EC/out/uart-live-2501774/field-dmmc02-tx-debug/`。incident-return.log SHA-256 为 `8c613954bb648b6d35ea3146c8dc79903b33b62cd17579fe044e4c1fe83bef48`，后续连接记录在上级目录 return-check-uid.log。

## 2026-12-29 Board C 反馈过期边界

补充 #274、#301。基线 `68279139fa6173e50df95e556e871e5850f61bd7`，外置 motor.c SHA-256 为 `0a74fa86fcd2730552ed6b17773a851bdce32f7934fac5fb21d7f4d2c9fef3d7`。在下述内环回示例的解码后、写入电机反馈前，按提交时刻用 xTaskDelayUntil 分别等到第 49 和 50 tick，记录比较所用年龄、命令返回年龄及最终状态。1 kHz 时基。供电稳定、UART 保持连接、执行器与负载断开。GNU Arm 13.3.1，Horco 2.1.0 HID quirk，100 kHz，xPack OpenOCD 0.12.0-7，工作区关闭。

| 构建 | HEX SHA-256 | 四次终态快照的 RTOS tick |
| --- | --- | --- |
| Debug | `221dfa4fef081269eaeec161752a7e292e2644c7c48765ad270b461880d954f3` | 1088、1317、1547、1773 |
| Release | `766c652b2ed7926a3d6744c829246797a92c84317ff28b90af79f9bbe92c79a4` | 1061、1289、1516、1743 |

两版各一次 Flash 启动。第一轮 49 tick 接受，显式使能前拒绝命令，使能后在 49 tick 算得 36，104 tick 检查已失能。第二轮 50 tick 即拒绝，exercise_status 为 RMEC_ERROR_TIMEOUT，反馈计数保持 1，未执行第三轮。最终离线、失能、PID 停止，停止和释放成功。该试次证明 L6 反馈准入边界，未测正在使能的电机恰在 50 tick 失能或外部停车时间。

每版 S0/S1 写前双读、写入 Verify、完整读回、回退前反读、恢复 Verify 与完整读回均匹配。恢复 32 KiB SHA-256 与下述常规试次相同。复位后各三次 SysTick 不同，核心故障为零。原始记录 `H:/rm27/worktrees/RM-EC/out/motor-edge-6827913/`，sha256.json 摘要 `31ee820c8bd81fd032d50c089d87a1dcf208aa68e418fe3109051b9d56c7989f`。

## 2026-12-29 Board C 电机反馈年龄

#274 的外置 robots/starter/can_motor_loopback.c 在 `61a9df71a77316bd195c6be9ad6a5ab60abd85f9` 构建，组件 can、motor、dji_motor。GNU Arm 13.3.1，Horco 2.1.0 HID quirk，100 kHz，xPack OpenOCD 0.12.0-7，工作区关闭。供电稳定，UART 保持连接，执行器与负载断开。bxCAN 静默内环回只使用合成反馈，控制结果只存 RAM。

| 构建 | HEX SHA-256 | 四次终态快照的 RTOS tick |
| --- | --- | --- |
| Debug | `2ab867ae56c735105c3bc037b95013a4bc9d5315bb9bc2692d0ed26eed119d7b` | 1066、1280、1494、1707 |
| Release | `f3f2899a934179e5d6806644a9b8621ae0d0253e6edc70852f7b1cc515785276` | 1060、1275、1489、1703 |

每版一次 Flash 启动，三轮反馈、使能前拒绝和超时失能各 3 次。三个年龄均为 58 ms，包含提交后等待的 3 tick 和使能后等待的 55 tick。控制计算结果为 36、34、32。超时检查确认离线、失能、PID 停止且命令清零。初始化、执行、停止及释放返回成功，CFSR/HFSR 为零。未测 50 ms 精确临界点、真实电机、物理 ACK 或独立换手。

每版 S0/S1 写前双读、写入 Verify、完整读回、回退前反读、恢复 Verify 和完整读回均匹配。原 32 KiB SHA-256 为 `e81a4552e8fa954ffcde8d866f9b498202737a0103041a5de60ac3fb865b2c03`，恢复后各三次 SysTick 不同，无核心故障。原始文件在 `H:/rm27/worktrees/RM-EC/out/motor-age-61a9df7/field-motor-f407-{debug,release}/`，上级 sha256.json 索引摘要为 `6636f7bfc84b43d84ff6f70c601b207458effb0a760f7b53ccd917b092aadc99`。

## 2026-12-29 Board C CAN1 静默失钟

#15 局部通过。基线 `37b4d24231a3fc46fb1136989f4972fcc7558884`，外置 `fault.c` SHA-256 为 `b0a349f27d8b058a3f737499a4d034986049e903e1527daa3541e69f810a08b0`。两板供电稳定，UART 仍连接，执行器与负载断开。本项只操作 Board C，未提交发送帧。Horco 2.1.0、HID quirk、100 kHz、xPack OpenOCD 0.12.0+dev-02228-ge5888bda3-dirty，工作区关闭。

| 构建 | HEX SHA-256 | observe.log SHA-256 |
| --- | --- | --- |
| debug | `5e20a2eb49623b6c9b0708d1ee0a360bb4706bcfda1eb94e6ad594827bd55dad` | `1cde3d9974de8ab0ae004186c005b10eee434feed6a42a02218783eaabb36515` |
| release | `4630f53564cc883b7a2f279fca32b55908aad28bcd6ba7e2faeebd4e6e1c6ffb` | `1cde3d9974de8ab0ae004186c005b10eee434feed6a42a02218783eaabb36515` |

每种构建各运行一次，间隔 150 ms 复读结果。两次均为 40 字，末字 `0x600d`，CFSR/HFSR 为零。两次快照来自同一轮故障序列。

- 实例静默启动只配 RX。关闭 CAN1 外设时钟后，service 报 CLOCK_LOST，PD1 为上拉输入，stop 报硬件错误，释放和竞争申请均返回 BUSY。恢复时钟后可停止并释放。
- 切换所有者后，包装第二次 PCLK1 频率查询返回半值，实际时钟不变。启动失败保持 PD1 无上下拉输入和 CAN1 时钟关闭，后续重新申请、启动、停止和释放成功。
- V1 包装 HAL_CAN_Start 返回一次错误，PD1 上拉输入，拒收。正常静默启动后再实际关闭 CAN1 时钟。恢复时钟后仍拒绝启动和接收，最终 MODER=0x2、PUPDR=0x4、BTR=0x80290002。未测真实 HAL 超时、主动发送撤帧、Bus-Off 或线侧电平。

每版均完成 S0/S1 写前正反双读、写入 Verify、完整读回、回退前反读、恢复 Verify 和完整读回。恢复的 32768 字节 SHA-256 为 `e81a4552e8fa954ffcde8d866f9b498202737a0103041a5de60ac3fb865b2c03`，与该轮两份备份相同。每次复位后三次 SysTick 采样不同，CPU 运行，无核心故障。

原始材料在 `H:/rm27/worktrees/RM-EC/out/can-field-37b4d24/` 的 `field-can-f407-{debug,release}/`、外置源码及构建目录，摘要索引 `checksums.json` SHA-256 为 `8ea785a396f4e13ff3e476781d95588c0751047cf6d9e50541d1627e8ff4b752`。

## 2026-12-29 ADC 采集延迟与 PWM 失能

Board C 蓝灯，UART 保持互连，供电稳定，执行器与外接负载断开。Horco HID quirk 固件 2.1.0，100 kHz，xPack OpenOCD 0.12.0+dev-02228-ge5888bda3-dirty，工作区关闭。只涉及 S0/S1。源码为外置 `sensor_guard.c`，真实 ADC 通道 0 读取返回后，在返回给采样任务前通过包装函数延迟 150 ms。切换包装函数的延迟开关，不修改 ADC 数值。计时起点在包装调用前，时效 125 ms。该试次模拟抢占，不代表转换本身需要 150 ms。

首次 Debug 使用 `3ed710bb9ea7267ce243a44ab25cbe7abee3831e`，外置 HEX SHA-256 为 `d949045bd72e4ba9df8bcc4d69d9629c65a94fd9f1f564b7e02c4517e7eb23e4`。延迟读取返回 9 次时计入 0 次，PWM 保持失能。解除延迟后，主机等待 450 ms 再读，计数增至 63，发现错过的周期被集中补采。该轮已恢复原镜像。原始记录位于 `H:/rm27/worktrees/RM-EC/out/guard-age-63956a5/field-delay-f407-debug/`。

修订版 `54c1c8d8f738912f46465aed2d27d9f7df69746b` 使用 xTaskPeriodicDelay 跳过已错过的周期。外置注入源码 `delay.c` SHA-256 为 `9138e134c8875ae69f252db3ee5f0d769e31620e476f66337707e4fa5200a43e`。以下记录仅适用于注入镜像。主机等待窗口含探针访问开销，不能用于证明每个调度间隔或 PWM 波形。

| 板卡与配置 | 注入镜像 HEX SHA-256 | 解除延迟后首次计数 | 板内结果 |
| --- | --- | --- | --- |
| Board C Debug | `156810a6e05b62efbf6c86fec732721d01131dbce15f7b2a7c2db30c6c94156f` | 18 | 9/9 PASS |
| Board C Release | `425ebe10dd39392d68197f906d675b61db42d96f658643f949d07df3baed9b30` | 17 | 9/9 PASS |
| MC02 Debug | `3292bbd25a8487ad40b88448df16157457b0fa9ce4f48b5365645dba882260d8` | 未测 | NOT TESTED |
| MC02 Release | `182f69e6cedccb306e1da4a066d41106e1d3fc2de76b0adaebe73d438d1543c5` | 未测 | NOT TESTED |

Board C 两轮均在 7 次延迟返回后记录 0 个有效样本，使能请求消耗且未启动。取消延迟后仅 READY，显式使能后 TIM5 CEN 置位。再次延迟后进入 SAFE_STOP，CEN 清零，PH10 IDR/ODR 均低，再次请求仍失能。恢复新鲜数据后仅 READY，再次显式请求可启动。最终超时 2 次、恢复 1 次，停在 SAFE_STOP，9 个检查点 CFSR/HFSR 均为零。未接外部负载或示波器。

两轮均确认同板 UID、写前独立双读、写后 Verify 和完整读回、回退前反向整区读取、恢复 Verify 和整区复核。恢复后 32 KiB SHA-256 均为 `e81a4552e8fa954ffcde8d866f9b498202737a0103041a5de60ac3fb865b2c03`，各三次 SysTick 变化且内核无故障。

证据根目录 `H:/rm27/worktrees/RM-EC/out/guard-period-54c1c8d/`，包含 delay.c、series.log、各板构建目录和 field-delay-f407-{debug,release}/observe.log。MC02 两份 ELF 转 BIN 与 HEX 展开值一致，载荷分别为 16000 和 17376 字节，均仅涉及 S0。因反向 UART 试次中断须先恢复原镜像，未启动 MC02 延迟试次。

## 2026-12-29 UART 115200 恢复试次

#14 **PARTIAL**。Board C USART6 PG14 → MC02 P10 USART1 PA10，115200 8N1，交叉共地、无负载、执行器隔离。使用两只 Horco HID quirk，xPack OpenOCD 0.12.0+dev-02228-ge5888bda3-dirty，工作区关闭。首次方向 Debug 双板写前双读、Verify、整区核对完成。

| Debug 角色 | 源码及外置应用 | HEX SHA-256 |
|---|---|---|
| Board C TX | f0694593c8ee96f9b85df6c0a2598c53181d6a38 + recovery.c、cycle.inc | 4443a75ad89f305db5f92b4e5ae72031cebe74e3dafc1ab078a3c1b74a7e2b61 |
| MC02 RX | c5d7ce59ad3a51c71f4c19a8505adcd7308e9a09 RA03g | 9dbf491cf049ddc8b97ee15322d28c1a64545f771247cb5da9256748a1ff2f12 |

每个快照发布序号前后一致且为偶数。22 B 好、坏 CRC、好三帧的接收增量均为 22，接受增量 1/0/1，拒绝 0/1/0，无新增 GAP，逐帧累计 FNV-1a 与发送源码一致。再发一帧对齐，随后 TX 接受 56,320 B，耗时 4,888 ticks。RX 消费暂停 3727–3787 ms，队列峰值 511，交付 55,808 B，已知丢弃 512 B，未知损失事件 0，溢出及 GAP 各增一。run_generation 保持 1，rx_generation 从 1 到 2。排空后单发 22 B，接受一帧，累计哈希 e84fce18，没有新增丢弃、拒绝或 GAP。TX 释放成功。仅证明板间回放和板端恢复行为，未独立测量线速、线路连续性、首个恢复帧延迟或真实裁判设备。

首次方向 MC02 写前和恢复时在 250 kHz 发生离散读回差异，定点与独立整区复核均匹配，原因 UNKNOWN。恢复后 MC02 100 kHz 整 S0 匹配 4a4ad2…e988a，运行 16/16。Board C 100 kHz 恢复 S0/S1 匹配 e81a45…b2c03，运行三次采样正常。反向 Debug 另起试次，MC02 100 kHz 写入首块发生命令错帧（预期 0x05，收到 0xff），后续 CMD_INFO 失败。此时尚未发帧，不能沿用前次恢复结论。

原始证据位于 H:/rm27/worktrees/RM-EC/out/uart-live-2501774/ 的 a.log、field-dmmc02-rx-debug/snapshot-0 至 6、restore-c.log、remaining.log 及各板目录。外置包 UART-recovery-c5d7ce5.zip SHA-256 为 17249d1488e93256346442dc78ffbc70b0c5a5c487c2469f744dc34434d35170。

## 2026-12-27 双板 UART 互连

115200 8N1 分方向 Flash 实测 **PASS 4/4**，#14 **PARTIAL**。Board C 外壳 UART1（三针 USART6 PG14/PG9）对 MC02 P10（USART1 PA9/PA10），TX 与 RX 交叉，共地。现场调整线束后通信恢复，未独立核验针脚通断。Horco HID quirk，Board C 100 kHz、MC02 250 kHz，xPack OpenOCD 0.12.0+dev-02228-ge5888bda3-dirty，禁用目标工作区。外置 RTOS 任务分开占用同步 TX 和异步 RX，未测同时全双工。

基线 A 为 `d2ebf1611d7f277f3ef47041e2688087bccf1c5c`。B 仅用于 MC02 发送，来自 [#279](https://github.com/StKooofw/RM-EC/pull/279) 的 `53468097a684e9089ad326a05e878488562e108a`，与合入 `d8b0d499acd054fbe1cad8c77fb766a7b2ab0c79` 同树。两版外置应用相同。C 板接收端固定 A。A 的 MC02 接收结果不覆盖后续 #278 中断失效隔离。

| 源码 | 板卡、角色及配置 | 字节 | HEX SHA-256 |
|---|---|---:|---|
| A | dmmc02-rx-debug | 15632 | `7df1cb312f90cdbb20b38c7b7f949ce16076c4aed3c984d0af112f23afc650bd` |
| A | dmmc02-rx-release | 17060 | `3da6d501743ed1e2fb405901a4fb58671829b2c05172c39b1ac179fd7fb90969` |
| A | dmmc02-tx-debug | 13312 | `b9f2edce80cf4fdfe194a4f211b597b8270822ca5cd749a71bac6f9c6ff57480` |
| A | dmmc02-tx-release | 15208 | `64ce05310a2e15faedd708d140f88fc138f0cb8bcdb73cd30ea3b0f9c6596e4b` |
| A | f407-rx-debug | 20268 | `98b4e5efc3c1b259aefb46f17a539fce454550f324930c2a11eb31d489935ddb` |
| A | f407-rx-release | 16348 | `d2907316b1f9c8822de257321683a0c11b7cd0b1c3fadf9b4a5b8f1fad706554` |
| A | f407-tx-debug | 17112 | `efa6ea4531c71c59769ae2fbd94815114744f0a53c17896a242dd1d60ffa9642` |
| A | f407-tx-release | 13868 | `b4d7b01a27c51043c0385ada16c3bfd336594264faf427c02f12a000e2a8a9c4` |
| B | dmmc02-tx-debug | 13364 | `1c6c5ff75a9a495790a43b9dbb65f418af1cb9e98eb82e71da02cffc7d036fb7` |
| B | dmmc02-tx-release | 15288 | `f4016ad3bf4f889723add58a367ff8ec98626c7c94c3f329d753bf69a8a530f7` |

每轮发送 128、640、128 字节。中段仅暂停任务消费，保持中断接收。队列高水位 511，首包后一次 OVERFLOW GAP，已知丢弃 512 字节，代次 1→2。首包、中段保留的末 128 字节和恢复包逐字节一致，无未知损失或混代。A 的 C 板发送 Debug/Release 成功记录为 51/81，MC02 发送 Debug 为 65。B 的 MC02 发送 Debug/Release 为 65/97。独立复核了这五轮。

- C 板发送 Debug 初试 49 发 128 收 0。调整接线后 50 起始状态已有帧错误，未发送。复位两板后 51 通过。
- A 的 MC02 发送 Release 97 超时，仅接受 24/128，C 板 98 补采前缀一致。三次复位 PSC=0，TIM5 约 64000 计数/ms，100 ms 预算约 1.56 ms 用尽。B 在复位释放后读回 RCC 并校验 PSC。原任务、预算和载荷不变，Release 四轮 PSC=63，996.47–1003.27 计数/ms。Debug 顺序采样第二轮 1046.37 超限，原因未定。用前后任务时标包围 TIM5，同一实例加三次复位，四个约 2 秒窗口为 995.87–1004.18 计数/ms，未排除短时异常。
- MC02 接收 Release 写前出现命令错帧及独立整读两字节差异。8/32 位定点匹配，改为每会话 4 KiB 后重新完整双读一致才写入。错帧物理原因未知。

六轮共十二次候选写入，起址均为 `0x08000000`。C 板 Debug S0–S1、Release S0，MC02 S0。逐次核对写前双读、Verify、整区读回、启动、恢复前读回、原镜像恢复后整区及运行。MC02 S0 SHA-256 为 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。本地 `out/uart-tim5-field/UART-279-raw.zip` 含配置、原始采样、日志及产物索引，SHA-256 为 `ea89e6056342feb8ff78186c0f6c8bb69c53ae667f1c2f09ee7d2639b0975c61`。Flash 原件独立留存。

未覆盖真实 DBUS、裁判协议、921600 持续吞吐、物理断线和错误注入。

## 2026-12-27 双板 CAN 标准 ID 过滤

普通模式、掩码 `0x7FE` 的控制器与应用交付判定 **PASS 4/4**。现场确认 Board C CAN1 与 DM-MC02 P2 单独互连、稳定供电、执行器断开、未另行烧录。沿用下文互联接线，1 Mbit/s，未重新测量电阻和电压。两只 Horco FW 2.1.0，HID quirk，xPack OpenOCD 0.12.0+dev-02228-ge5888bda3-dirty，禁用目标工作区。Board C 100 kHz，MC02 250 kHz。

Board C 使用 [#273](https://github.com/StKooofw/RM-EC/pull/273) 的 `544bc457d68ede3fe6357c21b57dd5b15f212b4e`，MC02 使用 [#275](https://github.com/StKooofw/RM-EC/pull/275) 的 `ee96ea67afe778ca401735f4eeafd1a117da7b82`，后者与合入 `fb072091f0d6801833b311cc1d65b8e616f0aaf3` 同树。两板实例台架采用相同命令和载荷。写前分块正反双读与原件匹配。四次 Flash 均完成 Verify、整区逐字节核验、复位和静默启动。起始地址均为 `0x08000000`。

| 接收板 | 配置 | 涉及扇区 | 字节 | 试次首序号 | HEX SHA-256 |
|---|---|---|---:|---|---|
| Board C | Debug | S0–S1 | 21848 | 0x273D0020 | `6145473f1a18691b1e32ed3374eeefcfedd7f08603da0659bda002bb8c4845b0` |
| Board C | Release | S0–S1 | 18312 | 0x273E0020 | `9e2bae4132032bb4f827f43cd30549223b2a2b01f8b3c1cf3c2a49c3536d812a` |
| MC02 | Debug | S0 | 18704 | 0x273D0010 | `28c8e1bd1cca16e06be76e1acc5cce7182df6679fdbef4535b09309f123e1962` |
| MC02 | Release | S0 | 21932 | 0x273E0010 | `60f7f623c0f9357d6413e3f942e7e8a67bab397905951ffef57f3f540f9fbee2` |

接收端命令 7，另一板同配置依次执行 3、11、10。对应标准 ID 为 `0x6A0/0x6A2/0x6A1`，序号依次为首序号、首序号加 256、首序号加 1。12 笔均有匹配票据及控制器 ACK。每次试验的两类接收计数均为 `0/0 → 1/0 → 1/0 → 1/1`。中间一次接收序号和时间不变，读空时标前进。接收窗口内 MC02 代次与 RX epoch 为 2/3，Board C 为 8/15，未发生溢出、重同步、乱序或载荷错误。两端均回到静默。

独立复核 36 份 224 字节报告。其中 16 份活动快照在发送间隙暂停接收核，前后版本一致且为偶数，DHCSR 确认暂停，恢复后报告继续推进。保留 OpenOCD 暂停前状态未知警告（Board C 18 条、MC02 5 条）。不推算连续墙钟时延。#15 仍为 PARTIAL，未独立测量 ACK 槽、实际线路尝试次数、静默过滤、扩展及远程帧、异常 DLC 或 Bus-Off。

恢复前两板分别反向读取完整 Release，均与候选匹配。MC02 原件写回 Verify 通过，首次读回在 `0x0800CAC9`、`0x0800CAE9` 得到 EF、BF，预期均为 FF。暂停后续启动，首个定点脚本因缺少 OUTPUT 参数在连接前退出。修正后独立 8 位与 32 位定点读取符合预期，未再擦写。随后反向、正向两次完整 S0 均与写前双读逐字节相同，SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。首次差异原因 UNKNOWN。复位后 16 组运行正常、输出失能、CAN 静默。Board C 恢复后 S0–S1 与原件逐字节相同，SHA-256 `e81a4552e8fa954ffcde8d866f9b498202737a0103041a5de60ac3fb865b2c03`，3 组运行检查通过。两板 CFSR/HFSR 均为零。

原始目录 `out/can-pair-ee96ea6`。日志、配置、产物摘要和 36 份快照归档 `CAN-275-raw.zip`，SHA-256 `13af8b15b268431ae9bf215871b28ec7b07126c8bdfc6b948b9ec08b6933ae98`。整区备份与首次差异原始分块仅保留在本地。

## 2026-12-27 双板 CAN FIFO

[#270](https://github.com/StKooofw/RM-EC/pull/270) 固件 `6e18ed099d5f87febb7cc60b70e569aa5f80adb6`，合入 `189beb0fc92bd4cbb844409f909ef461332d6fbd` 同树。独立技术复审通过，Host CAN 4/4，push、PR、合入各 42/42。沿用下节两板隔离接线与 Horco 配置。实际板间 CAN1，执行器断开，现场确认供电稳定。Flash 均从 0x08000000 开始，Board C S0–S1，MC02 S0。

| 板卡与配置 | 字节 | HEX SHA-256 |
|---|---:|---|
| Board C Debug | 21812 | `cf398f55b42fbbcb7627a148775354e34e7c57211a7888c3c40b86c1f01060ec` |
| Board C Release | 18284 | `accdd6414bf532f34867e737a204191f34103485e390da7f087857c0ae5b7a4c` |
| MC02 Debug | 18696 | `6edb8a1a4a180379047e0f75fe323e82cf85573538a732710737f1662eb9f0c4` |
| MC02 Release | 21940 | `ffe6d8fb9f2c61da84c5c99269779019c746889fff9f070272e5d81d001bad3c` |

MC02 首次写前原始分块在 0x08017F31–0x08017F50 与擦除态尾部相差 32 字节，该试次中止。不同会话 8/32 位定点读取与原件匹配。改用 128 字节分块，正反两次完整 S0 逐字节匹配才进入写入。物理原因 UNKNOWN。原始差异、分块、保护与运行日志保留在 `out/can-overrun-4bb69ed`。

首轮四次烧录均 Verify、整区读回及复位启动成功。命令 7/9 两种构建双向基准均收到 16/16 个连续序号。命令 8/9 四次过载均暂停 250 tick，终态报告各记录一次溢出，Board C 重同步 4 步，MC02 9 步。12 批发送各记录 16 次控制器 ACK。试后两板均已恢复原件并核验。独立复核认可 28 份终态报告。40 行 LIVE 均跨发布，读空时标比同一行当前时间晚 11–28 ms，排除这些活动期读数。首轮 `CAN-270-raw.zip` SHA-256 `6c305e2eb38f5fce55db32167ceb2c4337d6d98d80553e8afc41831f19149dd8`。

相同固件只补测四个过载试次。每次在发送前、积压读空后和新段接收后，均在无发送间隙暂停 CPU，读取完整报告并恢复运行。独立复核 12 份 224 字节快照，前后序号相同、为偶数且与 BIN 一致，DHCSR 确认暂停，恢复后快照推进。Board C 的 halt 状态未知警告仍保留。15,000 tick 不等于连续墙钟时间。

| 接收板 | Debug / Release 试次首序号 | 控制器代次 | RX epoch | 重同步步数 |
|---|---|---:|---|---:|
| MC02 | 0x0271d001 / 0x0271e001 | 2 | 3 → 4 | 9 |
| Board C | 0x0271d002 / 0x0271e002 | 6 | 11 → 12 | 4 |

均暂停 250 tick，新增一次溢出锁存，读空时标晚于恢复取 FIFO 的时标。新段首序号为首批起点加 256，接收计数 1 → 17，末序号符合预期，仅有一次预期的跨段跳号。8 批各 16 次控制器 ACK，最终回静默。**控制器级 FIFO 溢出与同代次恢复 PASS**。不推算精确丢帧数、实际线速或独立 ACK 槽波形。静默命令 4、过滤负例和 Bus-Off 另验。补测 `out/can-stable-6e18ed0/CAN-270-stable.zip` SHA-256 `42567ac8b4204fdb48eeaf81c30d4be548b4cfd54e047d09fb2782a160d0f5d5`。

补测结束后两板再次恢复。Board C S0–S1 与 MC02 S0 的整区摘要和下节原件一致，恢复后各 3 组和 16 组运行正常，未见核心故障。

## 2026-12-27 双板 CAN 互联

[#268](https://github.com/StKooofw/RM-EC/pull/268) 的 `b9037d26d2590b7bacd5f43441e53ff31f3850b5` 与合入 `4bb69ed3f90838723539c0a835e5b6839cad3cd9` 同树。Host CAN 4/4、独立技术审查通过，push、PR、合入各 42/42。按[命令 7 与 3](../architecture/ra04-can-bench-validation.md#命令-7-双板互作-ack-对端)运行专用实例台架。Board C CAN1 与 MC02 P2 互连，Classic CAN 1 Mbit/s，执行器隔离。现场按说明书确认接线和终端，本轮无电阻或电压实测记录。Horco FW 2.1.0，xPack OpenOCD 0.12.0+dev-02228-ge5888bda3-dirty，HID quirk，Board C 100 kHz，MC02 250 kHz。

| 板卡与配置 | Flash 字节 | HEX SHA-256 |
|---|---:|---|
| Board C Debug | 21712 | `433267d37a132e66adb3fa89bdfb2c8e58352773dfe156c7743446eeb7198895` |
| Board C Release | 18208 | `521fd0c7a027f4233d8ca59b93f09751e23fd41cc227d146bf2a39e7744318ad` |
| MC02 Debug | 18596 | `65bf284c6060c7b438b3cf82c56d9400975fa2dfe0a67aeeb393b74ffddac890` |
| MC02 Release | 21780 | `d7ecf12c921139afb0c80c108750673a2f488cf589bfeae437131b54ab14ccc7` |

四次 Flash Verify、独立整区读回与复位静默启动通过。每种配置六次试验，Debug 序号为 `0x0268d001` 至 `0x0268d006`，Release 为 `0x0268e001` 至 `0x0268e006`。奇数由 Board C 发送，偶数由 MC02 发送。每次发送一帧标准 ID `0x6a0`、DLC 8。前两次及最后两次对端开启 15000 tick 普通模式窗口。8 次发送均记录单次 SENT、link_ack，接收端各收到一帧且首末序号准确，零数据帧提交。第 3、4 次对端保持静默，两种配置均为 Board C FAILED、MC02 UNCONFIRMED，均未报 SENT 或 ACK。恢复窗口内新帧双向成功。每次命令完成后返回静默。

控制器与对端收发及静默后恢复通过。#15 仍 PARTIAL。未采独立 ACK 槽、物理断线、过滤负例、过载、错误计数趋势或 Bus-Off 恢复时延。现场目录 `out/can-pair-155e211`，`CAN-268-raw.zip` 含 40 份快照和试次日志，SHA-256 `cd255f0ef1eaf877d8aabfa98563191c85de97910d9537b58d6a32cf7c9d5e5c`。

两板原件双读一致，切换镜像前以写后读回及反向独立读回核对完整扇区。恢复后 Verify 和独立读回逐字节匹配。Board C S0–S1 SHA-256 `e81a4552e8fa954ffcde8d866f9b498202737a0103041a5de60ac3fb865b2c03`，3 组 SysTick 推进。MC02 S0 SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`，16 组静默失能。两板均无 CFSR/HFSR 故障。

独立复核 20 对偶数快照，除快照号和当前时间外一致。Board C 的 20 次报告取样在请求 halt 时出现状态未知警告，保留原日志。四次静默对照均在 1 ms 内结束，停止原因为 `NO_STOP_REQUEST`。仅核对了对端前后静默，未取得零收包计数。未达到[正式 listen-only 判据](../architecture/ra04-can-bench-validation.md#命令-3-单帧发送ack-槽和对端接收对账)要求的等待超时，不计入超时通过。

## 2026-12-26 P4 接收启动顺序

MC02 异步发送台架与下节使用相同 p4.c、工具和无对端条件。旧版 Debug 每种场景的 USART2 ISR 均为 0x6000F4，Release 为 0x6000F0，包括尚未装载字节的场景。两者均有 RXNE，Debug 还有 NE。原启动路径先启用接收器再接通 PD6。修复 `33606472423a731396e79838360724faa478992c` 先接 RX，TX 和 DE 等到应答后才接入。未增加清空接收数据的操作。V1 和异步顺序断言在原实现上 6 项失败，修复后相关 Host 9/9。

| 配置 | 字节 | HEX SHA-256 | 采样 ISR |
|---|---:|---|---|
| Debug | 14660 | `b39d4a5eeca928282aaa0fbb3b5e033a1035ea7459e9db2bce634fb28cf3d3d3` | 0x6000D0 |
| Release | 17580 | `01e8d2a7b250f958bc0494aa9cec79b0555a5c3bff021a3a264a9400dd6605fe` | 0x6000D0 |

两套均完成 S0 双读、Flash 写入、Verify、整区独立读回、复位、12 场景各四份快照和回退前读回。24/24 终态及重启符合预期，采样均无 NE/RXNE。物理噪声来源、真实收包及波形仍未验证。

Release 回退前暂停时 CMSIS-DAP 计数预期 2、实收 54，分会话检查阻止擦除。随后 USB 未枚举。重连后确认身份、保护位、八段完整候选和暂停状态，单独恢复原 S0。两配置回退后均完整匹配 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`，各 16 组 Robot 静默失能。记录 out/p4-rx-order-fc490a0/p4-rx-3360647.zip，SHA-256 `d230bfc5ba2363b32418467672cc5c2739d8340f9d16082fd9def087538547f1`。

同一环境下以 `c792ea3b0a3142132cad26dbd1602e06580e8c62` 补测同步 V1。外置 v1.c SHA-256 `7f1f329cc0d8a2bb0a7cf55a27e83030733d323502c03bb2abc68f149f4acbc4`。Debug HEX `7d39bc772875d5b5fb7b44574d0bd4348e9d9324d74b29553e689ec07260ed1b`，Release HEX `66646269041ac9a840cf6aff56aa2842e7e0ae8434124b01609df694abc88766`。两套均完成 S0 双读、写入、Verify、整区读回和复位。每套交替启动只接收和允许发送各六次，5 ms 后空闲接收均返回 BUSY 且字节不变。只接收拒绝发送，允许发送时单字节调用成功。V1 占用时异步申请均被拒，停止后 PD4 低、时钟关闭、异步申请和释放成功。回退前后完整读回匹配，各 16 组 Robot 静默失能。out/p4-v1-c792ea3/p4-v1-c792ea3.zip SHA-256 `d2354b509561c2987831be8bace812e346616b356e7e1002e10625ee17bb5efd`。

## 2026-12-26 P4 发送终态 Flash 验证

沿用[发送终态试验](#2026-12-26-p4-异步发送终态与重启)的 `8fb7ba4091ca876255040a388d7ba5bf1768c008` 和相同 p4.c，改用原标准 Flash 构建。MC02 稳定供电，P4 和执行器断开。GNU Arm 13.3.1、xPack OpenOCD 0.12.0-7、Horco 2.1.0 HID 单包 250 kHz，禁用工作区。S0 双读、写入和 Verify、完整读回、复位启动、回退前后读回均完成。

| 配置 | 字节 | HEX SHA-256 |
|---|---:|---|
| Debug | 14648 | `f6736fd30e731754ca5c3103bb83f13e2f3d28e77fefffc077e0d540751d6a5a` |
| Release | 17544 | `354c573d53fa76580db33347eef6ab8605e42c76d0bc58f5a7739dee1ff73001` |

四种装载或完成状态各测到期、取消、停止，双配置 24/24。每套四次读取 12 行结果一致，清 TC 后隔离并显式恢复，新代次拒绝旧票据取消，新事务完成，停机后 USART2 时钟关闭、PD4 低。两次恢复原 S0 后各 16 组 Robot 静默失能。没有外部接收、DE 波形或真实周转时间证据。记录 out/p4-flash-8fb7ba4/p4-8fb7ba4.zip SHA-256 `e515180ce06aa22eecfbccaec4b7b03e2a2311aa8fd21887ece0233fee40f1dd`。

## 2026-12-26 Robot 静默 Flash 故障恢复

源 `9845c07d6d13e41bdcc4606794aab8d9970612d3` 标准 robot 预设。GNU Arm 13.3.1、Horco 2.1.0 HID 单包、xPack OpenOCD 0.12.0-7 工作区关闭。Board C 100 kHz S0–S2，MC02 250 kHz S0。现场确认稳定供电，执行器及外设断开，未重新测压。写前全区双读匹配。每套 HEX 有一处 3 字节空隙，按擦除态 0xFF 展开后与 ELF 一致。写入、Verify、独立整区读回、复位从 Flash 启动，VTOR 0x08000000。

| 配置 | HEX 有效字节 | HEX SHA-256 |
|---|---:|---|
| Board C Debug | 39641 | `ad934f7dde2eb0e38f538f73deaba201efb2543adf29ee9b1585e64e32e78fa7` |
| Board C Release | 34469 | `fe4109536fff28b5520aaac097f879bd7c263f259c70122057ef5588ec12b387` |
| MC02 Debug | 35473 | `0aeb49d6a6efd0761bc6f0c2645d27e47a9bbd38035a388f8fbfd534cef30a10` |
| MC02 Release | 44373 | `5bb8eba68c767d63e1ddd3c3e3aac9c17d1b35d31dc3ce8fbb27bdc5c415eb43` |

每套先后屏蔽 DBUS、裁判、两路同时的接收中断，每次恢复运行 300 ms 后核查。各端口均累计两次重启成功，末次故障 7。另三次令 CAN1 或 FDCAN1 进入初始化模式，确认后恢复 CPU，400 ms 后检查。启动代次 1 → 2 → 3 → 4，额外观察仍为 4，末次故障 8，静默位保持。未测精确恢复延迟。

每套注入前后各 16 组，共 128 组任务计数前进、系统状态 5、输入等待、CAN 静默、32 位 arm 为零、失能、四轮零目标、CFSR/HFSR 为零。回退前核对候选，回退后逐字节匹配原镜像。Board C 原 48 KiB SHA-256 `523f6a65fb7238b43aba0ac49294c8533de9158555da77f905c0b56b0b65dc99`，各三次 SysTick 变化。MC02 原 128 KiB `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`，各 16 组 Robot 静默失能。

本轮未测 921600 预设、物理断线、真实输入、总线 ACK、Bus-Off、P4 或带载输出。原始记录 out/robot-flash-9845c07/robot-9845c07.zip SHA-256 `9a8e714f9dec37fdc6307c29e13bca57031e2ca0789138cdd19462be4035cd2c`。

## 2026-12-26 电机内环回从 Flash 启动

`9845c07d6d13e41bdcc4606794aab8d9970612d3` 的外置 can_motor_loopback.c，公共 can、motor、dji_motor。供电稳定，执行器及外部总线断开，未重新测压。GNU Arm 13.3.1，xPack OpenOCD 0.12.0-7，Horco 2.1.0 HID 单包，工作区关闭。Board C 100 kHz S0/S1，MC02 250 kHz S0。写前整区双读、Flash 写入和 Verify、写后读回、复位运行、回退前后读回均完成。Board C Debug 首份备份在 145 片后中断，未进入写入，保留部分分片后重新完整双读。MC02 分会话确认暂停和擦写。

| 配置 | 字节 | HEX SHA-256 |
|---|---:|---|
| Board C Debug | 22096 | `b3394c6c74ad09615d5e7013d21970061687155d89bdafd9e414ab6ac101f011` |
| Board C Release | 18480 | `11a86390069e7351cc19f620eec2d1a40d6893ae83878d6f33270d7ab05c5ab2` |
| MC02 Debug | 19284 | `6ac20bde5b4d3ccbdb51340f870f6119a479a504cd7ed074574a54a095c6ca99` |
| MC02 Release | 22088 | `82ea8892c81cc182833bfb2308ce96bac0e2df9ea51d593fa3c5e40c2e3bdfc3` |

四套各三轮合成反馈，均在重新使能前拒绝命令，内存计算结果为 36、34、32，50 ms 时效到期后在 55 ms 检查点确认失能、PID 停止和命令清零。每套四次任务结束快照，时基推进，初始化、执行、停止和释放均成功，CFSR/HFSR 为零。未向外部总线发送控制命令。真实 ACK、断线、负载和独立开发者操作未验收。

Board C 原镜像 32 KiB 两次完整匹配，各三次 SysTick 变化。MC02 原 S0 两次完整匹配，各 16 组 Robot 静默失能。原始记录 out/motor-flash-9845c07/motor-9845c07.zip SHA-256 `60577c56be0c0d5c5c32d1c7942705f6da61ae3b36d9226d3930308ebf12c15c`。

## 2026-12-26 Topic 与 Daemon 从 Flash 启动

外置 topic_daemon.c，源码 `99e8fba6cdb8a37035393802715c47cf9964a4ba` 与 #264 合入 `9845c07d6d13e41bdcc4606794aab8d9970612d3` 同树。供电稳定，外设及执行器断开，未重测电压。GNU Arm 13.3.1，xPack OpenOCD 0.12.0-7，Horco 2.1.0 HID 单包、无工作区，Board C 100 kHz，MC02 250 kHz。Board C Debug S0/S1，Release S0，MC02 均为 S0。各自整区双读、写入、Verify、完整读回、复位，VTOR 为 0x08000000。

| 板卡配置 | 字节 | HEX SHA-256 | 稳定双读 | 完整恢复 |
|---|---:|---|---:|---:|
| Board C Debug | 18168 | `69019e578d3e81c80ef93896bc09d3ac01ad1b726abcd7f14263e234f6bc69a8` | 58/64 | 5 |
| Board C Release | 15020 | `d277965d8b9e299cbfdde1d3b1b8a2f1ecbefb2944364b8fcf5cd1a233076a2c` | 59/64 | 7 |
| MC02 Debug | 14188 | `31653e50df2b9dcc185bcc7a19271e72441daf1cdb59039750a84e2d1c4c1055` | 64/64 | 12 |
| MC02 Release | 15724 | `135805e64ca92919db370ab6ac3d325f66a24dcf38d02444b677863d911cf986` | 63/64 | 10 |

周期 500 ms，时效 100 ms。244 对一致样本验证在线应用值、超时清零和撤权、新数据触发恢复与显式启动。12 对跨更新的读数排除。全部 256 对核心故障寄存器为零。未测断电重启、外部执行器或独立换手。

MC02 Debug 暂停后、写入窗口前出现 CMSIS-DAP expected 2, got 54，OpenOCD 重新识别后继续。整区独立读回一致，首次单独 Verify 在 CPU 状态检查退出，显式 poll 确认 DHCSR=00030003 后独立 Verify 成功。Release 分会话确认暂停和擦写，未复现。物理原因未定。

回退前后全区匹配。Board C 两次各三组 SysTick 变化，MC02 两次各 16 组 Robot 计数增长且 CAN 静默、输出失能。原始分片及运行独立复核通过。out/topic-flash-99e8fba/topic-99e8fba.zip SHA-256 `0ba98650aec53a4d561f4f7a53c8551880ca72c0d7c519c3c2be5f1b6a227a53`。

## 2026-12-26 ADC 转换失败保护

外置 sensor_guard，源码 `15bef684d886764a48498296c845e7388ba20b3a`。现场确认供电稳定、执行器和外设断开，未重新测压。GNU Arm 13.3.1，Horco 2.1.0 HID 单包，Board C 100 kHz、MC02 250 kHz，xPack OpenOCD 0.12.0-7 禁用工作区。四次均完成写前整扇区双读、Flash 写入、Verify、整区读回、复位启动、观察、回退前读回和原镜像恢复。

| 板卡及范围 | 配置 | 字节 | HEX SHA-256 |
|---|---|---:|---|
| Board C S0/S1 | Debug | 20224 | `3f151b8b539b455ba68160e1962ad4f621786f5b36c89dac674af494f94ea954` |
| Board C S0/S1 | Release | 16696 | `c8ef9d3bc66e88618158687cf0f92a2bf39957721a47010caae4bd4e8427a3f9` |
| DM-MC02 S0 | Debug | 15724 | `6dc3bcecc6342457356ca87a65daf25ee8f6423a844696e8eee8f3d73a3ee182` |
| DM-MC02 S0 | Release | 17056 | `d0c887eeec48f2ddda6af4a791820b02fca6326099c3ca31a9f5a777be6236ed` |

每套 18 组观察。先验证显式使能、暂停超时和恢复，再分别在运行、就绪、运行时切断 ADC3 或 ADC12 时钟。12/12 次有效样本数冻结、错误数增加、输出关闭、引脚读低、拒绝使能。恢复时钟后仅回 READY。再使能后清 TIM5 或 TIM12 的 CEN，4/4 次锁定 FAULT，拒绝重启。所有观察的 CFSR/HFSR 为零。通知合并与超时前错误由 Host 回归覆盖。现场未测精确停机延迟、外部波形、负载或标定。

Board C 原 32 KiB SHA-256 `e81a4552e8fa954ffcde8d866f9b498202737a0103041a5de60ac3fb865b2c03`。Debug 回退 Verify 后 restored216 未完成，另起只读会话 rechecked 全部 256 片匹配，未重复写入。两配置回退后各三次 SysTick 变化。MC02 原 128 KiB `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`，两次回退均完整匹配，各 16 组 Robot 计数前进、CAN 静默、输出失能。

原始分片、配置、镜像和运行日志经独立复核，保留于本机 out/adc-failure-fff7605/guard-15bef68.zip，SHA-256 `5040cafda3daea386fa83ae4d8eea9e31b57c40ff663517b4dd19c8379a4d5e3`。

## 2026-12-26 MC02 DMA 失钟恢复

`b12eb97e573efc4457402ff2e97a4f8a75e78ea0` 的 dmmc02-bmi088-dma 独立台架。沿用现场供电稳定、执行器和外设断开的确认，未重新测压。GNU Arm 13.3.1、Horco 2.1.0 HID 单包 250 kHz、xPack OpenOCD 0.12.0-7，工作区关闭。两配置分别完成保护位检查、S0 双读、仅擦写 S0、HEX Verify、128 KiB 独立读回、复位和 Flash 启动。

| 配置 | HEX SHA-256 | 完整候选 S0 SHA-256 | 恢复后快照序号 |
|---|---|---|---|
| Debug | `74bfc4df5151454467ae8c4e3e462eed60aefb2cfbaa8899d5d28cff77a69928` | `cbf195568f2186a2959d9714cc0ae0d237c9d5c91f649c6a95f72f448cf0d0ea` | 239→435 |
| Release | `fd85dd7b9873f6c3750d594f1e21c35b720975bd616fa292a138f136bb219091` | `ff49f18493cf5a0ce9b420c5e1f96ea9d48a22ec9e09250ab1e12823d097e84e` | 239→447 |

在持续采样期间每套三次清除 SPI2 时钟使能。六次均报告硬件错误 7，旧样本无效、完成时间清零。任务自行释放总线、重新启动并发布新样本。每套末次启动计数 4、释放计数 3，停机时传感器休眠命令失败的状态 7 保留。CCR 为 0x50200，D-Cache 开启。恢复后各 16 组请求均获应答，88 字节双读一致、序号前进、采样与发布同毫秒、无核心故障。未证明失钟瞬间恰在某次 DMA 传输之中，不覆盖物理断线或姿态标定。

两次回退前均复读候选，回退后 Verify、完整 S0 比对和各 16 组静默失能检查通过。原 S0 SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。外置 dma-clock-1fbe024/dma-b12eb97.zip SHA-256 `2ba788d1b8089ce9f004734d9462612b322a0eec70dc3b1eff6f652dab544175`。

## 2026-12-26 BMI088 失钟恢复

外置 bmi088_app.c 和 bmi088_example.c，轮询 SPI，稳定供电，执行器与外设断开。GNU Arm 13.3.1、Horco 2.1.0 HID 单包、xPack OpenOCD 0.12.0-7，Board C 100 kHz，MC02 250 kHz。读到新鲜样本后清除 SPI1 或 SPI2 外设时钟使能位，连续三轮。核对 valid 清零、硬件错误 7、样本完成时间清零、has_sample=false，随后检查时钟恢复、启动次数递增、新鲜样本序号前进和核心故障为零。停机时无法发送休眠命令，last_release_status 保留 7。总线已释放并可重新申请，不认定传感器休眠成功。分次读取可能跨样本，不用于证明同代快照、精确恢复时延或线侧波形。

Board C 基线 86472fa 的 Debug SRAM 首轮出现超时 4，原始断言未通过。Host 复现 SPI1 失钟时 abort 误报成功。修复 `21eaadc143f3f6f1704d97accf8a32caa5bd2f89` 的 Debug/Release SRAM 各通过 3/3，恢复后各三次 SysTick 变化。正式 Flash Debug 写前反向读取在 0x08003500 失败，随后 CMD_INFO 失败，该次未写入。保留 board-debug/before-b.log。重连后第二次反读在 0x08000200 再次中断，仍未写入。探针靠近并重连后使用 128 字节读块、150 ms 间隔和每会话最多 24 块的方式从头完成两配置。无法据此单独归因于距离或分块。

| Board C Flash | HEX SHA-256 | 涉写整扇区合并 SHA-256 | 恢复试次 |
|---|---|---|---|
| Debug S0/S1 | `a5d89e511d387b2f4eeb1e48b292d50b0900d634555bafc20085b442d5cf597e` | `b172f713c5cd1cc006a68db558373abd9690c0a8b0375c07e393edd4ee99321a` | 3/3 |
| Release S0 | `aba788a4e2e8c3b6ccaf9eb3e915872cb09bcbc097d37fd6c02eab4e0ccd8aaa` | `906c6f3ede3fba2afb810e1a2813e28c1d6d9d579177515afdf5ca615ba85e46` | 3/3 |

两配置独立写前双读、HEX Verify、涉写整扇区比对、复位运行、回退前反读、恢复 Verify 和整扇区复查均通过。各三次 SysTick 变化且无核心故障。外置 imu-recover-86472fa/board-c-21eaadc.zip SHA-256 `e54b43169b7a66c9f84f12d940b43ed9a8290485454b22f0cd0f97a93f04758b`。

MC02 源码 `86472faa043571e2bcd1208f03a700a1c8c2ae46`。Debug SRAM 首轮反向读取错帧，预期 0x05 收到 0xff。未启动该次候选，恢复原程序后拆分读回会话。Debug/Release 均正反读回一致，各 3/3，物理根因未知。另行执行下列正式 Flash 验收。

| MC02 Flash | HEX SHA-256 | 写入后 S0 SHA-256 | 恢复试次 |
|---|---|---|---|
| Debug | `df8840d8b9f7de67cc24e74ce0990a5a4adb2abe07c6273fc7aeb17b1ae8594c` | `9f7f6e4da17138df9cd05cb6c789d79efa8ec6f3de0df9b4e468f64a5cc8cc1c` | 3/3 |
| Release | `3bb9554690066247389d0f1add1af6de50ddc44a640bdf9e83354c4490d5b9a0` | `e06c8422b0f6a8ebd7910a295f73a30149415b3426a14f226f342582b8052777` | 3/3 |

两配置分别核验身份与保护位、全 S0 双读、单扇区擦写、HEX Verify、全 S0 比对、复位和运行。回退前复读候选，恢复后 Verify、完整 S0 比对及原程序各 16/16 通过。原 S0 SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。外置 imu-recover-86472fa/mc02-86472fa.zip SHA-256 `9886f51f69188e3d9806190cceb8d8fca84642620e97daff16488092213cb916`。

## 2026-12-26 运行中 PWM 失效

`982db3aa4fd0bdaf5869a0b45aa696501e531f90` 的 sensor_guard.c 原样外置，选择 adc 和 pwm。两板稳定供电，执行器与外设断开。Horco HID 单包，Board C 100 kHz，MC02 250 kHz，xPack OpenOCD 0.12.0-7。GNU Arm 13.3.1，单独重链接到 SRAM，分段读回一致后启动，未写 Flash。

| 板卡与构建 | SRAM BIN SHA-256 |
|---|---|
| f407 debug | `3da33fb5bc21965f294fa61d5e9b7a050d6880c460d1198c7721feef1534d3a6` |
| f407 release | `c1c406b78ef679b75ecfb5a7f3d9d3c1a97622d708baa16d6b3290f3b85c7f29` |
| dmmc02 debug | `6e4bf545d7d0db1019d76f62d268c68dd670ae2a090dfd91cb1c91480b5f326f` |
| dmmc02 release | `68fb019ff2bc75a24943b2dd695d6f1bce76d679fb0d2ba4cca0c421642b69a4` |

四套均从 READY 显式启动，暂停 ADC 发布后 SAFE_STOP，恢复发布后只回 READY，再显式启用。两次 RUNNING 采样间新数据增加。清 TIM5 或 TIM12 的 CEN 后，观测到硬件错误 7、FAULT、许可 0，PH10 或 PB15 的 IDR 和 ODR 均低。再写使能仍保持故障，CFSR/HFSR 为零。驱动已锁存故障，不能将低电平采样解释为 Runtime 禁用回调确认成功或连续波形证明。复位后 Board C 各三次 SysTick 变化，MC02 各 16 组原程序检查。归档 guard-982db3a.zip SHA-256 为 `62fdfb98281a6f20a1f6df8656aa84e687dcdf5b1402467e959abf8873d3d22c`。

## 2026-12-26 PWM 输出路径失效

基线 `0d28fda4f612eb46d3eeb7ebfa27e5fb935664e4`，修复 `989c277460e56032030da31933f72df899710f08`。外置 pwm.c SHA-256 为 `92e8b640ee0727eeb6acbf7c10716a4fe28631132a48c5575ff80025a1dc5be6`。使用板载输出，供电稳定，外部负载与执行器隔离。GNU Arm 13.3.1、Horco 2.1.0 HID 单包 250 kHz、xPack OpenOCD 0.12.0-7。SRAM 装载，未写 Flash。

六种注入依次为首次启用前关闭时钟、重复启用或更新占空比前关闭时钟、清计数器使能后重复启用、清通道使能后更新占空比、清引脚复用号后重复启用。前三项在解除初始化前由夹具恢复时钟。每次检查返回码和 GPIO 模式、电平，随后释放、重新申请、启停并再次释放。

| MC02 TIM12 CH2 | SRAM BIN SHA-256 | 实测 |
|---|---|---|
| 基线 Release | `46b88a42cdc28bec307bf663d03078b6275950f6633ed6636ecea560425991af` | 六项均误报 OK，PB15 仍为复用模式，其中三项采到高电平 |
| 修复 Debug | `a58f6d9e380f77c0a220e6f5e71c097b9333b238c803f63bf155a154bf68771b` | 6/6 |
| 修复 Release | `729b3b7a88d5294ae77120141d0bc624e4b85ec1016fb2a88c99755e43bf5a13` | 6/6 |

MC02 三套均正反向分段读回一致，每套四次读取同一批结果，心跳前进且核心无故障。修复后均返回 HARDWARE，PB15 为 GPIO 输出，ODR、IDR 均低，故障保持至释放。重新申请后可启动计数器和通道，最终关闭时钟且引脚读低。每次复位后原 Robot 各 16/16 安全运行。未测外部波形或持续高电平时长。原始记录在 `out/pwm-health-0d28fda/`，MC02-PWM-989c277.zip SHA-256 为 `ff7791c72a0cafa2195974d08907bbdd8c064bdeb2d1f82336cfd94054358d9e`。

Board C 基线 SRAM Release `e8ed7449ff5e16a21808cffe2a9e442810e8bb85b74c48c04a45e5dd82dc2d3f` 读回、启动成功，首次读取结果区发生 DAP 错帧，预期 0x05、收到 0xff。随后 CMD_INFO 失败，最初的采集与恢复会话均失败，保留原日志。稍后 100 kHz 只读重连确认 VTOR=0x20000000，CPU 运行且核心无故障。按每次五个字分块取回同一次基线试验的结果。六项均误报 OK，PH10 仍为复用模式，其中四项采到高电平。复位后确认原程序运行。详见 ram-before-f407-release/field 下的 health-100、split100、recover100 和 original100 日志。无法单独归因于时钟或读块大小。

| Board C TIM5 CH1 | SRAM BIN SHA-256 | 实测 |
|---|---|---|
| 修复 Debug | `da08903f0569012c790c32fd165cda162ac06665ca3ce85f98be294557cea9e8` | 6/6 |
| 修复 Release | `5564aae441f3c0493ead2c03635bf1d380b5f7683ebbe41d72e63105222f9e08` | 6/6 |

Board C 两套修复版均使用 100 kHz，分别装载并完整正向读回一致。每套四次读取同一批六项结果，均返回 HARDWARE，PH10 切为 GPIO 输出且 ODR、IDR 低，故障保持到释放。重启计数器和通道成功，停机时钟关闭、引脚读低。基线及修复版每次复位后均有三组变化的 SysTick，CFSR/HFSR 为零。BoardC-PWM-989c277.zip SHA-256 为 `779f5092820f2f8514c9e88122bfbc94d80646543b5b8f169c55b6feab45ad0d`。未测外部波形、负载或连续监测时延。

## 2026-12-26 双板电机示例内环回

源 `8fb7ba4091ca876255040a388d7ba5bf1768c008`，外置副本与工作树 [can_motor_loopback.c](../../robots/starter/can_motor_loopback.c) 逐字节一致，与 Git 对象仅 CRLF/LF 不同。使用 can、motor、dji_motor，GNU Arm 13.3.1，xPack OpenOCD 0.12.0-7，Horco 2.1.0 HID 单包 250 kHz。供电稳定，外部总线和执行器断开。四套标准工程构建后重链接至 SRAM，Board C 正向、MC02 正反向分段读回与载荷相同，未写 Flash。两套 Release 均与历史载荷不同，已重新实测。

| 配置 | 字节 | SRAM BIN SHA-256 |
|---|---:|---|
| motor-dmmc02-debug | 19284 | `58fd4f8d3c062a35ebd21f32151855438c335664fbda0d753a253b3c16cfb095` |
| motor-dmmc02-release | 22088 | `359dc1f84adc9600cbab9bf49f394c3a57fa2f75d8e95aae2b698bf3a649f04e` |
| motor-f407-debug | 22096 | `7a6e0c167c9720f1b1de687fcb977f6dbc57bb4a8d981c6198e47c541877d23d` |
| motor-f407-release | 18480 | `a85da3261aa825a96c001618747c3492db8dc156cfe6f94a2433208108d81c5d` |

每套 CAN1 或 FDCAN1 内部环回三次合成反馈，DJI 解码后交给通用电机服务。使能前请求均拒绝并返回零，显式使能后 RAM 计算值依次为 36、34、32。每轮在 55 tick 检查时均已离线、失能、PID 停止，后续请求被拒绝且返回零。四套共 12 轮，每套四次快照读取同一批结果，任务结束标志置位、初始化、执行、停止和释放状态均为 OK，系统 tick 前进且核心无故障。复位回原程序后 Board C 各三次 SysTick 变化，MC02 各 16/16 组静默失能。

本次未测真实总线 ACK、Bus-Off、电机、负载及精确失能时延。独立队员新建应用和操作回执仍待验。日志位于 `out/motor-example-8fb7ba4/ram-motor-*/field/`，本地 Motor-8fb7ba4.zip SHA-256 为 `6994f4fa7d2420db379c0ba92ab5f9878a9c348a2f1bcc378b34d3340278ecfd`。

## 2026-12-26 P4 异步发送终态与重启

#16，DM-MC02 H723，源 `8fb7ba4091ca876255040a388d7ba5bf1768c008`，供电稳定，执行器、P4 对端断开。Horco 2.1.0 HID 单包 250 kHz、xPack OpenOCD 0.12.0-7、GNU Arm 13.3.1。外置 p4.c SHA-256 为 `27cc22dcfd7c76cb87f66b8dd313c60f739da624918bcefc04fa3e4017744ee5`。两套均从 0x24000000 正反向分段读回匹配后执行，未写 Flash。

| SRAM 载荷 | 字节 | BIN SHA-256 |
|---|---:|---|
| Debug | 14648 | `d88f225b3f170780efa192a3a394a0df2a5b5cb0784df97ec4e7ab27a9bf3b7c` |
| Release | 17544 | `808d30d42db9eed8dc69b35989a3bf61f5630cf4c38e85f8dde338ce7bf57659` |

每行依次测试 5 ms 到期、3 ms 时取消、3 ms 时停止。后两项请求期限为 100 ms。两套共 24/24 个场景符合预期。

| 结束请求时的 MCU 状态 | 终态 | 已装载 / 已确认字节 | 结束原因 |
|---|---|---|---|
| 未装载 | INTERRUPTED | 0 / 0 | 分别保留超时、取消、停止 |
| 两字节仅装入首字节，TC 已置位 | INTERRUPTED | 1 / 1 | 分别保留超时、取消、停止 |
| 单字节已完成且采到周转 | COMPLETE | 1 / 1 | 完成优先，NONE |
| 首字节完成后主动清除 TC | FAULT | 1 / 0 | 分别保留超时、取消、停止 |

最后一行保持 pending，下一次服务时已过 3 ms，超过 2 ms 中止窗口，确认隔离后显式恢复。此项模拟完成标志丢失，不能据此判断线侧是否发出字节或推算精确响应时间。每次终态与原票据匹配，重复领取返回 BUSY。释放后新代次拒绝旧票据取消，新单字节事务完成且确认周转，停机后 USART2 时钟关闭、PD4 低。

每套四次读取同一批结果，心跳前进且 CFSR/HFSR 为零。两次复位后原 Robot 各 16/16 组静默失能。原始日志见 `out/p4-end-8fb7ba4/ram-{debug,release}/faults/`，本地 MC02-P4-end-8fb7ba4.zip SHA-256 为 `e3cfb30be3949546a073add2a5c3e5b72cb54eadf41d5ab2c85782ac2c9104f3`。真实对端、最短周转间隔、方向波形、A/B 释放及业务确认均未验证。

## 2026-12-26 P4 发送失效保护

#16，DM-MC02 H723，源 284019dba7c5c89c2fac2c2dd5f1c0f0d86ae85f。现场确认供电稳定、执行器和外设断开。Horco 2.1.0 HID 单包 250 kHz，xPack OpenOCD 0.12.0-7，GNU Arm 13.3.1。外置应用 p4.c SHA-256 为 `a6b2ac2eb208f8deb6ac7f752f016c1a156d0ed53b3dbeb5081ffd7b81e28590`。两套均在 0x24000000 装载，正向、逆向独立读回逐字节一致，未写 Flash。

| SRAM 载荷 | 字节 | BIN SHA-256 |
|---|---:|---|
| Debug | 14984 | `87a039c3b20db438ac821e1a4914b691d3cb33e492ec26a3285aa765e938fa78` |
| Release | 18304 | `a11cd774b06d5b033a33cdb37cee31f9b9747d4405e9319a39eb71826083f374` |

每套分别清 TE 或停 USART 后清 DEM 再恢复 CR1。V1 在发送前注入，异步在两字节或单字节事务装入首字节 3 ms 后注入，再等 5 ms 调用服务。读到 REACK、TC 均已置位，TEACK、DEM 中指定的一项丢失。12/12 次返回 HARDWARE，USART2 时钟关闭，PD4 读低。异步 8/8 次进入 FAULTED，取得 TX_FAULT、loaded=1、tc_prefix=0、隔离确认，恢复并释放成功。每个场景重新启动 V1 单字节本地发送成功，停机后再次确认门控与 PD4 低。

每套四次读取上述同一组结果，心跳前进，CFSR/HFSR 为零。复位回原 Robot 后各 16/16 组静默失能。未测位传输中途失效、引脚波形、A/B 高阻和对端交付。原始日志在 `out/p4-tx-af07d8f/ram-{debug,release}/faults/`，本地 MC02-P4-284019d.zip SHA-256 为 `d3d7c5ef1938370649da581d56b22aedbc26febc0d58fd927eb7af065ffb0901`。

## 2026-12-26 Robot CAN 自动恢复

#15，使用下节双串口试验中相同的 0367d62 双板标准 Debug、Release 四套 SRAM 载荷和工具环境，未使用 921600 预设。每套单独装载并核对读回，执行器及外设隔离，未写 Flash。

三次分别在暂停 CPU 后请求 CAN1 进入初始化模式，5 ms 后读回确认再恢复 CPU。Board C 置 MCR.INRQ，MSR.INAK 置位后由 Robot 恢复至 0，BTR.SILM=1。MC02 的 FDCAN1 CCCR 从 0x1060 到 0x1061，再恢复至 0x1060，MON=1。每次恢复执行 400 ms 后检查，成功启动代次均为 1 → 2 → 3 → 4，额外等待 400 ms 仍为 4。状态 OK，最近故障保留为 RMEC_CAN_UNEXPECTED_INIT（8）。12/12 次自动恢复，未测精确时延。

后续 64/64 组任务计数前进，CAN 静默、请求清零、失能且四轮零目标，CFSR/HFSR 为零。复位回原程序，Board C 各三次 SysTick 变化，MC02 各 16/16 组安全运行。未验证总线 ACK、Bus-Off、线侧波形或真实负载。

独立复核原始记录 `out/robot-recover-0367/ram-*-robot-*/can-init/`，本地 Robot-CAN-0367d62.zip SHA-256 为 `8ad6c493025a11b266a7501ef2c776b2314f2c18ced39d13aed9dbcb40f997b7`。

## 2026-12-26 Robot 双串口自动恢复

源 `0367d62f8f8ee3054b9aaa6235b8bc4a87a968a9`，#14、#256。GNU Arm 13.3.1，xPack OpenOCD 0.12.0-7，Horco HID 单包 250 kHz。供电稳定，执行器与外设断开。以下为 Robot 静默应用重新链接的 SRAM 载荷。Board C 正向读回、MC02 正反读回均匹配后启动，未写 Flash。

| 配置 | 字节 | SRAM BIN SHA-256 |
|---|---:|---|
| f407-robot-debug | 39644 | `f422678b2e45bc9e9d917198e73a0c559a5e07290fa4237767f15857f562f4a3` |
| f407-robot-release | 34472 | `418b0ecee45c94efaafdecf9e96b820a2229dca890bcd5ad31706ebe00a16277` |
| dmmc02-robot-debug | 35476 | `8bb08f24521f31519ec9d13dcfe5bec6340d1205f19d6dc52b98bdde8a59fdeb` |
| dmmc02-robot-release | 44376 | `f7f596a4af78a8b0f243516526284f67d71e61f08624dee8eced12593f288f0c` |
| dmmc02-robot-referee-921600-debug | 35476 | `48cfd0e366982f20fc58d7e136716a600c852de758a908b307da0877bd36362d` |
| dmmc02-robot-referee-921600-release | 44404 | `4436fe61836bad20d16afe3f58823d775b1832cf164eb1541402cbdf233f633b` |

每套依次在暂停时禁用 DBUS、裁判、两路的 NVIC 通道，逐位确认后恢复执行。F407 使用 USART3/USART6（IRQ 39/71），H723 使用 UART5/USART1（IRQ 53/37）。每次恢复运行后等待 300 ms 再检查。Robot 自行恢复接收，两个端口的累计尝试数与成功数均依次为 (0,0) → (1,0) → (1,1) → (2,2)，健康端口未连带重启。故障码 HARDWARE，重启结果 OK，两个 NVIC 通道均重新启用。再等 300 ms 计数不变。六套配置的 18 个有效场景共 24 次端口重启。上述采样不能给出精确恢复时延。

MC02 裁判 921600 预设在启动、三次故障恢复和末次复查时均读到 USART1 BRR=69、PRESC=0、CR1=0x25。未测线侧速率及吞吐。高速 Release 首轮在第一次暂停后出现 CMSIS-DAP 计数错帧 2/54，虽有恢复计数但未完成连续采样，不计通过。复位确认原程序后，同一载荷重新双向读回、启动和完整注入。补测从第一次暂停起关闭注入会话的后台轮询，显式检查暂停位。另开采样和恢复会话。故障物理来源仍未知。

每套随后 16 组任务计数前进，输入 WAITING，CAN SILENT，32 位使能请求为零，输出失能、四轮零目标，CFSR/HFSR 为零。复位回原程序后 Board C 各三次 SysTick 变化，MC02 各 16 组静默失能。未接入真实 DBUS、裁判帧或外部负载，未验证恢复后有效输入重新使能、采样间瞬态或 Flash 冷启动。

原始材料位于 `out/robot-recover-0367/ram-*-robot-*/faults/`。高速预设的 Release 补测在同级 manual-poll。request.log 为故障过程，observe.log 为后续采样，original.log 为原程序恢复。
本地证据包 Robot-UART-0367d62-all.zip，SHA-256 为 `759b7840a4e0b9da561919a4c60f7922c40f42b9390fef64b279671de3703c6b`。六套配置已独立复核日志，包含高速 Release 失败与完整补测。

## 2026-12-26 无中断时读取接收队列

#14，3a94b4140b8019c58ca56db480d0529fcd9aae16，GNU Arm 13.3.1，Horco HID 250 kHz 单包，xPack OpenOCD 0.12.0-7。现场稳定供电，执行器与外设断开。外置应用 `out/rxpoll-569190f/uart.c` SHA-256 `e93090fc1a2aaa496fce3458b33e518d1032d323eb738714f8aff22948e97a39`。双板 Debug/Release 已构建，运行仅 SRAM Release，未写 Flash。

| 目标 | SRAM BIN SHA-256 | 读回 | 重启后 20 ms |
|---|---|---|---|
| F407 USART3 | `2ea35a8f65f4972d1a60d052c2522e4136b9232f8fde9528634e49fc1355b9e5` | 正向匹配 | 无事件 |
| H723 UART5 | `b84800487dce74b5863fd80b8fd629514ff5c83065edafe4b77371ea876b201b` | 正反匹配 | 一个 IDLE |

各有效试次只关闭对应 NVIC 通道，不挂起 IRQ。20 ms 后 RE 与接收中断源仍开，NVIC 关闭，状态快照仍为 RUNNING。首次 drain 返回 HARDWARE、一个未知丢失的硬件 GAP，状态变为 FAULTED。停止、释放、重新初始化和启动成功，代次 1 → 2。每份报告读取四次，心跳前进，无核心故障。Host 另验证已有字节被丢弃。无法据此判定无调用时的主动探测、线路断开或真实收发。

原始日志在 `out/rxpoll-569190f/ram-uart-{f407,dmmc02}-release/`。Board C 使用 field，恢复后 3 组 SysTick 变化。MC02 首轮 field 在读取 DHCSR 时出现 CMSIS-DAP 计数 3/44 错帧，未取得有效报告。split 以相同 BIN 分五段读取静态报告，每段 8 字，间隔 80 ms，心跳单独变化。两次均复位回原 Robot，分别 16 组静默失能。分段对照不确定错帧物理来源。

## 2026-12-26 异步 UART 接收中断丢失

#14，源码 77ebace689d75b54538e6bbb30a2e40eed26e7dc。GNU Arm 13.3.1，OpenOCD 0.12.0-7，Horco HID 单包 250 kHz。现场供电稳定，无执行器及外接对端。外置应用 `out/rxirq-c246a52/uart.c` SHA-256 `f717ddbdeb70a3906c388a745b9fd89faa4875f499544572b7584941f982f878`。两板 Debug/Release 构建通过，实测仅 SRAM Release，未写 Flash。

| 板卡 | SRAM BIN SHA-256 | 注入前及重启后 CR1 | 再启动 20 ms 排空结果 |
|---|---|---|---|
| F407 USART3 | `738754887fa310e5ada1b151636ccd5af998fdcf943b0f60090cc3aacb37c720` | 0x3534 | 无事件 |
| H723 UART5 | `b42df953bc6780d1d4bd753669cc23549fc69c2b9d9a9b9aec8c760535e67710` | 0x1535 | 一次 IDLE，无数据 |

每板单次清除 RXNEIE（H7 RXNEIE_RXFNEIE），保留 RE，软件挂起对应 IRQ。四次读取同一报告，心跳推进。两板均屏蔽 NVIC、进入 FAULTED，排出一个硬件 GAP 并标记未知丢失。停止和释放成功，再启动到运行代次 2，接收中断恢复，最终释放成功。Host 另验证已有一字节排队时废弃该字节并拒收待处理字节。无后续 IRQ、实际线侧收发及 DBUS 帧恢复均未由此次注入覆盖。

证据在 `out/rxirq-c246a52/ram-uart-{f407,dmmc02}-release/field/`。Board C 正向、MC02 正反向读回匹配后才启动。见 observe.log 和 original.log。复位后 Board C 三组 SysTick 变化，MC02 原 Robot 16 组静默失能，均无核心故障。

## 2026-12-26 静默模式清除使能请求

沿用下方[双板 Robot 静默启动](#2026-12-26-双板-robot-静默启动)的 fcfa670d7868d21b25b6bc3b02ce034eb0ed5582 四份 SRAM BIN、工具版本和隔离条件。每套重新核对 BIN 哈希、MCU、保护位及完整 SRAM 读回，MC02 正反各一次。未写 Flash。

CAN 静默、输入等待、输出失能时，暂停内核，在 ELF 指定的 4 字节 `rmec_robot_arm` 先后单独写入 0x01000000 和 0x00000001。每次立即读回一致后恢复运行，等待 150 ms 再采样。两种请求均全字清零，四轮目标均为零。下表为写入前和恢复采样时任务计数，不能用于推断清除时延。

| SRAM 配置 | 地址 | 高位请求 | 普通请求 | 后续 32 位零值 |
|---|---|---|---|---|
| Board C Debug | 0x2000e7d4 | 295 → 363 | 367 → 435 | 16/16 |
| Board C Release | 0x2000e7d4 | 293 → 361 | 365 → 434 | 16/16 |
| MC02 Debug | 0x200023cc | 322 → 391 | 402 → 476 | 16/16 |
| MC02 Release | 0x200023cc | 311 → 380 | 391 → 465 | 16/16 |

后续各组任务推进、静默失能、零目标，CFSR/HFSR 均为零。复位后 Board C 各 3 组 SysTick 变化，MC02 各 16 组原 Robot 静默失能。独立技术复核通过。仅验证静默模式下请求清除，不证明采样间无瞬态、正常模式使能、实际负载或本轮恢复后整扇区一致性。

证据在 `out/core-start-28aa611/ram-*-robot-*/request32/`，含 request.cfg、request.log、observe.cfg、observe.log、original.log 与读回件。索引 `out/core-start-28aa611/request32-results.json` SHA-256 为 `8bdae8043ff0f6147379f8560d2e0a72760338bd93901d6db2a8a9510f3f6b97`。

## 2026-12-26 双板 Topic 运行恢复

#248 合入 [0952059fc9221bcc5961bd16f646e3ce8df7411b](https://github.com/StKooofw/RM-EC/commit/0952059fc9221bcc5961bd16f646e3ce8df7411b)。构建组合 d4a8c32 与合并结果同树 `b08d15740eae91261e1a5cbf844a5c2259707845`。外置入口 `robots/starter/topic_daemon.c`，GNU Arm 13.3.1，重新链接到 SRAM。Horco HID 2.1.0 单包，250 kHz，xPack OpenOCD 0.12.0-7。供电稳定，执行器和外设断开。未写 Flash。

| 配置 | 字节 | SRAM BIN SHA-256 | 双读一致 | 完整恢复 |
|---|---:|---|---:|---:|
| f407 debug | 18168 | `7b9b09679f40e36b61292a4dc6d7353d9e9552250990e26b56c25f30adbe5e3e` | 63/64 | 10 |
| f407 release | 15020 | `167d0d24dcf4ee205a96dc065c903fa9db33cdd536a755b0026b49a324d71f13` | 62/64 | 10 |
| dmmc02 debug | 14188 | `3eb4f78fd7c3bb6727625e78d7ebb72b8e505a4ea1b902c3fa6bd64c9717ba93` | 63/64 | 11 |
| dmmc02 release | 15724 | `3bcb51e8e79a2e546933948c6a90338f28b8bc491f93ea7c4d9d0cb536255645` | 61/64 | 9 |

Board C 每块 512 字节正向读回，MC02 每块 128 字节正反各一次，全部匹配后启动。发布周期 500 ms，有效期 100 ms。运行中连续两读 40 字节观察区，七组变化保留原始记录，未用于计数。稳定样本中可见运行、过期停机并撤销许可、应用值清零、新样本到达后恢复并显式启动。完整恢复仅统计采样捕获的连续转换。独立复核确认相邻不同发布时间相差 500 tick，稳定样本中应用错误和核心故障均为零。复位后 Board C 各三次 SysTick 推进，MC02 各 16 组原 Robot 静默失能。

原始数据位于 `out/layers-topic-fcfa670/ram-{f407,dmmc02}-rtos-{debug,release}/`，Board C 日志在 single 子目录。保留 ram.elf、ram.bin、读回、launch.log、observe.log、result.json 与 original.log。任务创建失败回滚仅 Host 注入，未在板上注入。未覆盖物理负载、通信对端、独立换手或 Flash 冷启动。

## 2026-12-26 双板 Robot 静默启动

**通过范围**　System Core 创建应用任务、进入 RUNNING、周期任务推进和无输入失能。源码树 `457afd39e82c38151ba2f88877e6335e5cec64e3` 对应 [develop fcfa670d7868d21b25b6bc3b02ce034eb0ed5582](https://github.com/StKooofw/RM-EC/commit/fcfa670d7868d21b25b6bc3b02ce034eb0ed5582)。标准构建使用相同树的组合工作区。GNU Arm 13.3.1，Horco HID 2.1.0，SWD 250 kHz，xPack OpenOCD 0.12.0-7。两板供电稳定，执行器及外设断开，未写 Flash。

| 目标 | SRAM 字节 | SRAM BIN SHA-256 | 16 组任务计数首末值 |
|---|---:|---|---:|
| Board C Debug | 39488 | `5e66df15f3d6ce961ca2ccadb9266baf8c56e7fd521d47bcda2981027ee524c1` | 262 → 1156 |
| Board C Release | 34300 | `4c374c9760c51f7dad04bcdae8fd584c9125d2ca96db596217e248fa5f72abc7` | 265 → 1154 |
| MC02 Debug | 35356 | `47a156dde7012f974dcb7b45eda1c450ca842a5d74dc2af8240520d907b1618e` | 286 → 1247 |
| MC02 Release | 44264 | `f7abc1b25d543afef30115246a6984e5dedf7022e1f38dbec2f0f885a2e2a049` | 273 → 1251 |

四套均为 Robot 默认静默配置。单独重链接 SRAM，向量表分别位于 0x20000000 和 0x24000000。Board C 的代码区扩大至 48 KiB，数据区从 0x2000C000 开始。装载后完整读回匹配才启动，MC02 正反各读一次。每组均见应用任务已创建，Core 状态 5，DBUS 和裁判端口初始化成功，输入 WAITING，CAN SILENT，inhibit=1，enabled=0，四轮目标转速为零，CFSR/HFSR 为零。调度和 HAL 计数均推进。独立复核发现 `rmec_robot_arm` 为 32 位，四套采样均只验证低 8 位为零，完整值未核验。没有验证 Flash 冷启动、线侧收发、带载运行或故障回调重入。

Board C Release 首轮读回报 CMSIS-DAP 传输计数 60/21，未启动该载荷。改用单包模式和 512 字节分块后完整比对通过，未确定物理根因。每次恢复原程序后 Board C 三组 SysTick 变化，MC02 16 组静默失能。两板试后 S0 分别与既有原镜像逐字节一致。

- Board C 16 KiB SHA-256 `cff1d96b102cba48a6b2b31412eb8e2817f981d7485fce158f2ecca3f68fc239`
- MC02 128 KiB SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`

原始证据在 H 盘工作树 `out/core-start-28aa611/ram-{f407,dmmc02}-robot-{debug,release}/`。Board C 成功日志在 single 子目录。核对 ram.elf、ram.map、ram.bin、forward.bin、observe.log、original.log 和各板 Release 的 post.bin。

## 2026-12-26 MC02 异步 UART 时间基准

源码 5a29dcffd1ec86839ffbd257b4cdf0601d0288fe，STM32H723 0x10016483，供电稳定，执行器及外设断开。GNU Arm 13.3.1，Horco HID 2.1.0，250 kHz，xPack OpenOCD 0.12.0-7。H 盘 out/tick-28aa611/uart.c SHA-256 777ad2a9b42e401ee4bacd9e347757d93dbf65ac5a927d5275d3148a64284adf。RTOS SRAM Release 17428 字节，field/forward.bin 与 reverse.bin 均逐字节匹配，SHA-256 d7cf8c6f9a99d593470f27db9043ac0e0ae06c55ceea8f97902d734ae104e795。

UART5 100000 8E2，清 TIM23 UIE 后软件挂起 UART5 IRQ，确认 NVIC 已屏蔽，再恢复 UIE。field/observe.log 四次快照均见 FAULTED、一次硬件 GAP 和未知丢失。停止释放后重新启动至运行代次 2，REACK 和中断恢复，唯一事件为 20 ms 的 IDLE，事件与当前 RX 代次同为 3。最终释放成功，心跳递增，内核故障为零。未写 Flash。field/restored.log 原 Robot 16/16 静默失能，运行计数 206 到 893。

本项只覆盖发生 IRQ 时的时间基准配置失效。未验证无 IRQ、计时器配置正常但停走、持续停用或线侧吞吐。应用丢弃旧帧、输出归零和显式重新使能由 Host Robot 回归验证。

## 2026-12-26 异步 UART 接收器失效

源码 b03bf493204879c713d90582fac3d56be724ef3c。H 盘 out/async-rx-2aacc52/uart.c SHA-256 977905E18785913E34D878922DAA0FBCED22CF6A6374592009670EDC99E2201F。执行器和外设断开，供电稳定，Horco HID 2.1.0，SWD 250 kHz，xPack OpenOCD 0.12.0-7，GNU Arm 13.3.1。仅装载 SRAM Release。

Board C USART3，镜像 SHA-256 376B0646A1DE169FE6DF6C1A9B1D85238A00EDB65BCA9423408A623F208F9EB6。启动后清 RE 并软件挂起 IRQ，20 ms 后 IRQ 禁用，FAULTED，排出一次 HARDWARE GAP，丢失量未知。stop/deinit/init/start 后代次 2，RE 和 IRQ 恢复，队列空，最终释放成功。ram-uart-f407-release/observe-seg.log 四次心跳递增，无内核故障。原程序复位运行，三次 SysTick 变化，S0 前后逐字节一致。残留 RXNE 由 Host 注入，线侧 #14 待验。

MC02 UART5，镜像 SHA-256 03B8D9BD77CAB88DFCD06B478CD9791825F534E8F2256FE3F181E18D9CA76FC6。ram-uart-dmmc02-release/stage.log 在 0x24003400 装载失败，reset.log 报 CMD_INFO 失败。首次候选未启动。重连后原 Robot 16/16 静默失能，未写 Flash。

MC02 补测通过。沿用同一镜像，先只读确认前 13440 字节，再补齐 SRAM 尾段。首轮恢复后读到一个事件，原零事件断言失败，保留 residual/observe.log。再装载前发现 0x24004390 的末字与镜像不符，定点复核后仅修正该 SRAM 字。full3.bin、rev3.bin 正反两次完整读回均与 17,300 字节的原候选一致。清 RE 后挂起 UART5 IRQ，进入 FAULTED，排出一次硬件 GAP。释放并重新启动至代次 2，REACK 和 IRQ 恢复。slot.log 四组均见一次事件，按复位后的队列索引和 dbus_slots[0] 反推为 20 ms 的 IDLE，非数据字节。最终成功释放，复位后原 Robot 16/16 静默失能，计数 193 → 881。post.bin 全部 128 KiB 与原 S0 逐字节相同，SHA-256 4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a。上述日志位于 out/async-rx-2aacc52/residual，未写 Flash。

## 2026-12-25 同步 UART 方向丢失

源码 8e42f20d9afbd54dcf535e605a472a3ab48b41fb。外置故障注入应用 H 盘 out/uart-direction-a4821e3/uart.c，SHA-256 `8e037e9904e21043d2dd6919dd4ae591af7e231a5039ee9e22e8752f45d17587`。使用 uart_console，115200 8N1，板端执行器和 UART 对端隔离，供电沿用现场确认。GNU Arm 13.3.1，Horco HID 2.1.0、250 kHz、xPack OpenOCD 0.12.0-7。标准 Debug/Release 仅做构建。实测 SRAM Release，装载后读回一致才启动。无 Flash 写入。

Board C USART6，SRAM SHA-256 `5e52d2eeab0a47e3206c1fdf756a524c68d919d0cbae4b323abb869897e49fd4`。三轮分别清 TE、清 UE，零等待写返回 HARDWARE，接受 0 字节。每次直接 deinit/init，恢复后单字节 0x55 写入被外设接受，随后释放成功。4 组快照心跳递增，CFSR/HFSR 为零。复位后原程序 3 组 SysTick 变化，S0 前后均为 `cff1d96b102cba48a6b2b31412eb8e2817f981d7485fce158f2ecca3f68fc239`。

MC02 USART1，SRAM SHA-256 `92991858094aa63766067dd2d41f301884835439e44d1dc55f18401a3c391112`。三轮 TE、UE 注入和恢复均与 Board C 一致，另清 RE，零等待读返回 HARDWARE、收到 0 字节、缓冲保持 0x55。释放再初始化后写入被外设接受。4 组快照心跳递增，CFSR/HFSR 为零。复位后原 Robot 16/16 静默失能，计数推进。试前 S0 SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。

证据位于同目录 ram-uart-f407-release 与 ram-uart-dmmc02-release。正常 TX 未完成时的 BUSY、失钟与重配置分支由 Host 覆盖。未验证单独 ACK 位丢失、接收对端、线侧字节或波形。同步接口与 #14 的异步输入分开验收。

## 2026-12-25 公共输入与电机反馈

MC02 外置 input_components.c 使用 a4821e3833a1ed0590a78ec76a635d7fc237766b，SRAM Release SHA-256 `bfe10135dc611eb5a57ada5bb29f3f81f8d26bf93715b9e64acdd2b32f278cf9`。6/6 组任务轮次由 8 到 21，DBUS 有效、裁判状态更新、80 W 限额、PID 80.0。固定帧，不经过 UART。恢复 Robot 后 16/16 静默失能，S0 前后一致。记录在 H 盘 out/rc-a4821e3/ram-input-dmmc02-release。

[电机示例](../../robots/starter/can_motor_loopback.c) 源码 c19f4804b5911b143eff1910997a917625604e3a。两项均用 GNU Arm 13.3.1、Horco 2.1.0 HID、250 kHz、xPack OpenOCD 0.12.0-7。沿用现场稳定供电确认，执行器与外部总线断开。标准 Flash 工程另做构建，实测重链接 SRAM，装载后读回一致才启动，无 Flash 写入。

Board C 0x100f6413，SRAM SHA-256 `ca00270cfb93ce80c1e43a01b22b648f358f5d016857408a0b56448ef0e6351b`。四组快照均为反馈、使能前拒绝、超时各 3 次，内存计算值 36、34、32，三次在 55 tick 检查到失能。四项状态均为 OK，任务结束标记置位，内核无故障。复位后原程序三组 SysTick 变化，S0 前后均为 `cff1d96b102cba48a6b2b31412eb8e2817f981d7485fce158f2ecca3f68fc239`。

MC02 0x10016483，SRAM SHA-256 `957e72bd03c4c895639ffe91a75abf466e63a1178cec0e39b2bf7807752daae1`，四组观察与 Board C 相同。复位后 Robot 16/16 静默失能，运行计数 189 到 886。S0 后读第 12 段报 CMSIS-DAP Expected 0x5 received 0xff，物理原因未知。弃用失败段，以 128 B 分块从 0x08016000 非停核补读 40 KiB，连同已确认的前 88 KiB，完整比对与试前一致，SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。

双板电机示例证据在 H 盘 out/motor-handoff-a4821e3/ram-motor-{f407,dmmc02}-release，含 observe、original、after-11 失败及 supplement-11 至 15 补读日志。55 tick 是检查时刻。合成反馈在控制器内部环回，控制量留在 RAM。未测试真实总线 ACK、Bus-Off、实际电机或外部波形。停止失败和发送未结束的清理仅 Host 注入。

## 2026-12-25 ADC 短暂停与使能

9b127f3d911afae0acc7629de2bbde90091d3c36，外置原样 sensor_guard.c，Board C 蓝灯，执行器及外部负载隔离。Horco 2.1.0 HID 单包 250 kHz，xPack OpenOCD 0.12.0-7，GCC 13.3.1 Release，SRAM SHA-256 ef55303f507549585c6d1abf3f7dcc8fc37a73aa5e65169afb79ce51696abdd4。先暂停 ADC 发布，再置使能请求。暂停标记后 48 tick 观察请求已清零，随后 READY、超时计数 0、TIM5 CH1 关闭、PH10 低。继续暂停进入 SAFE_STOP，恢复采样后 READY 仍关闭，新请求后 RUNNING，第二次超时再次关闭。未写 Flash。复位后 SysTick 变化且无核心故障，S0 前后均为 cff1d96b102cba48a6b2b31412eb8e2817f981d7485fce158f2ecca3f68fc239。未测外部波形。

Board C 外置 rc-36a5353/guard.sha256 摘要 9b6c40d4b81bf464e7e790949a4e6a7118f78ffd4b38e00c2867744bac5def6d。

MC02 同一修复及工具链，执行器隔离，使用板载蜂鸣器。首次 1 KiB 预读在 0x0800d0ec 计数错帧，未装载。改用 256 字节 MEM-AP 分段读取并逐段比较。Release SRAM SHA-256 7a3d36b75fad3b7880b07915550fc246da4f415e3bbae349119913575afa2f1e，装载后正序、倒序回读均匹配。暂停后 65 tick 观察请求清零，READY 下超时计数 0、TIM12 CH2 关闭、PB15 低。随后 SAFE_STOP、陈旧请求清除、恢复至 READY、新请求后 RUNNING、再次超时关闭均符合预期。复位回原程序后 16/16 组静默失能，未写 Flash，S0 前后均为 4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a。外置 rc-36a5353/guard-h7.sha256 摘要 edeb1df31f760fd3c51de1bd20fd696a803c758dbc3a2d5446ec7e471ecbea56。两板时间均为读取时刻，不代表精确动作延时。短于采样间隔且未观察到暂停标志的请求不在保证范围。

## 2026-12-25 CAN 意外进入初始化模式

基线 d62522f405a8cd8ed1da2a55cf77695e8c460569，修复 6346e1410cb3936e4aceb26cfd34940b689a7828。两板执行器隔离、无对端，Horco 2.1.0 HID 250 kHz，OpenOCD 0.12.0-7，GCC 13.3.1，外置 CAN Release 应用只在 SRAM 运行，未写 Flash。

每轮独占 CAN1 静默启动，确认空 FIFO，Board C 请求 INRQ 并检查 INAK，MC02 设置并检查 CCCR.INIT，5 ms 后依次调用 receive、service 和 diagnostics，再 stop、deinit。两板基线均完成三次注入，末轮返回 BUSY、OK、RUNNING，三轮均未满足故障判据。修复后两板各 3/3 次返回 HARDWARE、HARDWARE、FAULTED 且接收代次改变，末轮故障为 UNEXPECTED_INIT。均完成三次停止释放，六组心跳递增，CFSR/HFSR 为零。待发软件票据撤销和 Bus-Off 优先级由 Host 验证。无真实总线 ACK、Bus-Off 或时钟门控试验。

| 板卡 | 基线 SRAM SHA-256 | 修复 SRAM SHA-256 | 复位回原程序后 S0 SHA-256，与试前一致 |
|---|---|---|---|
| Board C | f04611362c235b04df19396c25c316651581ce9b879769110e8a174d17a33cca | 4401df22cbbd6ee7bd6a0a765486d65406459f622e2794cd8c1895563486e0a2 | cff1d96b102cba48a6b2b31412eb8e2817f981d7485fce158f2ecca3f68fc239 |
| DM-MC02 | 663c3c7aad0e1814bb2ca43d08263ee3786fc0f3398bcf07daded2760ef63d68 | eed4fe49f380ea34b523e049bfc74e01f59cf1a0def991318638a5136b97b969 | 4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a |

Board C 修复版首次预读 S0 在 0x080033b0 错帧，未装载。单包模式分段读回通过，物理原因未知。外置证据 rc-d62522f 下 init.c、ram-{baseline,fixed}-{f407,dmmc02}，清单 CAN-INIT.sha256 摘要 e9c665a357027c47b0ba231054d044ff371be605a196c3e2aef1437746eb96b0。

同一修复 6346e14 另测标准 Robot Release 静默 SRAM。每板第 3、7、11 组采样后通过 Horco 保留其余位并置 CAN1 初始化请求，250 ms 后再进入常规采样间隔。两板 CAN 代次均依次为 1、2、3、4，保留故障 8（UNEXPECTED_INIT），无需人工重启。各 16 组观测均为零目标、arm=0、inhibit=1、输出关闭、无核心故障。Board C 任务计数 258→1234，MC02 为 269→1275。仅证明采样点与自动恢复，未量测连续输出或精确退避时长。两板复位后 S0 与上表相同。

Robot SRAM SHA-256 为 Board C d251324296a5dad46f713e21e6e117db978f800ed7b845f825c7ea7d812958ca、MC02 7651463f3096457b33c0a7ecbd159c0a5abd2fcbbb6f1823a711492016bcd838。外置 rc-d62522f/CAN-ROBOT-INIT.sha256 摘要 f87d7931520512198786cfdce5cd9fdd6dcbd49e595b91a3125323741b7cfc57。

补测 #240 修复 6346e14 的控制器入队前撤销。外置 queued.c 使用内部环回核对新帧，然后提交第二帧，在 service 前请求 INIT。Board C SRAM 9e5a6307fe02d5edfd28510b119de3fca8b3704fa1b7ea85860df27c7b6927f5、MC02 SRAM b5b9fa7c12262f8b55e9a70becae8ba8e913bf35451aeac65cbe93a2b77fb92a 各 3/3 验证软件撤销、终态仅一次和资源释放。Board C 于 #240 分支实测，MC02 使用同一载荷于合并后补测。MC02 两次预启动异常后未执行异常载荷。靠近并重连 Horco 后 250 kHz 单包模式五段已知内容匹配，SRAM 512 字节分段双向回读一致才执行。恢复后 16/16 静默失能，常规 S0 读取再错帧，独立 MEM-AP 读取完整 S0 与上表一致。物理根因未确认。外置 rc-d62522f/CAN-QUEUED.sha256 和 CAN-QUEUED-RECOVERED.sha256，后者摘要 9c923b9daa4a847ed7b764e5c288d98ff805121990b715e57c4d497337ccbd92。未验证硬件在途帧撤销。

## 2026-12-25 CAN1 内部环回与发送确认

开发基线 `74be4b27c9658ca798d58027a911b82dd80a83ee`。两板均隔离执行器、无外设，Horco 2.1.0 HID 250 kHz，OpenOCD 0.12.0-7，外置 Release SRAM 应用。每次启动前完整比对 SRAM，复位回原程序后复核运行及 S0，Flash 未写入。

| 项目 | Board C | MC02 |
|---|---|---|
| FIFO 溢出 | 第 4 帧触发 | 第 9 帧触发 |
| 恢复首帧 | 3/3 | 3/3 |
| 过滤切换、跨代旧票据拒绝 | 4/4、3/3 | 4/4、3/3 |
| 已入队帧、内部收到、终态 SENT | 48、48、48 | 48、48、48 |
| 撤销受理、请求时已终态 | 16、16 | 16、16 |

三轮溢出后接收代次由 1 增至 4，清空期间未向应用交付旧帧。每板过滤试次拒绝 8 个不匹配帧，另确认入队前取消、超时、停机和独占权移交。MC02 首次装载过滤应用时 Horco 错帧，未启动。重连后恢复原程序，再用 11 段装载并比对 21240 字节。两次恢复各 16/16 静默失能，错帧物理根因未定。

每板发起 32 次撤销，16 次受理均保留 USER_CANCEL 且最终 SENT。仅有按结果汇总的计数，不能据此分配立即与延迟撤销各自的受理次数。内部环回 link_ack 均为假。未证明控制器在途帧被成功中止。#15 的外部 ACK、真实过滤、Bus-Off 和恢复后首帧仍待线侧验收。

现场归档 `out/rc-74be4b2/` 的 CAN-OVERFLOW.sha256、CAN-FILTER.sha256 和 CAN-CANCEL.sha256 分别覆盖外置源码、镜像、原始日志与恢复件。对应摘要依次为 `b23858a2f2973535d66ddb003735aea6ac816b07c47ae4692108e061cd4ff2b8`、`0a468eb6c5d60e9ab15a1698256f2370ec70623c39590954cbd3cb6242073ad9`、`0bbc94a27127749e153032d3d5dd4aec41fa5bf6e8a3b9ba01833c3399ec80c5`。

后续 `96f9b36e124cc8bcd893e0d61b762556b669f730` 修复参考应用的迟到确认。真实总线迟到确认及执行器响应 NOT TESTED。

## 2026-12-25 Topic 到期失能

源码 `9a0ca19a42eb042f7eaae10232d2d5d1bf3b2435`。外置 Release 在 topic_daemon.c 发布后 80 ms 只通知、不更新 Topic，120 ms 检查撤权、失能确认和已应用值清零。Horco HID 250 kHz，执行器断开，无外设，SRAM 整段读回匹配。两板各取 6 组快照，以下为末组累计计数。所有到期回调的样本年龄均为 100 tick，检查失败、应用错误和内核故障均为零。

| 板卡 | 到期 / 恢复 | SRAM BIN SHA-256 |
|---|---|---|
| Board C | 8 / 7 | `e9f58d7e9dc93d648c3fba6cdd30ffdf1eda72fea0250f8951802a3ee457d5c2` |
| DM-MC02 | 9 / 8 | `90a9fb3bee29aa81f2ce7b87954b1a70e03e22b7bb0a0ae3bffdf8fc4b2b9985` |

未写 Flash。复位回原程序，Board C SysTick 推进，MC02 16/16 静默失能。两板 S0 均与实测前逐字节一致。归档 `out/rc-f0e458f/` 下的 `inject.c`（SHA-256 `6d75e3a0573c416d3ec39972be1520cd96e9f4aad74cb387fd51c548aeb959d4`）、`ram-inject-{f407,dmmc02}/observe.log`、`original.log` 及前后读回。仅验证软件许可，未测外部负载或任意抢占下的最坏时延。

### 20 ms ADC 与 PWM

追加修复 `bdfec9877ada603e43bf08ed6a5c3320b595a2f0`。Host 在样本年龄 120 ms 时复现等待 25 ms，修复后只等 5 ms。外置 sensor_guard.c 周期改为 20 ms，双板 Debug/Release 通过。实板沿用上述条件，Release 增加失能前后年龄记录，`measure.c` SHA-256 为 `32b04d2e8cc3b8780aa1acf002c9e769031dc817a9e076a5094e32681f4f6a03`。

两板分别在 READY 和 RUNNING 暂停 ADC 发布，均于年龄 125 tick 判定过期并完成失能。暂停期间的请求被丢弃，恢复到 READY 后保持关闭，显式使能后定时器及通道开启，再次超时后 TIM5 CH1 / TIM12 CH2 关闭，PH10 / PB15 输入读回低。原程序均已恢复，S0 逐字节一致。未采示波器波形。记录位于同目录 `ram-measure-{f407,dmmc02}/`。

- Board C SRAM BIN `ab090a12bad0eac2bef1e8681b0ebe7f3bae11b1cc1d398c7bde9a66995dc018`
- MC02 SRAM BIN `a1bfddbfbd04a0752a1d799c622b259fd62ff17ec540c043b946887f4057e9e8`

## 2026-12-25 P4 接收失效复测

`1c0dced661c7c0d72f4a4e20b5e2cbf4634f198d` 合并了 V1 与异步启动的应答等待逻辑。沿用下文的 MC02、Horco、无外设条件及同一只接收 p4.c，Debug 和 Release 各注入一次。两个 SRAM 载荷均整段读回匹配，每次四个快照确认 REACK 消失且 RXNE 置位时拒收，进入 FAULTED，交付 GAP_FAULT。确认隔离后启动到代次 2，最终停止及释放成功。每次复位后原 Robot 静默失能 16/16，独立分段读回完整 S0 均为 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。未擦写 Flash。证据见 `out/rc-5027052/p4-final-sha256.txt`。

| 配置 | SRAM BIN SHA-256 | 目录 |
| --- | --- | --- |
| Debug | `7e5f13351fadb4101606a7784f92f214657d73b485ba43424c654e898a411a16` | ram-trial-debug |
| Release | `d8c825e7a56c39b6d01d28d850d666df6f3e7bc18c52389eed53ca669233ade9` | ram-trial-release |

V1 接收、发送及在途异步发送失效仅 Host 覆盖。四套异步现场台架和两套 V1 回显均已构建，未作线侧验收。通信包 `RM-EC-wire-p4-1c0dced.zip` SHA-256 `360e19b063293bf84fe7a4be79832e9ebaf1e23e96006d96c6e11701e00ccf81`。只按 TRIALS.csv 选择 P4-1c0dced.zip 中的 P4 固件。旧 P4 镜像停用。

## 2026-12-24 P4 接收器丢失与双板 UART 故障注入

稳定供电，执行器隔离，无对端。Horco HID 250 kHz，xPack OpenOCD 0.12.0-7。只装载 SRAM，整段比对后运行，无 Flash 擦写。原始目录 `out/rc-5027052/`，下列每组四次快照记录同一次故障。仅测试驱动状态和隔离，未验证线侧收发或方向波形。

- P4 只接收，外置 p4.c 的 SHA-256 为 `db12a025a39c5a8f5734101dfdb3c87c8fe15711ec124b806e28468908e33438`。在第 1 代 START 后清 USART2 RE，10 ms 后 CR1 5→1，ISR 0x4100c0→0xe0。REACK 消失，RXNE 仍置位。基线 `502705223d19ba8561c8a6be35c522a566e951fe` Release 返回 OK、状态 RUNNING，随后 BUSY，未记录具体字节。
- `a2a29888a6bf517c4458cf5e4c9ec7bbc83812db` Release 使用同一注入，首次读取返回 HARDWARE，状态 FAULTED，随后收到 GAP_FAULT 0x08。stop 返回 HARDWARE，recover_quiesce 和 deinit 成功，再次启动代次 2、REACK 恢复，最终正常停止释放。采样点 DE 均低。原 Robot 恢复后 16/16，S0 128 KiB 读回与原件一致。在途 TX 仅 Host 覆盖。MC02 连续试次沿用上一试次结束的完整 S0 作前值。随后 Debug 首次 SRAM 装载中 Horco 断链，未启动候选。最后确认 PC 0x0800060c、停核，复位连接在 CMD_INFO 失败，Release 恢复记录不证明此后状态。失败日志另见 p4-debug-incomplete-sha256.txt。12 月 25 日 Horco 重新枚举，身份核对后读到 DHCSR 0x00030003、VTOR 0x08000000。复位回原 Robot，16/16 组静默失能，周期 207→898，完整 S0 一致，见 p4-debug-recovery-sha256.txt。
- 同一基线在 Board C USART3、MC02 UART5 分别关外设时钟并软件挂起 IRQ。均禁用对应中断并交付一个硬件 GAP，unknown_loss 为真。F407 隔离引脚并复位外设后允许重新认领，H7 在时钟恢复前拒绝释放和重初始化。两板均重新启动到代次 2，最终释放。H7 恢复后有一项未解码事件，不认定为有效输入。Board C 原程序 3 次 SysTick 推进，MC02 原 Robot 16/16。两板完整 S0 对照一致。
- MC02 CAN Debug 静默台架 8 组 CCCR 0x1060，前九个诊断字均零，RTOS tick 1486→2561，原 Robot 16/16，S0 匹配。无 ACK、总线收发或 bus-off 恢复结论。

| SRAM 试次 | BIN SHA-256 | 原始目录 |
| --- | --- | --- |
| P4 修复前 | `10ef6ba2d4bc78fd561b71ba830b9af9790489f9f4c099056a7be36ebfb6ada5` | ram-p4 |
| P4 修复后 Release | `5ab02e224cce220f1b03762a0468f431b4bb07259694c891c9b7be3befedb73f` | ram-fixed-release |
| Board C USART3 Release | `6c56e2da50407d2d35da9471725d9689af5e81ae9a2c8b334f8a75ccaed81bcd` | ram-irq-f4 |
| MC02 UART5 Release | `5c9ebd9df74a3521435f314d30d9f1b047fd5d504b973749269f8aa73e59f000` | ram-irq |
| MC02 CAN Debug | `667dd559ec80008e11d1b1b754471e7f8558559c1f0d463e92ce61373e6c15d6` | ram-can |

## 2026-12-24 双板倾角失效修复实测

[PR #234](https://github.com/StKooofw/RM-EC/pull/234) 的 `1b3f1aa12ddae12e1162c1d5eab7ea098cc75351` 合入 `502705223d19ba8561c8a6be35c522a566e951fe`，两树只差 #233 文档。两板均确认供电稳定、执行器断开、无外部设备。Horco 2.1.0，HID 250 kHz，xPack OpenOCD 0.12.0-7。四套均有 12 组未解锁、CAN 静默、输出失能、目标为零和无核心故障的观察记录。

### Board C Flash

同会话两次停核 V3 检查各 7/7。两配置均完成 S0–S2 写前双读、Verify、整读、回退前后整读及恢复运行。下表为独立试次，未继承旧固件的运行结果。

| 配置 | HEX SHA-256 | 目标时间窗 ms | Robot 周期 | 新样本 | 新增超预算 | 末次姿态年龄 ms |
| --- | --- | --- | --- | --- | --- | --- |
| Debug | 42ab124d50b62343ad0ce3fdc87a257e8d9739da5709d1134ac8d59ed04d5e9c | 11016 | 3671 | 525 | 0 | 5 |
| Release | b48a26c6cf7317bbcabc7d92daade8cea4de52d30380201da653619384c78362 | 11015 | 3672 | 524 | 0 | 10 |

仅选择 algorithms 的外置 Release 最初因缺少 sqrtf 无法链接，改由公共目标传递数学库。首版在有效姿态下用零步长校正，触发接口拒绝，保留失败日志。修正调用后，`corrected.c` SHA-256 `a8054286973390d12d4d119da3da3f61e507a6f9e08992929789a7e40abb6e77`，HEX `f1171ccf474e514cc454f1f420194771b2446a697cfc27cbe5045cb3eae1036d`。S0 写前双读、写后与回退整读一致。5/5 组 499 ms 有效，混合步长与短步长两种 500 ms 均失效，随后重新建立姿态。只验证合成步长和固定向量。

MC02 随后直接用源码包复建的同一外置应用 Release 对象重链接到 AXI SRAM。13,988 字节 BIN 与装载读回 SHA-256 均为 `0f57bcf7622499bd31f42e0e004b7c119f14a467167a59995e06c615df1ac931`。5/5 组同样满足两种 500 ms 失效、499 ms 有效与重新建立姿态，循环计数 15→28，累计错误为零。复用下述组合 Debug 结束时的 S0 作基准，复位后原 Robot 16/16 组静默失能，新增一次完整 S0 读回与基准一致。未写 Flash。另存 `out/rc-5027052/tilt-sha256.txt`，SHA-256 `fa807e18e57582e6de89dbf817b33d628c6d11dd5f1ae567b98e1231726212c7`。

### MC02 AXI SRAM

首次连接在 CMD_INFO 失败。现场重连后，基于 #234 对象重链接到 0x24000000，SystemInit 使用 VECT_TAB_SRAM，逐字节读回装载区再启动。启动会话 poll 曾显示寄存器全零，不能用作复位入口证据。装载会话记录复位暂停，启动前检查向量，运行后 VTOR 及全部观察点均为 0x24000000。只验证 SRAM 运行，当前 Flash 冷启动和停核 V3 仍待验。

| 配置 | SRAM BIN SHA-256 | Robot 计数 | 有效双读 / 12 | 其中时间戳和序号相同 | 恢复后 Robot 计数 |
| --- | --- | --- | --- | --- | --- |
| Release | 7f3b29cb02a820b08396465f060caac96e88c1e9d88d7e78a2da822c07b2b408 | 488→1211 | 9 | 6 | 203→905 |
| Debug | df89bd51c5e45fc36ff0c41fa3f20753ac202625fadb38dd4f461e4065505e9f | 509→1366 | 5 | 2 | 295→1101 |

Release 前、两试次之间和 Debug 后各整读 128 KiB S0，均与原件 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a` 一致。Debug 的 before.bin 复用中间读回。两次复位后各 16/16 组静默失能。未擦写 Flash。异步采集不保证每组同代。无动态精度、真实通信对端或负载结论。

外置清单 `out/tilt-6fc0eb2/field-sha256.txt` 为 `429d429a72941f2c8ca8f1526eb4d5afdaa258c7c4534182e9941649f54920f1`，`out/rc-5027052/field-sha256.txt` 为 `3326ba9800e083d5cba1488a97d19783ef4346590fb2a60f985b53d7728f33fa`。

## 2026-12-24 PID 降额与组合应用

候选 `6fc0eb206678e9a3a8d5245e9009bac11bef62c2`。两板现场确认稳定供电、无外接设备、执行器断开。使用 Horco 2.1.0、xPack OpenOCD 0.12.0-7、HID 250 kHz，MC02 单包且禁用工作区。下表均按对应 ELF 核对地址。非停机读取，每组检查未解锁、CAN 静默、失能、四轮目标为零、向量表及核心故障状态。

### #232 标准 Robot 与外置 PI

`74a11f92cdd43de486c66470b686cd90c87d238e` 的[四套标准 Robot 实测及完整摘要](https://github.com/StKooofw/RM-EC/pull/232)与候选重建 HEX 逐字节相同，沿用各 5/5 组安全启动，不能证明带载控制。轮式应用未开启积分。

两板另实测外置 Release，`input.c` SHA-256 `035d53bf4e4fa5c4f70b09b2edeb6a61254f5607912d0d1539572aa643bed439`，组合 dbus、referee 和 algorithms。Board C HEX `393cca42c05f91ddb804d15aadbaf0654ce5ceccbe843b5366102e24b3df64b5`，MC02 HEX `e2ef0c6a71ec945760bf19088a52c1442cd3c43851faaf37dbeb26bfe3628427`。两板各 5/5 组读到 200、20、20、−20、−15。固定输入帧，每轮重建 PI，步长为合成值。仅验证公共组件组合及降额、反向分支。未验 UART 线侧、连续调节或真实电机。原始清单见 out/pi-input-74a11f9/field-sha256.txt，SHA-256 `91b4bc9d5aea015e83bf4cf2fc188e703ac1afb74b788f1f94993a501dd46af7`。

### Robot + BMI088

| 板卡 | 配置 | HEX SHA-256 | Robot 计数 | 有效双读 / 12 | 其中时间与序号均匹配 |
| --- | --- | --- | --- | --- | --- |
| Board C | Debug | a79b83745b9d9a5f1564776341005b4b233c79eef5c2a30deb1fc0e1271a576d | 421→1085 | 8 | 6 |
| Board C | Release | 690e7b90b4ec77ba229a948fd2cf521cb65d4b525a7b2043f78190aa41f34631 | 414→1074 | 7 | 4 |
| MC02 | Debug | 32d2a4930b088b739acc660b8d0ff38abfb30ca77effd32d0f22f700b043cd08 | 447→1230 | 7 | 4 |
| MC02 | Release | 110105ef8d49f642731255ff8ad1e8eb201491165122174754d7177768af6305 | 1011→2449 | 4 | 0 |

每套 12 组均通过安全检查。倾角双读一致、有效且随后 BMI 有效才计入有效双读，至少两组且首尾序号、任务计数和时钟均推进。各字段异步读取，最后一列仅统计观察到的相同时间戳与序号，不能推定原子快照或动态姿态精度。MC02 Release 未取得匹配组。

每次写前正反序双读，候选 Verify 和完整读回后复位运行，回退前再次整读。Board C 两套 S0–S2 和 MC02 Debug S0 均完成原镜像回退、整读与运行检查。MC02 Release 回退在 0x08006D40 发生 CMSIS-DAP 错帧，期望 0x05 收到 0xFF。完整 S0 显示此前与原镜像一致、之后全 FF。分段复核前 48 KiB 后仅补写 0x08006D40–0x0800A9FF，未再次擦除。控制器 CR 读回 1，前 36 KiB 一致，随后读回错帧、CMD_INFO 失败。

重连后独立复核通过。四次会话均为停核、CR/SR 为 1/0x10000。32 个 4 KiB 分片拼成完整 S0，与写前双备份逐字节一致，SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。尾段补写后未再次执行 verify_image。复位后 16/16 组静默失能、核心无故障，Robot 205→899，RTOS 633→2733。错帧物理来源仍未知。

### Board C 同会话停核观测

另按[组合观测流程](#轮式-robot-与-bmi088-组合观测)使用同一候选。每个配置在同一 GDB 会话停核两次，各次按 V3 核对目标身份、ELF 和实际 Flash 载荷。Release 使用带符号 ELF，其 HEX 与普通版逐字节一致。两套均重新完成 S0–S2 写前双读、Verify、整读、回退前后整读及恢复运行。

| 配置 | 运行窗 ms | Robot 周期增量 | BMI 计数与姿态序号 | 新超预算 | 最大执行 / 预算 ms | 栈余量 / 总量（字） | 末次姿态年龄 ms |
| --- | ---: | ---: | --- | ---: | --- | --- | ---: |
| Debug | 11016 | 3672 | 174→699 | 0 | 1 / 2 | 346 / 512 | 9 |
| Release | 11017 | 3672 | 168→693 | 0 | 1 / 2 | 356 / 512 | 9 |

两套各通过 7/7 项，末次向上向量模长在 0.99–1.01 内。停核只核对采样计数与姿态序号，未对比两个源时间戳。外置 `out/rc-6fc0eb2/halt-sha256.txt` 共 104 项，SHA-256 `e5a5f4599303072e2bb3ae640e1c44887d7e5b1b59798c640c5f09786d29d315`。

### 独立 CAN 静默台架

Board C Debug HEX `239f945fafcc972ba8e56510fae18a5462568e42abbea538c4144e7a9f6f50d7`，S0–S1 双读、Verify、整读、回退及恢复运行通过。8/8 组 BTR 为 0x80290002，目标、接收、发送入队及错误计数均为零，RTOS 1218→2279。MC02 独立台架已构建，因本轮回退中断保留已恢复的原镜像，未烧录。两板均未验证真实收发、ACK 或总线故障恢复。

外置证据 `out/rc-6fc0eb2/field-sha256.txt` 共 461 项，SHA-256 `989d6c1c0a88fc483f228a26e1a4b0823b11e09648449e30fca99a5ba3770c15`。保留中断、低速复核失败和重连日志。

## 2026-12-24 MC02 UART5 与 P4 接收共存

框架 `ecae2a2458b623489f67244dd2f126898c652717`，外置 `coexist.c` SHA-256 `0b0e2d0f695389eeefab1dc365dd7ecae6aa5429de3c0a9ff613da1323919267`。选择 `uart_async;rs485`，`dmmc02-rtos-release` HEX SHA-256 `e40bcf7c74d6d31a90484a82858977b127865574ba8b3d9d6ebcc3984e64fe40`。Horco 2.1.0、xPack OpenOCD 0.12.0-7、HID 单包、250 kHz、无工作区。现场确认供电稳定、执行器隔离，无外接设备。

先按 DBUS 的 100000 8E2 配置启动 UART5 RX。在同一任务内两次认领、启动、停止并释放 P4 的 USART2 RX，最后停止并释放 UART5。6/6 个观察点核心无故障。UART5 启用期间运行代次保持 1，PD2 为 AF8，CR1 为 `0x1535`、BRR 为 `0x280`，接收应答位 REACK 有效。两次 P4 启动的 START 事件代次分别为 1、2，PD6 为 AF7，USART2 CR1 为 5，REACK 有效。两路 TX 均未启用，DE 各观察点读低。共享 USART28SEL 保持 0，释放后两路时钟门控均关闭。

仅写 S0，写前双读、候选 Verify、独立整读、恢复前核对、恢复 Verify 和整读一致。原 Robot S0 SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`，16/16 组静默失能，运行计数 213→918。外置 `out/mc02-rx-20261224/field-sha256.txt` SHA-256 `e869d7b44dc57819bcdee4b324b9e4f0ea6eee4469e6b1b62f1517633cb062a1`。START 是驱动事件。#14、#16 的真实通信、方向波形及故障恢复仍为 NOT TESTED。

## 2026-12-24 双板外置应用 20 ms

独立 Codex 执行环境从 `04233154b31c2dc22694bb14eee3b204b3dc9f27` 的源码包开始，内包 SHA-256 `2a75f12d068eb7df75b913e1a585df87c9df033597ebb652b719f9ace029c228`。复制 `robots/starter/sensor_guard.c` 至仓库外，仅将周期 25 ms 改为 20 ms，保留 125 ms 时效，应用 SHA-256 `8c22db251e53461b5111198e3976b0c7d41482bc3222894c7072f2daf1c33764`。选 `adc;pwm`，使用 xPack GCC 13.3.1，首套构建 130.45 秒，四套共 162 秒，均通过链接前后门禁。真人队员换手仍 NOT TESTED。

主控用 Horco 2.1.0、HID、SWD 250 kHz、xPack OpenOCD 0.12.0-7 串行执行。两板现场确认供电稳定、执行器及外接负载断开，仅使用板载 ADC、蓝灯或蜂鸣器。每套用自身 ELF 定位观察量及两个 RAM 控制字。写前双读对账，写入后 Verify、独立读回、复位运行。

| 板卡 | 配置 | HEX SHA-256 | 涉及扇区 | 观察窗口 tick / 新增样本 |
| --- | --- | --- | --- | --- |
| Board C | Debug | `9ce4262657ed0a9bf6eda65932b679e9c12447af6e1129c1f5cc3b03a84953f5` | S0、S1 | 1040 / 52 |
| Board C | Release | `e81812e8d04b59d07b190ad9fa8aeb8f963535a3c4dcdd260d8df46027d52e15` | S0 | 1038 / 52 |
| MC02 | Debug | `a50356d65ae1b1a034852c0c3b5f2b0d58b764191212b55e2935a54a57c7ad84` | S0 | 1057 / 53 |
| MC02 | Release | `2a734d7ec70cd38200a86af192be54a3621eeee9fd76646c2268067395b80f0c` | S0 | 1049 / 52 |

四套各 7/7。确认 READY、正常采样、暂停后 SAFE_STOP、过期请求被清除、恢复到 READY 保持失能、新请求后 RUNNING、再次暂停后 SAFE_STOP。输出许可与定时器通道使能一致，失能时 GPIO 输入读低，核心故障寄存器为零。只证明板载路径与窗口平均周期。逐周期抖动、精确失能延时、PWM 波形、外部负载和通信对端待验。

每次恢复前重新核对候选，恢复后 Verify 和完整涉写扇区读回与各自写前备份逐字节一致。Board C 两次均确认 3 次 SysTick 变化，MC02 两次各 16/16 组 Robot 计数推进、CAN 静默、输出失能。原 Board C S0、S1 SHA-256 分别为 `cff1d96b102cba48a6b2b31412eb8e2817f981d7485fce158f2ecca3f68fc239`、`e982c7a52921af9e87bc7676e43b4c6cc9869ffe787fa35c8c325390ec2aa4fb`。MC02 S0 为 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。

构建回执和摘要见外置 `out/h24/receipt.md`、`sha.csv`。Release 的 `out/l6-20ms-20261224/field-sha256.txt` 摘要为 `d84dd8b8e31e081a2b57b3d1511c2790af471162f98eb14654342f17c9990e9b`，Debug 的 `out/l6-20ms-debug-20261224/field-sha256.txt` 摘要为 `e1d254b3db926b744c705d0aafcb453df85c1bc6bf28e7a04a7634ed823f18db`。

## 2026-12-24 MC02 DMA 开启缓存

源码 `a55bc1a86aeba4545309f4b0773c2a532c274130`。STM32H723 独立 BMI088 SPI2 DMA 台架，现场确认供电稳定、执行器断开、无外设，沿用上次 3.29 V 记录，未重新测量。Horco 2.1.0、xPack OpenOCD 0.12.0-7、HID 单包、250 kHz、无工作区。两个配置分别完成 S0 写前正反双读、写入、HEX Verify、完整独立读回和复位。每次只涉及 S0。

| 配置 | HEX SHA-256 | 双读一致 | 样本序号 | 发布与采样同毫秒 |
| --- | --- | --- | --- | --- |
| Release | `20a1cb166acaaf148b902e3d1454dd7761a8ade797d5624e92d3658f1e72d09f` | 16/16 | 30→223 | 16/16 |
| Debug | `ef2719e2dc0f6989b26ab5a392c74767342425cb7300eac4669606a1b1cd0a9a` | 16/16 | 27→2462 | 14/16 |

每组 CCR 为 `0x00050200`，D-Cache 开启。按 12 月 15 日的请求协议采集，两份 88 字节相同，序号位于请求前后实时计数之间，tick 递增、核心未停、CFSR/HFSR 为零。加速度模长 Release 9.77–9.85、Debug 9.74–9.85 m/s²。

Debug 的 `sample-09` 和 `sample-11` 触发现场脚本等时断言，分别为 3521→3522 和 43341→43342 ms。保留两次失败，按未采编号分段补齐，最后四组单独记录时差。原等时判据 PARTIAL。组件 `rmec_bmi088_device_sample` 读钟写入 `completed_ms`，返回后任务再次读钟写入 `timestamp_ms`，跨毫秒时允许观察到不同数值。未丢弃异常组，未把分段采集计为一次连续通过。

两次均完成回退前核对、原 HEX Verify、完整读回和 16/16 组静默运行，ARM=0、输出失能。原 S0 SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。证据 `out/mc02-228-20261224/field-sha256.txt` SHA-256 `d78e80d0f55b17b3c0eed4cf0a10f8ed261a01514267403029463c29d802be14`。物理故障注入和线侧波形仍待验。

## 2026-12-15 MC02 DMA 不停机快照

源码 `6d82e83ccaa8661f677fde9fb781eaee51b0d223`，STM32H723，Horco 2.1.0、HID 单包、250 kHz、xPack OpenOCD 0.12.0-7、无工作区，沿用现场确认的稳定 3.29 V 和执行器隔离。两次均只写 S0，写前正反序各读八个 16 KiB 窗口，HEX Verify 和独立完整读回通过。

| DMA 配置 | HEX SHA-256 | 一致双读 | 样本序号 | 加速度模长 m/s² |
| --- | --- | --- | --- | --- |
| Debug | `80ee7ff9fa6caaf1151c003170b8dc2ceb1d2cb8725e8468548960495a2fc6fe` | 16/16 | 3821→3989 | 9.70–9.91 |
| Release | `100633fd0e7ed2d9dd7e689236f362f327d22e699d8e4f1c0fa4937543a28798` | 16/16 | 16233→16405 | 9.76–9.87 |

按配对 ELF 定位符号。单一调试端先确认 `rmec_bmi088_capture_request` 为 0，记下实时 `valid_samples`，向请求字写入 1。采样任务复制下一次发布并清零请求。等确认后将 `rmec_bmi088_capture` 按 32、32、24 字节读取两遍，完成前不发送新请求。故障发布也会被复制，须检查 valid、状态、内部序号和时标。两份 88 字节完全一致，实时序号在请求前小于快照序号、读取后大于快照序号，RTOS tick 推进，核心运行，CFSR/HFSR 为零。D-Cache 关闭。

两次回退均完成原 HEX Verify、完整 S0 比较和 16/16 组静默运行检查。原 S0 SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。本次通过范围为 DMA 台架不停机快照与板载采样。旧候选直接双读仍 PARTIAL，Horco 错帧物理来源 UNKNOWN。D-Cache 开启的 Flash 试次和实物故障恢复待验。证据 `out/dma-live-0423315/field-sha256.txt` SHA-256 `d6a173fd55099863c3eba695a59d3f57a3514847dc4ee729c9c4f2f7e1d3fd49`。

## 2026-12-15 首个 ADC 样本与提前使能

外置 `sensor_guard.c` 源码 `249b29f6f65fe2d8b110e79139d45e9cd5476275`，选择 `adc;pwm`。沿用现场确认的稳定 3.29 V、执行器隔离、无外部对端，Horco 2.1.0、xPack OpenOCD 0.12.0-7、HID、SWD 250 kHz。两板 Release 仅写 S0。写前独立双读、候选 HEX Verify、另一次完整读回及恢复镜像 Verify、完整读回、复位运行均通过。

| 目标 | Release HEX SHA-256 | 首次生产任务入口 | READY 至最终停用样本数 |
| --- | --- | --- | --- |
| Board C 蓝灯 | `f91054bbe95525ac2ad526dded8946d51fb15d3bccef2e3fdbdaf8c939ee2e9a` | `0x0800159c` | 22→44 |
| DM-MC02 蜂鸣器 | `ab147fc4273b8a3527cac3bd864a3139ff309d72ca172f742cb6527551eb90fd` | `0x08001d1c` | 22→43 |

通过配对 ELF 定位生产任务，在第一次进入时用硬件断点确认零样本、READY、无许可，写入并读回应用 SRAM 使能请求，解除断点并继续。两板 READY 检查时请求已清零、输出关闭。随后显式使能、过期停用、过期请求清除、恢复后保持关闭、再次使能及最终停用均通过。Host 旧实现首轮错误使能，修复后通过。证据 `out/guard-first-20261215/field-sha256.txt` SHA-256 `e6bf5b5f4ee24622f864992c093991c5941ba0e07049b7858c6d2573da678ddb`。外部负载和连续波形待测。

## 2026-12-15 MC02 DMA 分段与暂停快照

沿用下节 `fc9fc11` DMA Release 与现场条件。原 Robot 固件只读对照中，双读 88 字节 Flash 在第 9 组出现同类错帧。USB 重连后 32 字节及 32＋32＋24 字节两组对照各 16/16 匹配。单一物理根因 UNKNOWN。重新核对、双读、仅写 S0、Verify 与完整读回通过。非停机分段采集完成 16 组，0 组完整双读一致。12 组首时标不同，另 4 组第二份内部序号跨代。暂停后每组双读 88 字节并恢复执行，4/4 组一致，序号 3516→3563，加速度模长 9.77–9.86 m/s²，恢复执行后 tick 均推进。暂停快照通过，非停机连续采样仍 PARTIAL。原镜像恢复后整 S0 匹配，16/16 组静默，Robot 计数 178→835。`out/rc-fc9fc11/field-dma-release/dmmc02/dma-isolated-20261215/SHA256SUMS.txt` SHA-256 `0032789c823ded33a4e4aa9a6cbb09025a45944b44dcb2ef95d08cc46edb949d`。

## 2026-12-15 MC02 DMA Release 复测

沿用 `fc9fc11329503ddb2bec8193944a7d5e332b73c8` 的 DMA Release，HEX `98f112bdb3e3e0a01730e2aa24eb3f3bbb7f52e6713a6e51c976a2fbc9898a4a`。沿用现场确认 3.29 V、执行器隔离，Horco 2.1.0、HID 单包、250 kHz、无目标工作区。写前正序和逆序各读八个 16 KiB 窗口，与原 S0 一致。仅写 S0，HEX Verify 与独立完整读回通过，候选整扇区 SHA-256 `69bda69218770e96182d228c240217f7b142f5eb1f613d8f23902c19d8796142`。

连续双读在第 4 组、二进制快照在第 3 组出现 `expected 0x5 received 0xff`。二进制第 2 组两份 88 字节逐字节一致，时标 138453、序号 6571，时基推进，核心故障为零。仅有一组稳定样本，运行 **PARTIAL**。回退前连接在 `CMD_INFO` 失败。USB 重连后，绑定 MC02 的 Horco，重新核对身份和保护，逆序、正序两份完整 S0 均匹配候选。仅恢复 S0，原 HEX Verify 和独立完整读回通过，SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。复位后 16/16 组静默失能、零核心故障，Robot 计数 190→845，tick 588→2550。恢复 **PASS**。原始文件索引 `SHA256SUMS.txt` 的 SHA-256 为 `8302517e598b28675145bf5abd432d07aba4a213064bd133322ebe65e273a295`。证据 `out/rc-fc9fc11/field-dma-release/dmmc02/dma-20261215-paired/`。

两板及后续板卡默认使用 Horco。使用备用 ST-LINK 时记录原因。每次记录探针型号、固件、USB 序列号、目标线束和速度。 [探针选择与证据](../../tools/debug/README.md)

此处登记当前候选的现场队列。候选以[项目台账](project-status.md)和[PR 依赖表](pr-dependencies.md)的准确 SHA 为准。双板镜像构建及 Board C 的身份核验、备份和恢复见[双板验收流程](dual-board-validation.md)。Issue #18 已于 2026-12-10 关闭，Horco 单工具决策作为历史记录保留；后续 MC02 写入按[双板验收流程](dual-board-validation.md)逐次核对目标、供电、隔离、范围、备份、恢复与写后验证。历史板端结果保留在[执行日志](../architecture/execution-log.md)。

本文件中早于 2026-12-10 的 `Issue #18 BLOCKED` 状态是对应日期的历史快照。它们不表示当前写入状态，也不阻止其他 DM-MC02 开发、集成或实板验收。

## 2026-12-15 PR #224 双板 SPI 资源所有权实板验收

PR #224 的修复提交 `852720b1a15c38947560e96bb26d65d2c2d3cc0e` 已合入 `develop`，合并提交为 `860e70228ec36cab40ef15794db4df833d75e69f`。Push/PR 与合并后的 Actions 均为 41/41。候选使用 Horco CMSIS-DAP FW 2.1.0、xPack OpenOCD 0.12.0-7、HID、SWD 250 kHz。现场确认稳定 3.29 V、执行器隔离且没有外部通信对端。

| 板卡 | Release HEX / ELF / MAP SHA-256 | 涉写范围与写前备份 | 候选运行结果 | 恢复结果 |
| --- | --- | --- | --- | --- |
| Board C STM32F407 | HEX `ac99627712c58f5d3bde63151c2ef65b34cafdb0a912af3aad10302935558f23` · ELF `1d828425d41487abb134972a4dfc98d6be70769f1e56b50cc337b2fdaf214900` · MAP `23d76dfd0d8815babc6ac6bfbc0489380ba4718158405db7dda73d9703ca00e0` | 只写 S0。写前两次整 S0 均匹配恢复档 `cff1d96b102cba48a6b2b31412eb8e2817f981d7485fce158f2ecca3f68fc239`。S1/S2 也已双读匹配，未写入。 | **PASS**。32/32 次陀螺仪 ID 为 `0x0f`，`release=0`、`done=1`、RTOS tick 推进、CFSR/HFSR 为零。 | 整 S0 BIN Verify、独立读回和复位后 3 组核心运行、SysTick 变化与零故障检查均 **PASS**。 |
| DM-MC02 STM32H723 | HEX `f8ca4122a172912dc9931faaec1c9dd31e22db8ae6bbab0fce243295104e97ec` · ELF `7c90f737f82ed5198ac615e981e71c746a6269c68240b7b024b4183302b1d0c5` · MAP `e49879478902f9d61e96d2c5d0942a3f7362f58b2b63c1b9852d9d56b6bad0e9` | 只写 S0。写前两次整 S0 均匹配恢复档 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。 | **PASS**。32/32 次陀螺仪 ID 为 `0x0f`，`release=0`、`done=1`、RTOS tick 推进、CFSR/HFSR 为零。 | 整 S0 BIN Verify、8×16 KiB 分段整 S0 读回及原 Robot 16/16 组静默运行均 **PASS**。 |

最终有效试次各取得 8 组完成态快照。先前试次曾因配置路径、日志重名、重复 DAP 和缺失板卡参数中断。MC02 恢复核对时一次未绑定序列号的只读请求选中了 Board C，读取身份失败，随后绑定 MC02 序列号完成核验。片选准备和释放失败仅由 Host 注入验证。

原始日志、分段读回、配置和摘要位于 本地 `out/starter-spi-claim/field/spi-id-20261215/`。汇总 `SPI-ID-FIELD-RESULT.json` SHA-256 为 `89dea51b2bd3e301e3594ca85ceea8fe9b0ef3ff210cde05851ea3d4bfa0aeb1`。该试次只证明外置 SPI 应用的启动、SPI 资源申请/释放和静态陀螺仪 ID 读取。真实传感器动态采样、外部通信对端、外部负载和独立队员换手仍按各自验收项记录。

## 2026-12-14 DM-MC02 当前 DMA Release 与原镜像恢复

`fc9fc11329503ddb2bec8193944a7d5e332b73c8` 的 `dmmc02-bmi088-dma-release`，HEX SHA-256 `98f112bdb3e3e0a01730e2aa24eb3f3bbb7f52e6713a6e51c976a2fbc9898a4a`，18,684 字节，仅涉 S0。Horco FW 2.1.0、HID 单包、SWD 250 kHz、无工作区，稳定 3.29 V、执行器隔离、UART/P4 无外部对端。候选 HEX Verify、完整 S0 独立读回和复位通过。运行第 16 组发生 CMSIS-DAP `expected 0x5 received 0xff`，此前取得 15 组观察，D-Cache 关闭，时基推进且核心故障为零。稳定完整采样判据未满足，DMA 运行 **PARTIAL**。

初次恢复停在 CMD_INFO。重连后一次整扇区读取有 28 字节差异，而覆盖该区域的独立 320 字节读取与候选一致。另一整读与 1 KiB 循环分段也遇错帧。再次改变采集方式后，以独立会话逐个读取 16 KiB 窗口，正序和逆序各取得完整的 131,072 字节，两份均与写后候选一致。确认芯片和保护状态后仅恢复 S0。原镜像 Verify、独立完整读回和复位后的 16/16 组运行通过。原 S0 SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`，Robot 计数 191→857，CAN 静默，输出失能，核心故障为零。

恢复 **PASS**。Horco 错帧及短暂读回差异的物理来源仍为 **UNKNOWN**。当前 DMA 正式候选稳定采样、D-Cache 开启覆盖及物理恢复仍分开验收。原始证据 `out/rc-fc9fc11/field-dma-release/dmmc02/recovery-20261214-233126/`，`RECOVERY-RESULT.json` SHA-256 `ab2b6c9723124e7d4ba4ac470b8e99af7334ac6d3fb39c54d0135789dfc2bd96`。

## 2026-12-14 RC fc9fc11 ADC Topic PWM 安全链

固定源码 `fc9fc11329503ddb2bec8193944a7d5e332b73c8`，使用源码包中已复建的 `sensor-guard` 外置 Release。该候选包含双板 ADC 超时恢复修复。现场保持稳定 3.29 V、执行器隔离及无外部通信对端。Board C 使用板载蓝灯，DM-MC02 使用板载蜂鸣器。Horco FW 2.1.0、xPack OpenOCD 0.12.0-7、HID、SWD 250 kHz；MC02 写入使用单包、无工作区和 4 KiB 分块。

| 板卡 | HEX SHA-256 | 涉写扇区 | 结果 |
| --- | --- | --- | --- |
| Board C | `3cc088c08fec75053061018d7752b92397d2ce0981e706f62be8618cbf408a76` | S0–S1 | 七个检查点全部通过，样本数 30→52 |
| DM-MC02 | `a430f0582fdf2c3c4655b9724ee14a7f8556a18d8421a7c80787489e6b9bcf5e` | S0 | 七个检查点全部通过，样本数 33→55 |

同一应用经两板公共 ADC、Topic、应用状态及 PWM 接口运行。试次只写已核实的应用 SRAM 暂停／使能控制字。检查点为 READY、显式启用、采样暂停后 SAFE_STOP、陈旧使能请求清除、恢复数据后 READY 且继续失能、再次显式启用及第二次 SAFE_STOP。停用时定时器比较输出关闭、引脚为低。两板 ADC/PWM 状态均为 OK，核心持续运行且 CFSR/HFSR 为零。

Board C 写前双读与可信扇区一致。MC02 第一次读取一致，第二次在 `0x0801bfc4`–`0x0801bffb` 出现 34 个差异字节，当时尚未写入。原始异常文件保留，暂停该次写入。单包配置下对该区域的两次独立 128 字节读取均为擦除态，随后两次完整 S0 读取均与可信原镜像逐字节一致，以此建立新的写入窗口。差异物理来源仍为 UNKNOWN。

两板候选均完成 HEX Verify、独立完整扇区读回和板端运行，原镜像均经 Verify、独立全扇区对账及复位运行恢复。结论为板载 ADC→Topic→PWM 安全链 PASS。真实外部负载、采样标定和波形继续待现场验收。原始证据 `out/rc-fc9fc11/field-sensor-guard/`，`FIELD-RESULT.json` SHA-256 `01aa91e62c7ed2a74ce7e76f12d6105ebb293723f0c9ca78dc28df683801bb22`。

## 2026-12-14 RC fc9fc11 双板 Robot 与 BMI088

固定源码 `fc9fc11329503ddb2bec8193944a7d5e332b73c8`。两板执行器隔离，无外部通信对端，现场确认供电稳定 3.29 V。使用 Horco FW 2.1.0、xPack OpenOCD 0.12.0-7、HID 和 SWD 250 kHz。DM-MC02 采用单包、无目标 RAM 工作区和 4 KiB 写入块。四次均完成写前独立双读、候选 HEX Verify、另一会话整扇区逐字节对账、复位和运行。每次的恢复镜像 Verify、完整扇区读回和复位后运行通过。

| 板卡与配置 | HEX SHA-256 | Flash | Robot 运行计数 | 稳定且新鲜的 BMI088／姿态组 |
| --- | --- | --- | --- | --- |
| Board C Debug | `48147ec035ccbfeb0fddcf46bac2f80f97e8e527598e9ff20a85b04fdf27153c` | S0–S2 | 402→1050 | 8/12 |
| Board C Release | `a82bc6be33f8dc7cdba9b1669e94e1bf02087ef0bdc33c18288186a71abfa5e0` | S0–S2 | 413→1061 | 6/12 |
| DM-MC02 Debug | `ca703ee14ea5876fc79bbf517b34308f7eba5444b310713818fe4d1b19c66595` | S0 | 430→1112 | 6/12 |
| DM-MC02 Release | `ff480d4d7cee92f8b797fbba46a154ce0c7eb6a6ea901051994785702c0ce23c` | S0 | 430→1095 | 10/12 |

每个配置的 12/12 组均确认 CAN 静默、`arm=0`、命令未使能、输出失能、四路目标零、CFSR/HFSR 为零。新鲜数据及 RTOS/HAL 时基持续推进。采样时每组连续读姿态两次，仅将两个快照完全相同且有效的组计入稳定样本。其余组保留原始读数。此结果覆盖隔离条件下的 L6 启动和板载传感器消费。真实 DBUS／裁判信号、CAN 线路 ACK 和 Bus-Off、P4 RS485 方向与差分时序、外部负载的安全恢复及独立队员换手仍按各自判据待验。

原始配置、日志和读回在 `out/rc-fc9fc11/field/` 与 `out/rc-fc9fc11/field-debug/`。索引 `field/DUAL-BOARD-RESULT.json` SHA-256 `15e3266252ae5cba89f02433a8d66e4aa929736827689741254688ac62796bde`，包含配对调试 ELF 和整扇区摘要。

## DM-MC02 ADC 超时后的停止确认

PR #219 `95b5a85a2c6cf27f341bcb98c1718aeba51dbccc` 合入 `develop` `cc2e5b9ff9a292ab8d02f4f0925c735d02ad09d6`。DM-MC02 外置 ADC Debug HEX `e2804ccf0f9d5c13656a045c497ffc1d2b57eabff34ae6a34b9d33db16932828`，Release HEX `f3fa9ce2c8f5a7ad9b9998571f62a3d0700276a56205c19f9753cf4a1a9ce66e`。Horco HID 250 kHz，单包与关闭工作区，执行器隔离。仅写 S0，候选 Verify、独立整扇区读回及原镜像回退通过。

无注入时两份均是 PC4 与 PA5 各 32/32。Debug 在受控断点跳过第一次 PC4 触发，返回超时时确认 ADSTART/ADSTP 为零，ADC12 共享配置保持。后续 PC4 共 31/32、PA5 为 32/32，核心故障寄存器为零。停止持续卡住由 Host 注入验证，物理故障、外部输入响应和精度另验。原始证据在 `out/mc02-adc-stop-confirmation/`，Debug 和 Release 索引 SHA-256 分别为 `ee23a66300a7b9cc20722173f29f1cf48cf5f7f0200add294298c93b37b8904b`、`d6b3757be68587e0de1a5a5d44cfba7d04b2cb25af8fdbd952d4e612a7dd6240`。 [PR #219](https://github.com/StKooofw/RM-EC/pull/219)

## Board C ADC 转换超时隔离与恢复

PR #217 `2f468f3d683274b11df316392e0779a28ebe4497` 合入 `develop` `3b0d6713ef2af9939a4c33d30dbcf36552817d54`。Board C 外置采样 Debug HEX `e6b1bbf5e8d0a71440619439d9439087a4a4733be0d36a2e3832bb1f5d4579de`，Release HEX `07b585274ffc978fab9b83264460975345c86513b2c67ba58645c8f6fed800f2`。Horco HID 250 kHz，执行器隔离。每次仅写 S0，写前双读、候选 Verify、独立整 S0 核对和原镜像回退通过，两次回退后确认运行。

无注入的 Debug／Release 均三路各 32/32。Debug 用硬件断点跳过 ADC3 首次软件触发，确认超时后 ADC3 的 CR2/SR 为零，ADC1 CR2 保持 `0x1`，共享 CCR 保持 `0x810000`。到 32 轮结束时 ADC3 为 31/32，ADC1 两路各 32/32，最后样本三路均为 OK，CFSR/HFSR 为零。这是板端受控注入。外部输入标定、仪器波形和物理故障另验。原始记录 `out/board-c-adc-timeout/`，Debug 索引 SHA-256 `1cc630f25329b03e251cea3156608486c27b0e0d29c27d82ae227f105fdb688a`，Release 索引 SHA-256 `3c1c07df306e135882b48feb1ae18ac5d5fff88c99c42331def202deec06a4cd`。 [PR #217](https://github.com/StKooofw/RM-EC/pull/217)

## 双板 PWM 停用再次确认

PR #215 `38841642ea9c41c9401621cf65a235b7ad71bd02` 合入 `develop` `1f02dc934cccea4783b5fe6e2681bd53d6b240a7`。公共 PWM 的每次停用都会重走硬件确认。Board C `f407-rtos-release` HEX `b91fd5d11f9e5bd8b3df71bd776879aad97bdf57976c4052a32b88c97b45952e`，DM-MC02 `dmmc02-rtos-release` HEX `6c8422caf28543bb2c5b6000a2564dad0ad7da0b7875366eaf361c8c835a6ade`。Horco HID 250 kHz、外部执行器隔离，均仅擦写 S0，写前双读、候选 Verify 和独立整扇区逐字节核对通过。

两板 ADC→Topic→板载 PWM 均通过 7/7 个检查点。失联两次均确认比较输出关闭和引脚为低，陈旧请求被清除，恢复输入时仍保持禁用。显式新请求才能重新使能。两板原镜像 Verify、整 S0 独立读回和恢复后运行通过。模拟高电平故障使用 Host 的 Board C 后端替身。真实外部负载和波形待验。原始证据 `out/pwm-recheck-disabled/`，索引 SHA-256 `8b713b1ccc790fa3bd90d7be88de35b1fc93586ac1a2f2472d66330bf515412f`。 [PR #215](https://github.com/StKooofw/RM-EC/pull/215)

## 双板 L6 输出隔离与输入恢复

PR #212 `bcd4f942efcc6bd2401eaaf0f440d67e23e8d5b8` 的功能树已合入 `develop` `2f0f3f633e578260b4346d28a3699e34a66ed19a`。双板均使用 Horco HID 250 kHz，供电稳定、外部执行器隔离。以下 `*-rtos-release` 候选四次均只写 S0，写前双读、候选 Verify、独立整 S0 读回、原镜像 Verify、完整读回和恢复后运行通过。

| 用例 | Board C HEX SHA-256 | DM-MC02 HEX SHA-256 | 双板结果 |
| --- | --- | --- | --- |
| 隔离回调注入 | `da01385fa51a1b0137367dc7d4f3df473f2e22659175de0f4fe87892f40959b6` | `498616453080ca95e4b75b56c4780a053f321eb7bd54b65606cbd069c375ed3e` | 各 5/5。在输入不可用时从失败的应用失能回调恢复到已确认隔离，保持 FAULT 与禁止输出；输入恢复后进入 READY，另一次显式启动才授权。 |
| ADC→Topic→板载 PWM | `4528e2559f3cae3627f3b66223fd4807b12adad66b0a068a3ad2584109e8d446` | `1c1509a60b420b2a757dc5274707b6b9c9dc411f78d659b405fa3e0291c87a5f` | 各 7/7。暂停采样后比较输出关闭且引脚读为低；陈旧请求被消费；新数据让应用回到 READY 且引脚继续为低；显式请求才开启输出，再次暂停后关闭。 |

核心故障寄存器均为零。替身回调注入验证软件路径。真实外部负载和线端电气隔离待现场验收。原始数据位于 `out/l6-isolation-before-ready/`，两个证据索引 SHA-256 为 `d5a3aaa775cd45b8a5f053f84a14940cff76682c6fe7cf5edc363b1acd0d911d` 与 `33dfaf1430373d83511657cc3cdc7f022905997e0cbd347ad4a9355104c87177`。 [PR #212](https://github.com/StKooofw/RM-EC/pull/212)

## 2026-12-14 双板最高优先级应用启动顺序

PR #210 `b425dea5e33c73b09f36af446e5a3c68761c218d` 已合入 `develop` `194887316d611f235d53160da4f1c9eb9d95d703`。各自从 Flash 运行同一最高优先级外置任务。Board C Debug HEX `43c2287192466bc0c5f7d059164cd081f64520d7453c5a309d4d7d0b95a6bc68`，DM-MC02 Debug HEX `bb434399bcae2c19be5bc69b10b124cfce4b507534ec0d246a8824795dfa0043`。稳定供电、执行器隔离，Horco HID 250 kHz。仅写 S0，候选和恢复 Verify、独立整扇区核对和复位运行通过。

首次进入外置任务时两板均为 System Core `RUNNING`，应用循环计数为 0。Board C 的 Bootstrap／应用优先级为 2／3，DM-MC02 为 3／4。另一次非停机采样分别观察到应用计数 43→52、47→56，CFSR/HFSR 为零。Board C 第一次 GDB 取证遇同名符号歧义，原镜像恢复后重新双读并完成复测。原始日志位于 `out/bootstrap-dispatch-order/field/`，索引 SHA-256 `a8e708b2cbb311730cdccd89df8b1e10d39e66b677ac21d61fb4b4f98ef5766c`。 [PR #210](https://github.com/StKooofw/RM-EC/pull/210)

## 2026-12-14 双板关键故障保留

PR #207 `e08f5640d08eaba909101c4c6cba745e68a29a1b` 合入 `develop` `b10099d362d37846781f42e391a0729c6e6d38b9`。两板继续用稳定供电、执行器隔离和无真实通信对端的台架。Horco FW 2.1.0，HID，SWD 250 kHz。DM-MC02 的写入使用单包、禁用目标 RAM 工作区和 4 KiB 分块。两板各两次完成写前双读、HEX Verify、独立整扇区核对、静默运行和原镜像回退。所有采样中 `arm=0`、`inhibit=1`、CFSR/HFSR 为零。

| 候选 | HEX SHA-256 | Flash 范围 | 5/5 正常运行的 Robot 周期 |
| --- | --- | --- | --- |
| Board C Debug | `0aef8d47b9ca08581bc6548441679f4747a26b8def85968d10b05878f98236d2` | S0–S2 | 441→614 |
| Board C Release | `90029ced0cc29c748073160e18f5131c7b4b119328fb9ee85a388c835a306f0f` | S0–S2 | 431→604 |
| DM-MC02 Debug | `26e2184158be1554cdae6117f8d0e6f02b366bdfe5cc6a9ebbbd42fff70c6e22` | S0 | 456→629 |
| DM-MC02 Release | `2875dcb4ec84bf3cb8e81e4c4738a3f0d6f2b07e642dec74c4717881146e5301` | S0 | 450→621 |

两板 Debug 在 `start_can()` 返回后通过硬件断点注入 `RMEC_ERROR_HARDWARE`。独立 RAM 区的首次及最近 FATAL 均为来源 4、错误 7、次数 1，写入标志为零。CAN 认领清空，控制周期为零。Host 另外覆盖重复 ERROR、后续清理失败及时间回绕。实物故障仍单独验收。该历史在复位后清空。原始记录 `out/retain-critical-diagnostics/` 的 Debug 索引 SHA-256 `1274df16ff9c73feefbcd1b2fd7d50224138837f31602503fe314e5ea8611621`，`release-field/` 索引 SHA-256 `305abe6332f0f120a6d89f9552f78fe48530f7569c5b68cd9915dcf63b80dcef`。 [PR #207](https://github.com/StKooofw/RM-EC/pull/207)

## 2026-12-14 外置应用 UART 诊断出口

`uart_diagnostics.c` 使用 `RMEC_APPLICATION_COMPONENTS=uart_console` 和公共诊断缓冲、同步 UART 零等待写入。Board C `f407-rtos-release` HEX `0f3ff51e72f9ff81b844dfdfba83aa0200465126ea0c19e13cffef9193b069a9` 使用 USART6/PG14，DM-MC02 `dmmc02-rtos-release` HEX `2e36c3b67c02db5cac49e18019f3ed73baae72db9381c889d54c808c6ea0adae` 使用 USART1/PA9。两板供电稳定，执行器隔离，无串口采集对端。Horco HID 250 kHz，仅写 S0，写前双读、候选 Verify、独立整扇区读回及原镜像回退均通过。

两板各 3/3 组非停机采样确认公共驱动接收了警告和恢复记录，Board C 共提交 69 字节，MC02 共提交 68 字节。输出缓冲完整排空、UART 只开 TX、外设 TXE/TC 置位，RTOS tick 分别 1382→1704 和 1438→1758，CFSR/HFSR 均为零。线侧文字、速率和波形待对端采集。原始日志和扇区证据见 `out/starter-uart-diagnostics/`，索引 SHA-256 `6f74995664cab52b29375e67fe4067afe6d91dd1e7ef0e632ee36fa8601aae4e`。

## 2026-12-14 双板参考应用启动诊断

PR #205 `bef552436251de2eadf8d4c14b772a34eb23bf3c` 已合入 `develop` `efbca2e524e7aa613115afd3c74a16e70d6583cd`。Board C Debug HEX `4f649d8fdbad1f6b4e55191dad91f265497e3a0a92e907ac8c701b43b235cac0` 仅写 S0–S2。DM-MC02 Release HEX `f666e4929fbbd5734398bdd124b699bc8090a78eef2ede03ea4766143b3e0c2d` 仅写 S0。稳定 3.29 V，执行器隔离，未接通信对端。Horco FW 2.1.0、HID、250 kHz，MC02 使用单包和禁用工作区配置。两板均通过候选 Verify、独立整扇区读回、正常静默启动和恢复原镜像。各 5/5 组观察保持输出失能、无核心故障，Robot 周期分别 440→611 和 454→631。

Board C Debug 以硬件断点在 `start_can()` 返回后注入 `RMEC_ERROR_HARDWARE`，用项目的 `rmec-robot-log` 读出 `00000004 00000004 00000007 00000003 00000003 00000001`。CAN 认领已释放，`arm=0`，控制周期为零，CFSR/HFSR 为零。此项为板端软件注入。物理故障、真实对端与隔离错误的板端验证仍分项验收。原始日志与完整扇区证据位于 `out/robot-startup-diagnostics/`，索引 SHA-256 `ad4832eb48059ac92c609d614f8677529157fca6859589a2c7b741d9fe7734c9`。 [PR #205](https://github.com/StKooofw/RM-EC/pull/205)

## 2026-12-14 双板外置 CAN Release 与 P4 隔离修复

以 `develop` `4b994752426a7a491e4d93f3bebdee254a9794d5` 构建仓库外 `can_lifecycle.c`，选 `RMEC_APPLICATION_COMPONENTS=can`。双板 Release 通过 System Core prelink/postlink，HEX 与前次归档对应 Release 逐字节一致。试次使用 Horco 2.1.0、HID、250 kHz，执行器隔离，沿用 3.29 V 稳定供电，未接 CAN 对端。MC02 关闭目标 RAM 工作区并使用单包和 4 KiB 写入块。

| 候选 | Release HEX SHA-256 | 五组非停机采样 |
| --- | --- | --- |
| Board C | `82e9219b08ac5249d8645d477e1010fa4289b1d995866cafe717e31d489a5ac7` | RTOS tick 1227→1736，SILM 与 INAK 置位，TX 引脚回到输入 |
| DM-MC02 | `2fa7417e21e645a40eafc0afd9c7b590008033399dc9e301ea896be2748ad7a5` | RTOS tick 1173→1671，MON 与 INIT 置位，TX 无待发，TX 引脚回到输入 |

两次都只擦写 S0。写前独立双读、HEX Verify、另一会话整扇区逐字节读回及复位通过。两板五项 CAN 生命周期操作均为 `RMEC_OK`，各 5/5 组核心故障为零。回退后完整 S0 与写前逐字节一致，两板恢复运行。**无对端静默启停 PASS WITH CONDITIONS**。真实收发、ACK、Bus-Off 与恢复继续按 #15 验收。原始记录 `out/starter-can-release-4b99475/field-sha256.txt` SHA-256 `2814f7538c7e691f0f4c0d490f6bb292bc90d9bf598cb8e2a3d06f24e245a9b4`。

PR #203 `d697b876bd51142cba788f9fc9e7ea95ee4c6447` 修复 P4 外置示例在硬件故障后遗漏的隔离恢复。真实公共驱动的 Host 注入分别验证启动失败和停止失败后的释放，以及隔离持续失败时保留认领。Release HEX `4166e05a295237d1b524cb10aa7bf1080cf3525035330621c781e1f5cc7cf18d` 在 DM-MC02 完成同一只接收流程。仅写 S0，写后与恢复后独立整扇区逐字节对账通过。5/5 组实测启动和释放通过，DE 为低，USART2 时钟关闭，RTOS tick 1197→1744，核心故障为零。回退后原应用正常运行 16/16。物理故障及方向周转仍按 #16 验收。原始记录 `out/starter-rs485-release-on-fault/field/field-sha256.txt` SHA-256 `13756862316bbc53eae194cd4fad16c9fee06a124bf427c696806048e32b537e`。 [PR #203](https://github.com/StKooofw/RM-EC/pull/203)

## 2026-12-14 双板外置 UART RX 与 DM-MC02 P4 RS485 启停

UART RX 外置示例来自 PR #201 `7ebccbdf3454170325de3c899d884f5de93760a9`，与 `develop` 合并提交 `80f781fb42e89c228fbfaae1d031ed2c16c4a485` 的源码树一致。选用 `RMEC_APPLICATION_COMPONENTS=uart_async`。两板使用 Horco FW 2.1.0、xPack OpenOCD 0.12.0-7、HID 和 SWD 250 kHz，现场确认供电稳定 3.29 V、执行器隔离。DM-MC02 使用单包、无目标 RAM 工作区和 4 KiB 写入块。现场通信端口未接对端。

| 候选 | HEX SHA-256 | Flash 扇区 | 三次非停机采样 RTOS tick 首尾 |
| --- | --- | --- | --- |
| Board C Debug | `c783b94167408a417c0afbed75336225a44d6f7d6279b6ffeb724dcc0d241f3a` | S0–S1 | 1385 → 1700 |
| Board C Release | `13e269f0c169cd0d03c745054301e4c0e3bfb2c03dc3edc01af09d997477c74f` | S0 | 1372 → 1698 |
| DM-MC02 Debug | `c17712ad22059fb15b9a4d374f80e11fa2ddc32d7ca1f7c5cc09e337c43e88f0` | S0 | 1433 → 1751 |
| DM-MC02 Release | `8f671e6de999e27fa05027dc6fc48fa1676f0007d2c4b0bdc382997684ee2846` | S0 | 1419 → 1747 |

四次均通过写前独立双读、HEX Verify、写后独立整扇区对账和复位。每次六项操作均为 `RMEC_OK`，记录到 RUNNING、代次 1、`done=1`、零字节、零 GAP，核心故障寄存器为零。回退后整扇区与写前备份逐字节一致，两板恢复运行。**无输入 UART RX 生命周期 PASS WITH CONDITIONS**。异常资源释放由 Host 注入覆盖，真实流量及物理异常恢复按 #14 验收。原始记录 `out/starter-uart-release-on-fault/` 和 `out/starter-uart-release-field-7ebccbd/` 的 `field-sha256.txt` SHA-256 分别为 `74ae5da6bdb7779ba29fa360d2ec5b9111fc06280beee3f019f79d0876cb1846` 和 `e4c3861c24cdcf21f2d4dbd54bb62a7d9dba8c4a7aca0286bb8eb70d691e7386`。 [PR #201](https://github.com/StKooofw/RM-EC/pull/201)

DM-MC02 P4 外置 RX-only 示例来自 `80f781fb42e89c228fbfaae1d031ed2c16c4a485`，用 `dmmc02-rtos-release` 和 `RMEC_APPLICATION_COMPONENTS=rs485`，HEX SHA-256 `997831c2df332d2e86514ed00bedb5c6c44ad4867cefd49df8ed522c00e7a427`。沿用隔离、无对端和 Horco 单包配置。仅擦写 S0，写前双读、HEX Verify、独立整 S0 读回和复位通过。5/5 组非停机样本确认五项操作均为 `RMEC_OK`，首个生命周期 GAP 为 1、代次 1、`done=1`，释放后 DE 为低、USART2 时钟关闭。RTOS tick 1174 → 1703，核心故障寄存器为零。回退的 S0 与写前备份逐字节一致，原 Robot 恢复后 16/16 组静默失能并正常推进。**P4 只接收启停 PASS WITH CONDITIONS**。真实收发、异常恢复和方向周转波形按 #16 验收。原始记录 `out/starter-rs485-release-80f781f/` 的 `field-sha256.txt` SHA-256 `c46d278b39034dbe2da37a22586b339ccf781b43f4879580dbc7ab48cb1d5aa3`。

## 2026-12-14 DM-MC02 RC 84287c4 外置 BMI088 复验

依据固定源码 `84287c44e6b65f7645e25893fba9612b1ab9e1de`，将 `bmi088_app.c` 与采样任务复制到仓库外。构建 `dmmc02-rtos-release`、`RMEC_APPLICATION_COMPONENTS=bmi088`，保留调试符号。候选 HEX SHA-256 `1edb326b82eeeca3f727592c4f0db51a0091f6b04d00f7ecb44f980c5bfbaaac`，与普通 Release 逐字节一致，只写 S0。用同一源码复建 Board C 外置 Release，HEX 与既有板端试次 `2bde0be0dfe399dceccba73e1b87af5b1711d263d1e025fcf9cd1b516bd859d0` 相同，沿用该板原始证据。使用 Horco FW 2.1.0、HID 单包和 SWD 250 kHz，关闭 OpenOCD 目标工作区。写前双读、候选 HEX Verify、独立整扇区读回及启动通过。

18 组非停机快照中，10 组同步匹配外置应用观测和底层新鲜样本，序号 56 → 125，最大样本龄 0 ms，启动尝试为 1。静置加速度模长 9.76–9.88 m/s²。RTOS tick 1,312 → 2,882，核心故障为零。**当前候选外置应用真实 BMI088 采样 PASS WITH CONDITIONS**。姿态标定、采样故障及端到端负载另行验收。2026-12-11 的失联试次保留原结论。

原镜像回退后整 S0 与写前备份逐字节一致，复位和 16/16 组静默运行通过。原始证据在 `out/mc02-external-bmi088-84287c4/`，`FIELD-RESULT.json` SHA-256 `698fa544d88c6f6b12133ed3b4e79bcd2aed43d852c0386a121e91bc389d82ca`。

## 2026-12-14 DM-MC02 RC 84287c4 CAN 控制器静默内环回

源码 `84287c44e6b65f7645e25893fba9612b1ab9e1de` 的 `dmmc02-can-bench-debug`，启用 `RMEC_CAN_INSTANCE_VALIDATION`，默认主动模式关闭。HEX SHA-256 `b16653063deee5ec5520cf4fed68988ff909ffb398b1ad2c01391cb3e95ef264`，与 #15 集中现场包 `RM-EC-wire-field-8335026.zip` 的 DM-MC02 Debug 台架 HEX 逐字节相同。Horco FW 2.1.0、HID 单包、SWD 250 kHz，沿用隔离台架且未接外部 CAN 对端。

只发送内部环回命令 2。31 ms 内发送受理、入队、控制器终态、发送成功及内部接收各 16/16，接收序号 0–15。ACK、发送错误、未确认、取消、接收错误、Bus-Off 均为零。命令前后控制器均为 RUNNING/SILENT，`CCCR.MON=1`、`CCCR.INIT=0`、`CCCR.TEST=0`，核心故障为零。**DM-MC02 控制器内部环回与静默恢复 PASS**。外部收发器、物理 ACK、过滤对端及 Bus-Off 恢复仍按 #15 独立试次验收。

候选仅写 S0，写前双读、HEX Verify、写后完整 131,072 B 对账通过。原镜像回退、独立全 S0 对账与复位通过，恢复后 16/16 组确认驻板应用推进且保持静默失能。原始证据在 `out/mc02-can-loopback-84287c4/`，`FIELD-RESULT.json` SHA-256 `f911bc4cf75bed2ae5fd75d13158c231c3e75f350ded984848ee97e9a04dda86`。

## 2026-12-14 Board C RC 5a46dad 诊断负载、ISR 积压与看门狗复位

`f407-infra-release` 源码 `5a46dad544eb0301681f8e62a43d09e1158c5430`，HEX SHA-256 `12294f9dbf530806a285745f83269ac45d71c8731e2d5c77e9f78b531e608f8d`。STM32F407 连接 Horco FW 2.1.0、SWD 250 kHz。执行器保持隔离，沿用先前 3.29 V 供电记录，未接外部 UART 采集。每次试次只擦写 S0，写前双读、HEX Verify、写后独立整扇区对账和复位通过。

- 诊断任务的 800 µs 预算在台架计算负载下被超过，最大执行时间从 5 µs 到 1,063 µs，CPU load 计数从 2‰ 到 203‰。撤去负载后，两个稳定窗口之间超预算计数保持 144，诊断周期仍推进，CPU load 回到 2–4‰。首轮采样跨越撤命令边界，超预算计数从 140 增至 144，无法用该轮判定稳定恢复。复验增加独立稳定窗口，原日志保留。
- TIM7 ISR 诊断注入使丢弃计数从 0 到 346，任务已消费 353 条。停止注入后积压继续排空，消费总数增至 367，丢弃停在 353 的观测点，恢复计数从 0 到 1。UART 提交计数继续推进，线侧字节未采集。
- 独立看门狗触发前 RCC 快照为 `0x14000000`，自动重启后为 `0x24000000`，`IWDGRSTF` 置位。新一轮 RTOS tick 469 → 1,289，诊断周期 117 → 322，核心故障为零。观测会话未发出复位命令。

**板载诊断负载观测、ISR 积压处理和真实 IWDG 复位与恢复 PASS**。两次均恢复原 S0，完整读回与写前镜像逐字节一致，复位后核心正常运行。实际负载的安全闭环与外部 UART 仍分别验收。原始日志位于 `out/board-c-rc5a46dad-infra-20261214-034228/`，`FIELD-RESULT.json` SHA-256 `4748c7952460dc7e09a33eeb646aa2172b7c8c592018fd032def3940c4dd1f4d`。

## 2026-12-14 DM-MC02 RC 5a46dad 诊断负载与 ISR 积压

沿用同候选 `dmmc02-infra-release` 的 [HEX 与探针配置](#2026-12-14-dm-mc02-rc-5a46dad-独立看门狗复位与诊断恢复)。S0 写前双读、HEX Verify、独立整扇区读回及复位通过。诊断台架计算负载使最大执行时间从 28 µs 增至 1,044 µs，CPU load 从 8‰ 增至 211‰。撤去负载后，两次稳定窗口的超预算计数均为 144，CPU load 回到 8‰，诊断周期继续推进。TIM23 ISR 注入期间已消费 354 条，丢弃 347 条。停止注入后最终样本为消费 367 条、丢弃 353 条、恢复计数 1，核心故障为零。UART 路径记录提交计数，线侧字节待测。

**板载任务超预算与稳定恢复、ISR 积压处理 PASS**。回退原镜像后整 S0 与写前备份逐字节一致，复位与 16/16 组静默运行通过。证据位于 `out/mc02-rc5a46dad-watchdog/load-isr/`，`FIELD-RESULT.json` SHA-256 `393596e3ffb5960031166850700f30936099d355a2fe6cf4e95b7d2d264b4164`。

## 2026-12-14 DM-MC02 RC 5a46dad 独立看门狗复位与诊断恢复

源码 `5a46dad544eb0301681f8e62a43d09e1158c5430` 的 `dmmc02-infra-release`，HEX SHA-256 `0a55bfbc02a33717debcaf62a0bb6ca3822a77dbbdf7e23ed80d6871af837ca2`。Horco FW 2.1.0、xPack OpenOCD HID 单包模式、SWD 250 kHz。沿用稳定供电和执行器隔离，UART/P4 未接外部对端。S0 写前双读、HEX Verify、另一会话完整 131,072 B 对账及启动通过。

在诊断任务运行后，通过 MEM-AP 向测试命令变量写入一次 `2`。监测会话未停核或发出调试器复位。触发前 IWDG1 复位标志为零，RTOS tick 683 → 1,798，诊断周期 170 → 449。之后启动代码记录的 RCC 复位标志为 `0x04420000`，其中 `IWDG1RSTF` 已置位。恢复后 RTOS tick 439 → 1,359，诊断周期 110 → 340，命令清零，核心 Fault 为零。**IWDG 实际复位、复位原因记录与诊断任务恢复 PASS**。外部 UART 日志、真实负载及其他故障来源仍单独验收。

试次结束已恢复驻板镜像，HEX Verify、完整 S0 逐字节对账和复位通过，16/16 组观察确认静默失能和任务推进。原始记录位于 `out/mc02-rc5a46dad-watchdog/`，`FIELD-RESULT.json` SHA-256 `ffe26a19fa49ffa26014195ef5bf0bf7f27c701f21c56f6e71c235bd5e1a0335`。

## 2026-12-14 Board C RC 5a46dad Robot BMI088 Debug/Release 实板复验

源码 `5a46dad544eb0301681f8e62a43d09e1158c5430`。Horco FW 2.1.0、xPack OpenOCD HID、SWD 250 kHz，确认 STM32F407 身份与保护状态。沿用执行器隔离台架和此前 3.29 V 供电记录。两次试次各自将 S0–S2 写前双读与可信原镜像逐字节比较。仅擦写该三个扇区。两份 HEX Verify 与写后独立的 49,152 B 整扇区字节对账均通过。Release 的采样 ELF 对应逐字节相同的带符号构建。

| 构建 | HEX SHA-256 | 非停机快照 | 稳定且有效的姿态快照 | Robot 周期 | RTOS tick | 最大 BMI088 样本龄 |
| --- | --- | --- | --- | --- | --- | --- |
| Debug | `1fce845bb9de152ec11676d322310d1903864a85fa8564f0fb9da48363b6d75c` | 12/12 | 9 | 475 → 1098 | 1427 → 3296 | 30 ms |
| Release | `0e266b835fcc7134b798b6264029ae1fd45c62189bcef32f68571ce6f95a78fc` | 12/12 | 8 | 379 → 1004 | 1138 → 3011 | 29 ms |

两次试次全部样本保持 CAN1 静默、`arm=0`、`inhibit=1`、命令禁用、四轮目标为零、CFSR/HFSR 为零。**板载 BMI088 数据到 Robot 消费者及静默启动 PASS WITH CONDITIONS**。每次均恢复 S0–S2 原始完整内容，各扇区 Verify、独立读回逐字节比对、复位运行通过。受控姿态标定、真实通信和实际负载安全闭环仍待验。原始证据见 `out/board-c-rc5a46dad-robot-bmi088-20261214-031727/`，`FIELD-RESULT.json` SHA-256 `9974c759ceddfce1cb261a129c35783dbe902629c8a30253b7f136535de5c92c`。

## 2026-12-14 DM-MC02 RC 5a46dad Robot BMI088 Release 与回退

候选 `5a46dad544eb0301681f8e62a43d09e1158c5430` 的 `dmmc02-robot-release-bmi088` HEX SHA-256 `34e0686bc4e0787c879aff4c80dd24d423e4970f11f29f1bc236f142d98e0c1f`。STM32H723 使用 Horco FW 2.1.0、xPack OpenOCD HID、SWD 250 kHz。现场确认供电稳定，沿用 VTref–GND 3.29 V 记录。执行器隔离，UART/P4 无外部对端。

写前两次完整 S0 读回均匹配驻板原镜像。此次关闭 OpenOCD 目标工作区，限定在 S0 擦除和写入。候选 HEX Verify 通过，写后另两次完整 S0 各读 131,072 B，均与含填充的期望扇区逐字节一致，SHA-256 `b2589a046e4e02e0bad976fb12b587ec5bc202422c091f67856099e72e08c2bb`。

复位后 12/12 组非停机快照中，RTOS tick 37,084 → 39,108，Robot 周期 12,181 → 12,849。12 组 BMI088 源样本均新鲜，最大样本龄 27 ms，其中 8 组由连续两次相同读数确认有效姿态快照。CAN 全程静默，`arm=0`、`inhibit=1`、四轮目标为零，CFSR/HFSR 均为零。**Release 启动、板载 BMI088 到 Robot 消费者及静默状态 PASS WITH CONDITIONS**。Debug HEX `23cb565d0e29ec68ad51e420c6d4df2cc8d062bd55358b990e3f3015a926e7b9` 与前次已验证镜像逐字节一致，沿用 [12/12 组原试次](#2026-12-13-dm-mc02-修复版-spi2-dma-debug-与-rc-robot-bmi088-debugrelease)。本轮真实 UART/CAN/P4 RS485、实际负载和物理故障恢复仍 **NOT TESTED**。

试次结束已恢复驻板 Robot Release `979a11dbfd4776182532ef697893c1106048e01f`。原 HEX Verify、另一次完整 S0 读回及复位通过。恢复 S0 SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`，16/16 组采样确认正常推进和静默失能。证据位于 `out/mc02-post-reconnect-s0-readonly-20261214-024409/`，`FIELD-RESULT.json` SHA-256 `f0b64cd61bd953021094194eb25c119ff88a5d2784e5d95586ca9ccef13fbaf8`。

## 2026-12-14 双板 ADC Topic 超时失能与显式恢复

外置 `sensor_guard.c` 源码 `ee43577c0d47dfa5759b78c0562de8e86eef2a53`。选择 `adc;pwm`，ADC 任务发布真实转换值，独立监控任务读取 Topic 并拥有 PWM 及应用安全状态。使用 Horco 2.1.0 和 SWD 250 kHz。两份 Release 从 Flash 运行且只涉及 S0。写前各两次独立全扇区读回、候选 HEX Verify、另一会话整 S0 字节对账和复位均通过。MC02 使用关闭目标工作区的直接写入。

| 板卡 | Release HEX SHA-256 | 从 Flash 实测 |
| --- | --- | --- |
| Board C | `6f882fa67991945dd78cc3104fcba72b31784720337340b9c0f099a70ee42a91` | PF10 ADC 消费计数在恢复阶段从 34 推进至 41，显式重新使能时推进至 47。板载蓝灯 PH10 按状态启用或读低。 |
| DM-MC02 | `7b06d33229d3045601802bbd16a161b5938802c551451616233a13942d655a36` | PC4 ADC 消费计数从 38 推进至 44，显式重新使能时推进至 51。板载蜂鸣器 PB15 按状态启用或读低。 |

每板 7 个非停机检查点均满足判据。两次暂停采样分别触发超时和输出禁止，陈旧期间提交的使能请求被消费。恢复收到新数据后先保持低电平和 `READY`，收到新请求后重新启用。两板核心故障寄存器均为零。原 S0 回退 Verify、独立整扇区字节对账及恢复运行通过。MC02 驻板 Robot 再采 16/16 静默运行。**真实 ADC、Topic 与板载 PWM 的中断恢复链 PASS WITH CONDITIONS**。采样中断由调试器写入应用 SRAM 标记触发。实际线侧断开、外部执行器、波形及精确停用延时待验。证据位于 `out/external-sensor-guard-20261214/`。

复审发现 Topic 合并通知时，新样本可能覆盖已经超时的旧样本。修复源码 `29e1a352a17ffedda98ef9938e701ebd49881ed3` 在样本中携带采集时刻，监控任务比较相邻已接收样本的时间差，达到 125 ms 就先失能。Host 执行实际示例的任务入口，在计时器回绕时用新样本覆盖刚好超时的旧数据，检查失能、丢弃陈旧使能请求以及再次显式启用。将阈值判断临时从 `>=` 改为 `>` 时用例在第 3 步失败，恢复后 Host 188/188。

修复后两份 Flash Release 再通过全部七个非停机检查点、候选 Verify 与独立整 S0 对账。Board C HEX `975453f4fd6d214bf7d52c33674f461606e1e2e4addafa480d36bf3ebcb52896`，MC02 HEX `855ae697a54aae08dc912f035fe177c9daca4e99821305bd2d153401d28aa4e9`。两板原 S0 已逐字节恢复并复位。确定性覆盖合并边界来自 Host 测试，实板复验覆盖暂停和恢复链。修复后的原始数据位于 `out/external-sensor-guard-20261214/gap-fix/`。

## 2026-12-14 双板外置 RTOS 应用 ADC 周期采样

源码 `6bb0c323b4fad5813b34cb86408d2c9837c9bdc7` 的 `adc_sampling.c` 从仓库外目录通过 `RMEC_APPLICATION_COMPONENTS=adc` 构建。两板各使用一个静态任务持有 ADC，按 25 ms 调度采样，保存每路完整 32 轮成功和失败计数。使用 Horco FW 2.1.0、CMSIS-DAP HID、SWD 250 kHz。候选均仅涉及 S0，写前独立双读、候选 HEX Verify、独立完整 S0 对账及复位完成。核心故障寄存器为零。

| Release 配置 | HEX SHA-256 | 从 Flash 实测 |
| --- | --- | --- |
| `f407-rtos-release` | `87ee786d9166cee1f7e50677d98211c7dcd7e2a356535825b6637ffcb9563f7f` | PF10、内部温度、VREFINT 各 32/32 转换通过，失败 0，末次原始值 1420、950、1477。PF10 模拟模式，ADC1/ADC3 有时钟，ADC2 未开启。 |
| `dmmc02-rtos-release` | `da2200d063c4e00e53e8e54d22b5db17759cc9c62712e4132945230cf9f0289f` | PC4、PA5 各 32/32 转换通过，失败 0，末次原始值 1290、831。两引脚为模拟模式。禁用 OpenOCD 目标工作区后，候选和回退均走直接写入。 |

两板原 S0 均已 Verify、独立逐字节对账并恢复运行。DM-MC02 原 Robot 再取得 16/16 组静默运行样本。**外置应用实际周期采样 PASS WITH CONDITIONS**。实测外部电压响应、标定、电气故障及恢复未覆盖。原始数据位于 H 盘 `out/external-app-adc-20261214/`。

## 2026-12-14 双板外置应用 PWM 启停与显式恢复

源码 `64d0ae64d868a5e0f9dbbf5be21e944754224531` 的独立 `pwm_lifecycle.c`，在仓库外目录使用 `RMEC_APPLICATION_COMPONENTS=pwm`。两板 Debug/Release 均通过 System Core prelink/postlink，Host 187/187。源码只通过公共 PWM 和应用生命周期 API 控制板载负载。两板各采 31 组非停机快照，依序观察就绪、启用、失能、恢复至就绪、显式重新使能和释放。仅两次启用阶段授予输出许可，计数器与比较输出均开启。其它阶段 GPIO 输入回读为低，释放后计时器时钟关闭。两板的核心故障均为零。

- Board C `f407-rtos-release` HEX `dc2bc4bf5131f039cfe01c88706cfdc5b12fb68a6ed9c99c3305689669736c0c`。Flash 仅 S0，Horco 2.1.0、HID、SWD 250 kHz。TIM5 CH1 启用期读到 PH10 高、低，显式重启期确认计数器及通道开启。写前双读、HEX Verify、独立整扇区对账及回退复位通过。原 S0 SHA-256 `cff1d96b102cba48a6b2b31412eb8e2817f981d7485fce158f2ecca3f68fc239`。
- DM-MC02 `dmmc02-rtos-release` 的 Flash HEX `cbea04250403ce191209c8b19f11109f758a76d44142235b7dde6e2a30815e6b`。Horco 2.1.0、HID 单包、SWD 250 kHz。候选写入遇 `expected 4, got 54`，两次独立完整 S0 读回确认仅写入 4 KiB 前缀。原镜像 Verify、整 S0 回读及复位运行 16/16 通过。随后以相同 Release 对象重链接至 AXI SRAM，SRAM BIN `40a1384437cfdd3098a999e7cf29332825f53315aa48a45b55725365fec8e1b9`。RAM 写入读回及启动通过，两次 TIM12 CH2 启用都读到 PB15 高、低。试次后 S0 与已核验的恢复件逐字节一致，原驻板程序正常运行。

Board C Flash 及 DM-MC02 SRAM 的板载台架行为 **PASS WITH CONDITIONS**。本 MC02 外置应用 Flash 运行、直接示波器频率/占空比、外部执行器输出及真实故障注入均 **NOT TESTED**。原始日志与镜像在 H 盘 `out/external-app-pwm-20261214/`。

### 2026-12-14 DM-MC02 同一外置 PWM Release Flash 补测

使用合并源码包 `f6f6f6a9e0ab8ffff9bf7be2d21b098b783269da` 复建 `dmmc02-rtos-release`，HEX SHA-256 `cbea04250403ce191209c8b19f11109f758a76d44142235b7dde6e2a30815e6b`，与上次写入候选逐字节一致。Horco 固件 2.1.0、HID 单包和 SWD 250 kHz 保持一致，OpenOCD xPack `0.12.0+dev-02228-ge5888bda3-dirty` 在加载 H7 target 前设 `WORKAREASIZE=0`。日志确认候选四块及回退十一块均通过单次内存访问写入。候选负载 14,316 B、仅擦写 S0；写前独立双读、HEX Verify 及独立整 S0 对账均通过。候选整 S0 SHA-256 `2ec75c0498271344d984ce4df7a5b368a6c89489d046b48e4e767550ae16a9ad`。

Flash 复位后 30 组非停机快照覆盖全部六阶段。两次启用均读到 PB15 高低电平；停用及恢复至就绪时回读为低，释放后 TIM12 时钟关闭。核心故障为零，RTOS tick 1058→3568。**Flash 启动与板载 PWM 生命周期 PASS WITH CONDITIONS**。回退 Verify、完整 S0 对账和复位通过，原 S0 SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`，驻板 Robot 恢复后 16/16 组保持静默和输出失能。两次操作无 CMSIS-DAP 错帧。此前失败试次保留，错帧的物理来源仍未确定。直接波形、外部负载和真实故障注入仍待验。证据见 `out/mc02-pwm-flash-nowork-20261214-005606/`。

## 2026-12-14 Board C 板载 IST8310 与 I2C3 恢复

由 RC `79a0895f991fd313cfe1d4dcd9c9ee5285f0eddf` 的精确源码包构建。使用 Horco FW 2.1.0、CMSIS-DAP HID、SWD 250 kHz。实测使用板载传感器，无外加通信对端。写前对涉写扇区各独立双读并匹配可信恢复件，候选 HEX Verify、独立整扇区对账及复位完成。两次均恢复原镜像，原扇区 Verify、独立读回对账和复位后核心运行通过。

| 配置 | 镜像 SHA-256 | 实板结果 |
| --- | --- | --- |
| `f407-release`，`RMEC_BOARD_C_IST8310_DIAGNOSTIC=ON`，S0 | `70c7a39ab42f0c7e4730b826117f3c89e3525d6762f0c020a4100525a096d454` | I2C3 配置为 400 kHz，WHO_AM_I `0x10`，常规 ID 读 1000/1000，16 组有效磁场样本无采样错误。探测不存在的地址得到 ADDRESS_NACK。1 ms 事务超时触发去初始化及重新初始化，随后正确读回 ID，并成功释放 I2C3。 |
| `f407-rtos-release`，`RMEC_BOARD_C_SENSOR_DIAGNOSTIC=ON`，S0–S1 | `e38477a3502f17170a5c304801cf4ec8865c02815825d24e42ddc315377dd97e` | RTOS 传感器任务完成 NACK 试次、正确 ID 复读、后续采样和 I2C3 释放。两轮合计 19 组有效磁场样本，29 次数据未就绪，0 次样本错误。随后 BMI088 SPI1 有效样本数 28→97，RTOS tick 2014→3477，8/8 组核心故障寄存器为零。 |

板载 IST8310 实际 I2C 事务、受控地址 NACK 恢复、裸机短超时重建与 RTOS 消费者运行均通过本次判据。磁场标定、总线时序波形、物理断线及外部 I2C 对端 **NOT TESTED**。原始数据、映像哈希和读回保存在 H 盘 `out/board-c-ist8310-rc79a0895-20261214/`。

## 2026-12-11 双板 L6 周期应用运行及恢复

候选来自 PR #168 的源码 `dbe1fa55fee039b64d1ae4de7d69701000630c53`，使用现场包 `RM-EC-L6-periodic-dbe1fa5.zip`。Board C 使用 Horco `8147221232`（COM11），DM-MC02 使用 `0340448332`（COM5）。两板均使用 Horco FW `2.1.0`、xPack OpenOCD `0.12.0+dev-02228-ge5888bda3-dirty`、HID、SWD `250 kHz`。现场报告两板供电稳定在 3.29 V，测点未记录。Board C 执行器已确认物理断开，本批没有外部协议对端。

| 板卡与配置 | 涉写扇区 | HEX SHA-256 | 稳定样本 | 结果 |
| --- | --- | --- | ---: | --- |
| Board C Debug | S0–S1 | `8a893eda762fecc5b4ac65eeb4a8608fb4fab6d453d50e222cb63d01a9d14d35` | 61/64 | PASS WITH CONDITIONS |
| Board C Release | S0 | `994c354d3e2ba3f91a6241e35a34e160a24ca72ef6ad7bdcd3f38e02ad491065` | 62/64 | PASS WITH CONDITIONS |
| DM-MC02 Debug | S0 | `d761cd72897ca1ef5772e7ebec79eff05f40f456cb122f9ca13a7bd9b0279595` | 61/64 | PASS WITH CONDITIONS |
| DM-MC02 Release | S0 | `904dfaa8c97a10d603120977c1d62e6f1e55d8f5a1bce54eada3cd51386a7e34` | 63/64 | PASS WITH CONDITIONS |

四项均完成写前独立双读、Verify、独立整扇区读回、复位运行、采样及恢复。每项观测到 11 轮合成输入超时失能、新消息及显式重新使能，采到的 12 个相邻发布时间间隔均为 500 tick。实际负载下的错期、物理执行器输出、真实通信对端和独立队员换手仍 **NOT TESTED**。原始日志、ELF/MAP/HEX 摘要、写前写后及恢复读回位于 H 盘工作树 `out/board-c-l6-{debug,release}-live-20261211/` 与 `out/mc02-l6-{debug,release}-live-20261211/`，各有 `candidate.json` 和 `FIELD-RESULT.json`。

### Board C 写入范围事件与纠正试次

首次试次 **FAIL，已恢复**。将 UART 现场版 `f407-robot-debug`（HEX `8fe5dace08515f19d1ed465884e8e94737902e7782f2b45d3bd837d70e2dd828`，S0–S1）的预检用于同名标准版（HEX `bd326316fabc64e7c7621115431dde1a6d81178e7ee322636d140041f71505ff`），造成标准版写入 S2。该会话已执行写入、Verify 和复位，整扇区对账发现超范围写入。S0/S1 以当次双读恢复，S2 以 2026-12-08 两份一致的完整读回恢复，并核对 2026-12-04 恢复副本。现场确认期间无额外 S2 写入、执行器已断开。恢复后独立读回的 49,152 B 与锁定恢复件逐字节一致，复位后核心故障为零。S2 恢复 SHA-256 `88f65d5041bb7e8bbadf3b86a8e9bc6fc148be24e792780498cfabf673f03c50`。原始证据见 `out/board-c-live-20261211-write/` 的恢复日志和扇区文件。其 `live-evidence.json` 是恢复前快照。

重新从标准固件包提取确切成员，核对板卡、HEX SHA-256 和全部涉写 S0–S2 后，另行完成 RC `8335026138da018ef9d9cd88a3fb6f5accfe99e7` 标准 Robot Debug 的双读、写入、Verify、整扇区对账、运行及回退。16/16 非停机样本中 CAN1 `SILM=1`、`LBKM=0`，`arm=0`、输入失能、四轮目标为零，核心故障为零。HAL 与 RTOS 各推进 2,055 tick，Robot 推进 687 周期。静默启动与软件输出抑制 **PASS WITH CONDITIONS**。首次 BTR 地址错误的日志已保留，结论采用正确地址 `0x4000641c` 的 `runtime-corrected.log`。证据见 `out/board-c-standard-robot-debug-20261211/`。后续写入前以实际文件 SHA-256、板卡和全部涉写扇区锁定候选，独立读回匹配后再复位运行。

### DM-MC02 驻板 Robot Release 恢复后运行

L6 试次后恢复驻板 Robot Release `979a11dbfd4776182532ef697893c1106048e01f`。S0 独立整扇区读回逐字节一致，SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。Debug 试次恢复后的 40 组非停机观察中 RTOS 从 454 推进至 4,948，Robot 从 153 推进至 1,650，首尾核心故障为零。证据见 `out/mc02-l6-debug-live-20261211/restored-robot-runtime.log` 和 `out/mc02-l6-release-live-20261211/` 的恢复读回与复位日志。CMSIS-DAP/HID 历史重复响应的物理来源仍 **UNKNOWN**。

### 双板标准 RC Robot Release 静默运行

使用标准固件包源码 `8335026138da018ef9d9cd88a3fb6f5accfe99e7`，沿用本批 Horco 和供电条件。每板均在写入前核对包成员的 ELF、MAP、HEX 摘要和全部涉写范围。每个涉写扇区在两个独立会话中读取并与已有恢复件对账。HEX Verify 和另一个只读会话的独立整扇区对账完成后才复位。运行样本通过无工作区的 MEM-AP 采集。

| 板卡 | HEX SHA-256 | 涉写 | 运行结果 |
| --- | --- | --- | --- |
| Board C | `92a05381fd9a5e1a4cc406144804228fe5bed50fb26bde3c935fb2129b1e83c9` | S0–S2 | 16/16 样本。HAL 和 RTOS 各推进 2,055 tick，Robot 推进 687 周期。CAN1 静默，`arm=0`、无有效输入、输出抑制、四轮目标零，核心故障零。 |
| DM-MC02 | `447797553eab2d23de0d8243830bb14bf2a6d5584c5f3ddd84ee8a4b428883fa` | S0 | 16/16 样本。HAL 和 RTOS 各推进 1,959 tick，Robot 推进 653 周期。软件 CAN 模式为 SILENT，`arm=0`、输入失能、输出抑制，核心故障零。 |

两板候选的 Flash Verify 与静默运行子项 **PASS WITH CONDITIONS**，适用条件为无真实输入和外部对端。Board C 回退后 S0–S2 共 49,152 B 与原镜像逐字节一致，复位后核心故障为零。MC02 的回退状态按其独立恢复记录判定。原始证据位于 `out/board-c-standard-robot-release-20261211/` 与 `out/mc02-standard-robot-release-20261211/`。

DM-MC02 首次回退 **FAIL**。`flash write_image` 报 `Error connecting DP: cannot read IDR` 和 `error waiting for target flash write algorithm`，退出时还报告 Flash 锁定操作失败。下一只读会话在 CMSIS-DAP `CMD_INFO` 无响应。现场将 Horco 按原端口重连后，两份独立完整 S0 读回逐字节一致，SHA-256 `ab65a633c6f79551d6b634f0b6d5dd246ec9212f77fe9f50fd2288411ee1dd70`。读回显示前 32 KiB 已匹配原镜像，其余为擦除态。仅补写 `0x08008000–0x0800a9ff`，无额外擦除。补写 Verify 通过，独立完整 S0 读回与原镜像 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a` 逐字节一致。复位后 16/16 样本核心故障为零，RTOS 从 16,200 推进到 18,162，Robot 从 5,389 推进到 6,043。**原镜像已恢复**。证据见该目录的 `restore.log`、`s0-reconnected-*.log`、`restore-tail.log` 与 `restored-runtime.log`。链路失效的物理根因仍 **UNKNOWN**。Issue #18 保持 CLOSED。

同一 RC 的 DM-MC02 标准 Robot Debug 补测，HEX SHA-256 `05e5f3bb1ecbc918526faeff71e8c4c2fdc896ba4d49fc44e18de400b93c8c02`。S0 写前独立双读与可信原镜像匹配，候选及原镜像分别以 8 KiB 写入块执行，每次仅擦除 S0。两次均完成对应 HEX Verify 和独立全扇区逐字节对账。候选复位后 16/16 样本中 HAL 和 RTOS 各推进 1,961 tick，Robot 推进 655 周期，`arm=0`、CAN 软件模式 SILENT、输入失能、持续输出抑制，核心故障为零。静默运行子项 **PASS WITH CONDITIONS**。原镜像复位后同一采样脚本再取得 16/16，任务推进且核心无故障。原始记录见 `out/mc02-standard-robot-debug-20261211/`。本次分块成功，链路历史故障根因仍未判定。

### Board C 外置 L6 应用板载 BMI088 采样

源码 `49d1246d45447f23bc50f6409b19fe3e60c00acb`，现场包 `RM-EC-external-bmi088-field-49d1246.zip` 的 `f407-rtos-release`，HEX SHA-256 `2bde0be0dfe399dceccba73e1b87af5b1711d263d1e025fcf9cd1b516bd859d0`。仅写 S0，写前双读、HEX Verify、独立整扇区对账及复位均完成。12 对非停机采样中，两对连续读取的整结构完全一致且通过新鲜度条件，序号从 224 到 353，样本龄均为 0 ms，启动尝试计数均为 1，测得加速度模长为 9.81–9.85 m/s²。其余十对因读取期间应用更新而未用于结构结论。全部采样的 CFSR/HFSR 为零。板载传感器数据确实到达外置应用，启动与持续采样子项 **PASS WITH CONDITIONS**。本次没有改变板姿态，安装轴、量测精度和故障注入恢复仍待验。S0 回退读回与原镜像逐字节一致，复位通过。原始记录和解码结果见 `out/board-c-external-bmi088-release-20261211/`。

### DM-MC02 同批外置 BMI088 Release

同源码 `49d1246d45447f23bc50f6409b19fe3e60c00acb` 的 MC02 Release HEX SHA-256 `ab4291e9812f3f2e9ae524cc71ee24f200f7e3eb812c411b609b9159fdee67c1`。首次烧录与整 S0 匹配，BMI088 采样时发生 CMSIS-DAP 错帧，没有取得可判定的新鲜样本。原镜像经物理重连、范围对账、补写及全 S0 验证恢复。后续使用已在 I2C 试次通过的单包模式和 4 KiB 分块补测，仍在偏移 `0x4000` 写入时报 Horco 链路错误，未到候选 Verify 或运行。重连后两次独立完整 S0 读回一致，确认候选仅写入前 16 KiB。仅回退已锁定的 S0，Verify、完整逐字节读回与复位通过，原镜像 S0 SHA-256 为 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。原镜像复位后 16/16 组样本任务推进，核心无故障。BMI088 实板功能保持 **HARDWARE VERIFICATION PENDING**，Horco 物理根因仍 **UNKNOWN**。两次试次原始证据见 `out/mc02-external-bmi088-release-20261211/` 与 `out/mc02-external-bmi088-release-quirk-20261211/`。

## 2026-12-11 双板外置 L6 I2C 启停

使用 `RM-EC-application-i2c-multisource-field-03260e5.zip` 的两份 Release 候选，源码 `03260e5167d87a138ed944be55f7c4a598d9cd4e`。两板均由 Horco FW 2.1.0、HID、250 kHz 操作，供电沿用本批现场报告的稳定 3.29 V，未另记测点。两板 S0 写前独立双读与可信归档一致，写入后 HEX Verify、独立整扇区逐字节对账和复位均通过。MC02 本次使用 `cmsis-dap quirk enable` 和 4 KiB 写入块。

| 板卡及绑定 | HEX SHA-256 | 非停机采样 | 结论 |
| --- | --- | --- | --- |
| Board C I2C3 | `1f0695088c31358ddeaa5fe4fe6bed1ae91aab54ce9d72cf45a0e32f2dad928b` | 5/5 `DONE=1 INIT=0 DEINIT=0`，RTOS tick 1335→1820，CFSR/HFSR 全零 | 启停 PASS WITH CONDITIONS |
| DM-MC02 I2C1 | `db87b3a81a0e0207cf2a7dcf1f3ec69a3c2d0404b91cb9c772a497caf646d8e3` | 5/5 `DONE=1 INIT=0 DEINIT=0`，RTOS tick 1376→1855，CFSR/HFSR 全零 | 启停 PASS WITH CONDITIONS |

外置应用通过公共 API 完成实际 I2C 资源初始化和释放。本试次未发起总线事务，线侧传输及异常恢复另行验收。两板原镜像均已恢复，独立 S0 读回与写前逐字节一致并通过复位。MC02 回退后另取得 16/16 组静默运行样本。原始日志、候选、扇区镜像和 `FIELD-RESULT.json` 位于 H 盘 `out/board-c-i2c-lifecycle-release-20261211/` 和 `out/mc02-i2c-lifecycle-release-20261211/`。

## 2026-12-11 Board C 外置 L6 公共输入组件

源码 `8d423a4714446422a4f92b4cb1265992db566a46`，`RM-EC-application-components-field-8d423a4.zip` 的 `f407-rtos-release`，HEX SHA-256 `c55842e18f164e52e374ab426a105595591340390f665f12e53da3617a388c20`。使用 Horco `8147221232`、FW 2.1.0、HID、250 kHz。供电沿用本批现场报告的稳定 3.29 V，测点未另记。执行器和外部对端均未接入。仅写 S0，写前独立双读、HEX Verify、写后整扇区对账、复位和独立回退对账均完成。

5/5 组非停机样本中应用周期从 4 推进到 17，DBUS 有效标记为 1，裁判更新掩码为 1，解析限额为 80，PID 限幅结果为 `0x42a00000`（80.0），CFSR/HFSR 始终为零。外置应用装配和实际任务调用公共组件子项 **PASS WITH CONDITIONS**，输入为固件内置测试帧。UART 真机对端、协议线侧错误恢复、物理输出及独立队员换手仍待验；MC02 此候选未实测。原 S0 已逐字节恢复并复位。原始候选、转储、日志和 `FIELD-RESULT.json` 位于 H 盘 `out/board-c-l6-input-components-release-20261211/`。

## 2026-12-11 Board C 外置应用 CAN 静默启停

外置 `can_lifecycle.c` 以 `RMEC_APPLICATION_COMPONENTS=can` 构建，源码 `fdb212e29c34d3f4f551b01010b1b2a8a0e9368e`，`f407-rtos-debug` HEX SHA-256 `247d11d297db502d2c9850727b4dfb868755ba26dae5cd49993828ad816f7c0b`。使用 Horco `8147221232`、FW 2.1.0、HID、250 kHz。沿用本批现场报告的稳定 3.29 V，测点未另记，无外部对端或执行器。候选涉及 S0–S1，逐扇区写前双读、HEX Verify 和独立整扇区对账均通过。

5/5 组非停机样本确认初始化、启动、诊断、停止和释放均返回 `RMEC_OK`。启动时的诊断状态为 `RUNNING`；释放后 CAN1 硬件保留 `SILM=1`、`INAK=1`，PD1 回到输入状态。RTOS tick 1139→1654，核心故障为零。Board C 静默启停 **PASS WITH CONDITIONS**。原 S0–S1 共 32,768 B 已逐字节恢复，复位通过。原始记录在 H 盘 `out/external-can-lifecycle/board-c-live/`。DM-MC02 此示例的软件构建通过，实板运行待验；两板真实 CAN 对端的收发、ACK 和故障恢复继续按 Issue #15 验收。

## Board C 外置应用异步 UART RX 启停

Board C `f407-rtos-debug` 使用外置 `uart_rx_lifecycle.c` 和 `RMEC_APPLICATION_COMPONENTS=uart_async`。源码 `fd6e7faf8242d0b06c91399ea47cfbd680f43957`，HEX SHA-256 `c2bf4067cf8fb1f57ba2452d884d713ed7205bc8abdec449aec9e245791ed2ea`。使用 Horco `8147221232`、FW 2.1.0、HID、250 kHz，沿用现场报告稳定 3.29 V，测点未另记。候选 S0–S1 写前独立双读、HEX Verify 和整扇区读回匹配后复位运行。

5/5 组非停机样本确认初始化、启动、状态读取、RX drain、停止和释放均为 `RMEC_OK`。记录到 `RUNNING`、运行代次 1、收到字节和 GAP 均为 0，RTOS tick 1134→1649，CFSR/HFSR 全零。无外部输入时的 RX 生命周期 **PASS WITH CONDITIONS**。原 S0–S1 共 32,768 B 已逐字节恢复并复位。DM-MC02 此示例仅完成软件构建，真实 UART 数据与异常恢复继续按 Issue #14 验收。原始文件位于 H 盘 `out/external-uart-rx/board-c-live/`。

## DM-MC02 外置应用通信资源启停与回退

2026-12-11 两份 Debug 候选使用 Horco FW 2.1.0、HID、250 kHz、`cmsis-dap quirk enable` 及 4 KiB 写入块。两次均完成 S0 写前独立双读、HEX Verify、候选整扇区独立对账和复位。候选各取得 5/5 组非停机样本，核心故障均为零。无外部对端，现场沿用先前供电记录。

| 候选 | 源码与 HEX SHA-256 | 实板结果 |
| --- | --- | --- |
| P4 RS485 RX-only | `15fe3b48fee7ce62904b89b4de0cb072df5556d2` / `5a95751b23d4c1297794d9cf0f742014ec9fe203ac59be3b30c3af10dbf77ef5` | 初始化、启动、首个生命周期 GAP、停止和释放均符合预期。释放后 DE 为低，USART2 时钟关闭，RTOS tick 1083→1620。**PASS WITH CONDITIONS**。原始记录 `out/external-app-rs485-baseline/mc02-rx-live/`。 |
| FDCAN1 静默 | `fdb212e29c34d3f4f551b01010b1b2a8a0e9368e` / `8a3d05d55261ca3dadfdb984bbc77143046b08796c1b16b64b34c6dbf494bbc8` | 公共 API 启停及释放成功。回到 INIT，MON 仍为 1，TX 无待发，PD1 回到输入。RTOS tick 1070→1575。**PASS WITH CONDITIONS**。原始记录 `out/external-can-lifecycle/mc02-live/`。 |

2026-12-13 的 USART1 RX Debug 候选源码 `fd6e7faf8242d0b06c91399ea47cfbd680f43957`，HEX SHA-256 `55af708692de229b36051aecec120ab297c6e351e61bffe34e664c78e7fd6f9e`。现场确认供电稳定、外部通信端口未接设备、执行器隔离。目标核验及写前独立双读通过。候选在首个 4 KiB 块写入时发生 Horco 连接错误，后续日志有 `WriteFile 0x0000048F`，未到 Verify 或候选复位。故障后两次独立读回确认 131,072 B 的 S0 全为擦除态，SHA-256 `b5a41c3758763bbec72769fab4a2533bf2db0b6312d93d25a695f9e4b9e02260`。复核目标及保护状态后直接写回已锁定的原镜像。UART 候选烧录试次 **FAIL**，运行 **NOT TESTED**。原始记录 `out/external-uart-rx/mc02-live-20261213/`。当前证据未定位 Horco 失联的物理原因。

三次均恢复原镜像。恢复 Verify 与独立 S0 字节对账通过，原镜像全 S0 SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`，每次复位后均取得 16/16 组正常运行样本。真实 UART/CAN/RS485 输入、有效收发、ACK、方向切换波形和故障恢复继续按 #14–#16 单独验收。

## 2026-12-13 DM-MC02 驻板 UART RX 只读复核

驻板 Robot Release 源码 `979a11dbfd4776182532ef697893c1106048e01f`。本次完整 S0 读回与此前恢复件逐字节一致，SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。Horco `0340448332`、FW 2.1.0、HID 单包兼容、250 kHz。MEM-AP 未停核、复位或写 Flash，未读取会消费数据的 RDR。现场供电稳定，外部端口无对端，执行器隔离。

8/8 组寄存器样本确认 UART5 DBUS、USART1 裁判均处于仅接收状态，外设时钟、RX IRQ、NVIC 和 REACK 均已置位。UART5 `BRR=640`、两停止位、偶校验，USART1 `BRR=556`、一停止位、无校验，对应 64 MHz APB 下配置的 100000 8E2 与 115200 8N1。RTOS tick 1071823→1073151，Robot 周期 356920→357362，CFSR/HFSR 全零。驻板 RX 配置和任务推进子项 **PASS WITH CONDITIONS**。

两路软件状态各 5/5 为 `RUNNING`，运行代次 1。DBUS GAP 为 0，裁判 GAP 与帧错误分类计数均为 1714，采样窗口内保持不变。历史 Debug 试次中的计数不一致仍保留为原试次记录。当前 Release 可以确认计数一致，错误物理来源仍 **UNKNOWN**。软件布局来自同优化的带类型 BSP 对象，去掉调试信息后核对原 Release 编译对象的内容、指令和重定位。原始日志、布局和 `FIELD-RESULT.json` 位于 `out/mc02-resident-uart-readonly-20261213/`。外置 USART1 候选运行和真实 DBUS／裁判对端继续按 Issue #14 验收。

## 2026-12-13 DM-MC02 ADC1 双通道转换

源码 `de08c07718e56bd088af692ac26aa47f2f5f5544`，`dmmc02-debug` 加 `RMEC_ADC_BENCH=ON`，HEX SHA-256 `213eaa29867fd572513bd2e1544c7459eac72960f27867745f310517f1451d38`。Horco `0340448332`、FW 2.1.0、xPack OpenOCD HID 兼容模式、250 kHz。沿用本次确认的供电和隔离条件，未对模拟端注入已知电压。写前独立双读、HEX Verify、独立整 S0 逐字节对账及复位均通过。

5/5 组非停机快照均确认 ADC 启动首次成功、32 轮循环已完成、末轮 PC4／ADC1_IN4 和 PA5／ADC1_IN19 转换均返回 `RMEC_OK`。末轮 12 位原始计数分别为 1312 和 942，以假设 VREF+ 3300 mV 得到输入等效值 1057 和 759 mV。HAL tick 489→1110，CFSR/HFSR 全零。启动与末轮转换 **PASS WITH CONDITIONS**。台架只保留末轮状态，逐轮成功率、参考与引脚标定、外部电压响应和异常恢复仍待验。

第一次回退在偏移 `0x4000` 时因 Horco 失联中止。两次独立完整读回一致，确认前 16 KiB 已与原镜像匹配、其余仍为擦除态。无额外擦除，仅补写七个已确认缺失的 4 KiB 块。原 HEX Verify 和独立完整 S0 字节对账通过，原镜像 S0 SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。复位后 16/16 样本任务推进且核心故障为零。Horco 的物理失联原因仍未知。原始日志、镜像和 `FIELD-RESULT.json` 位于 H 盘 `out/mc02-adc1-20261213/`。

## 2026-12-13 DM-MC02 BMI088 轮询与 SPI2 DMA 实板对照

使用 Horco `0340448332`、FW 2.1.0、HID 单包兼容及 SWD 250 kHz。各候选使用实际 H723 Debug 编译对象，将向量、代码和数据初值重链接到 AXI SRAM。物理装载区间核对后逐字节读回 SRAM，才从复位入口运行。每轮结束重启原驻板镜像；131,072 B S0 与试次前逐字节一致，原镜像任务推进且核心故障为零。没有擦写 Flash。

| 工况 | 源码 / SRAM BIN SHA-256 | 运行结果 |
| --- | --- | --- |
| SPI2 轮询 | `b390b6502a196a5497a8ec94560044910084fcb6` / `27c518a1abcf7d97f6820c1ba7609563cc59205c7b14a6399b8d7319ea6c4c91` | 16 组中 5 组稳定新鲜样本，序号 1660→1735，加速度模长 9.76–9.82 m/s²。 |
| 原 SPI2 DMA | `b390b6502a196a5497a8ec94560044910084fcb6` / `abc12ae52343b9cce5c54b37bc309212bb8e38a51c034af0f356c09c71ff13e4` | 16/16 组报告超时，有效样本 0。独立寄存器诊断的 7/7 组显示两 DMA `NDTR=0`，SPI EOT/TXC 均置位，两软件 DMA 完成记录为零。 |
| 修复后 SPI2 DMA，D-Cache 关闭 | `8b51d7882db263524c65c005d923a0d4ac13e950` / `45c70481b100a9faf80419871f53d1a0d056885dd799cbfa9531de43de8648b9` | 16 组中 4 组稳定新鲜样本，序号 67→146。 |
| 修复后 SPI2 DMA，D-Cache 开启 | `8b51d7882db263524c65c005d923a0d4ac13e950` / `04d1c5873e033c2382d5eec282df85bdebe3bd5725964770453aeb9a77bee37e` | 16 组中 8 组稳定新鲜样本，序号 25→141。`SCB->CCR.DC=1`，加速度模长 9.75–9.83 m/s²。 |

DMA IRQ 改为在单次交换期间累积已观察到的状态，仅清对应硬件标志。Host 复现完成 IRQ 后再到一次无标志的 IRQ，旧代码失败、修复后通过。板端新鲜样本仅采用前后读取一致且时标及序号匹配的记录。轮询和修复后 DMA 的 SRAM 诊断 **PASS WITH CONDITIONS**，覆盖板载传感器真实采样。正式 Flash 候选、SPI 波形、安装轴标定与实物故障注入恢复仍待验。本次结果也不解释 Horco 历史掉线。证据位于 H 盘 `out/mc02-bmi088-{sram,dma-sram,dma-snapshot,dma-fixed-sram,dma-cached-sram}-20261213/`。

## 2026-12-13 DM-MC02 SPI2 DMA Debug 正式 Flash 启动

修复源码 `8b51d7882db263524c65c005d923a0d4ac13e950`，固件输入与 PR #179 合并提交 `1a7270b10a59ae77bf5bebf9d60b71c00d48ee9e` 一致。`dmmc02-bmi088-dma-debug` HEX SHA-256 `49a95dbc54ac98060a5b42b4771c0806a54517852bd27f7c89eb43f1db2fb6b5`，有效载荷 17,444 B。使用 Horco FW 2.1.0、CMSIS-DAP HID 单包兼容、250 kHz。S0 写前双读、HEX Verify 和另一次完整 S0 对账均通过。候选 S0 SHA-256 `b1deee3bb2a0b7b66d21c9a83a92f86a6dc1cf746673fafc4a469ce6a18dd231`。

候选复位后 `VTOR=0x08000000`，D-Cache 关闭，16/16 组非停机快照的核心故障为零。序号、时标一致的稳定新鲜样本共 8 组，序号 37→130，加速度模长 9.72–9.89 m/s²，RTOS tick 503→2961。**Flash Debug 启动和板载 SPI2 DMA 实际采样 PASS WITH CONDITIONS**。D-Cache 开启沿用对应 SRAM 试次，正式 Flash Release、实物故障恢复和安装标定仍待验证。

原镜像回退两次遇 Horco `expected 4, got 54`。每次独立双读均用于界定实际写入内容。最后保留已匹配前缀，只补写确认擦除的 18,944 B，按范围分别使用独立会话。原 HEX Verify、新会话完整 S0 逐字节比对、复位及 16/16 组运行采样通过。恢复 S0 SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。证据位于 H 盘 `out/mc02-bmi088-dma-flash-20261213/`。

## 2026-12-13 DM-MC02 SPI2 DMA Release 复位时序复验

候选 `1a7270b10a59ae77bf5bebf9d60b71c00d48ee9e` 的 DMA Release HEX `580d72b5ce0030346dd2e3598d8eb9ca0d0e77462503b774eff8979cb004924d` 通过写入、Verify、独立整 S0 对账和 Flash 启动。16 组运行快照均返回 `RMEC_ERROR_HARDWARE` 且有效样本数为 0。SPI2 初始化期望 `CFG1=0x50070007`，读回 `0x00070007`，报错发生在 DMA 开始前。停止在 RCC 释放复位和第一笔 CFG1 写入之间，原候选读回匹配并得到 4 组稳定新鲜样本。

修复源码 `a4fe4db4b588446eabbbc43bd4ce4f341183a290` 在 SPI2 释放复位后先读外设寄存器。`dmmc02-bmi088-dma-release` HEX SHA-256 `d94e629b9ad43f3401c662a00cb8a73c120c967380209f7e582b65563aae6795`，18,416 B，仅触及 S0。Horco FW 2.1.0、CMSIS-DAP HID 单包兼容、SWD 250 kHz，沿用已确认的稳定供电与执行器隔离，P4／UART 无外部对端。写前两次整 S0 对账、HEX Verify 和另一次整 S0 逐字节对账通过。三次无断点复位各采 16 组快照，稳定新鲜样本分别为 9、7、4 组，序号均推进，加速度模长 9.73–9.85 m/s²。`VTOR=0x08000000`、D-Cache 关闭，48 组快照的 CFSR/HFSR 为零。**修复候选 Flash Release 启动和 BMI088 DMA 采样 PASS WITH CONDITIONS**。同修复的 Debug 已构建，历史 Flash Debug 见上一节。实物故障恢复、SPI 波形和安装轴标定仍待测。

原 Robot Release 已恢复。完整 S0 SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`，恢复后 16/16 组运行采样确认任务推进、CAN 静默、输出保持失能、核心故障寄存器为零。写前、写后、对照和恢复原始数据见 H 盘 `out/mc02-bmi088-dma-release-field-20261213-231439/`。

## 2026-12-13 DM-MC02 外置 USART1 RX SRAM 启停补测

使用源码 `fd6e7faf8242d0b06c91399ea47cfbd680f43957` 的外置 UART Debug 对象重链接到 AXI SRAM，BIN SHA-256 `5d45ff63e3da6e122425849fa9cab4b72d99850b91f98c5553584b60e4a07f31`。5/5 组样本确认初始化、启动、状态读取、RX drain、停止和释放成功，RTOS tick 1155→1876。释放后 USART1 时钟和 NVIC IRQ 关闭，PA10 回到模拟模式。无外部输入，接收字节与 GAP 均为零。SRAM 启停 **PASS WITH CONDITIONS**。试次只写 SRAM，复位后完整 S0 与原件一致，原驻板固件恢复运行。Flash 烧录试次结果和 Issue #14 真实对端验收独立登记。证据位于 H 盘 `out/mc02-external-uart-sram-20261213/`。

## 2026-12-13 DM-MC02 修复版 SPI2 DMA Debug 与 RC Robot BMI088 Debug/Release

SPI2 复位修复版 `dmmc02-bmi088-dma-debug` 来自 `a4fe4db4b588446eabbbc43bd4ce4f341183a290`，HEX SHA-256 `2fb2f0b1adf43210f44a16d7317dd1df63aa0e8029254483ccbcd4ab6b562987`。同 Release 的采样流程取得 16 组非停机快照，D-Cache 关闭、核心故障均为零，7 组稳定新鲜数据的序号从 24 推进到 108。候选从 Flash 无断点启动，Debug 启动和采样子项 **PASS WITH CONDITIONS**。证据见 `out/mc02-bmi088-dma-release-field-20261213-231439/fixed-debug/`。

RC `79a0895f991fd313cfe1d4dcd9c9ee5285f0eddf` 的 `dmmc02-robot-release-bmi088` 来自干净源码包构建。HEX SHA-256 `34e0686bc4e0787c879aff4c80dd24d423e4970f11f29f1bc236f142d98e0c1f`，与同优化带符号构建的 HEX 逐字节一致。Flash 采样观察到 7 组稳定有效的 Robot 姿态结果，序号 52→145，样本龄 19–31 ms。12/12 组中 Robot 周期 434→1088，FDCAN1 `MON=1`、`INIT=0`，`arm=0`、`inhibit=1`、四轮目标均为零，核心故障均为零。**板载 BMI088 到 Robot 姿态消费者及静默启动 PASS WITH CONDITIONS**。实物姿态标定、真实对端、输出及故障恢复仍分别待验。证据见 `out/rc-rebuild-79a0895/mc02-robot-bmi088-field/`。

两项均使用 Horco 2.1.0、HID 单包和 250 kHz，现场确认稳定供电、UART/P4 未接外部设备、执行器隔离。两候选均仅写 S0，写前独立双读、HEX Verify 和独立整扇区字节比对通过。两次均按锁定的备份完整恢复驻板 Robot Release，S0 SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`，各取得 16/16 组原镜像正常运行快照。

同一 RC 的 `dmmc02-robot-debug-bmi088` HEX SHA-256 `23cb565d0e29ec68ad51e420c6d4df2cc8d062bd55358b990e3f3015a926e7b9`。S0 写前独立双读、候选 Verify 和完整 S0 对账通过。用同样判据取得 8 组稳定有效姿态，序号 52→147，样本龄 24–43 ms。12/12 组中 Robot 周期 436→1105，CAN 保持静默，输出保持失能，四轮目标及核心故障均为零。Debug 子项亦 **PASS WITH CONDITIONS**。回退和第一笔补写各遇一次 CMSIS-DAP `expected 4, got 54`。两次各用独立双读确认已写前缀，第二次仅补写剩余 14,848 B 已确认擦除的字，未重新擦除。原 HEX Verify、S0 独立逐字节对账、复位及 16/16 原镜像运行均通过。原始证据见 `out/rc-rebuild-79a0895/mc02-robot-bmi088-debug-field/`。

## 2026-12-13 DM-MC02 外置 USART1 RX Flash 启停复验

沿用原试次的 `fd6e7faf8242d0b06c91399ea47cfbd680f43957`、`dmmc02-rtos-debug` 和 HEX SHA-256 `55af708692de229b36051aecec120ab297c6e351e61bffe34e664c78e7fd6f9e`。重新核对 ELF 重导 HEX 与实际写入件、15,400 B 有效载荷、S0 单扇区及写前独立双读。使用 Horco 2.1.0、HID 单包、250 kHz，沿用稳定供电及执行器隔离，UART/P4 外部断开。候选烧录、HEX Verify、独立整 S0 逐字节对账及复位均通过，候选 S0 SHA-256 `b016e260d216aa1f1bfaaba32a7ed3d6a42ef1f973c14155f9332e1b577fc5ad`。

Flash 启动后的 5/5 组快照确认 USART1 RX 初始化、启动、状态、drain、停止及释放均成功。释放后时钟和 IRQ 关闭、PA10 回到模拟模式，RTOS tick 1016→1766，CFSR/HFSR 全零。**Flash 启停 PASS WITH CONDITIONS**，无外部输入，真实数据与失联恢复仍按 Issue #14 验收。原镜像 Verify、完整 S0 独立读回、复位和静默运行 16/16 通过。原始文件见 H 盘 `out/mc02-external-uart-flash-retest-20261213-233045/`。先前掉线试次保留作链路故障记录。

## 2026-12-11 Horco 双板身份只读核验

本轮仅执行 SWD 身份核验，未执行 Flash 读回、写入、Verify 或运行态采样。工具为 Horco CMSIS-DAP FW `2.1.0` 与 xPack OpenOCD `0.12.0+dev-02228-ge5888bda3-dirty`，SWD `250 kHz`。现场枚举的两只设备均为 `VID_EF1A:74E5`，后缀分别为 `8147221232`（COM11）和 `0340448332`（COM5）。

| Horco PnP 后缀 | 串口 | 目标身份 | DPIDR | 核心 | 结论 |
| --- | --- | --- | --- | --- | --- |
| `8147221232` | COM11 | Board C / STM32F407 | `0x2BA01477` | Cortex-M4 r0p1 | IDENTITY CONFIRMED |
| `0340448332` | COM5 | DM-MC02 / STM32H723 | `0x6BA02477` | Cortex-M7 r1p2 | IDENTITY CONFIRMED |

反向 target 组合用于判别错误配置，均按预期失败或读不到对应身份寄存器。原始 OpenOCD 日志和报告在 H 盘 `out/device-identity-20261211/`，修正后的报告 SHA-256 为 `35B240E5B5870F287D40AB0187D61726D17DEF85B6D2A308220016E063C2E5F4`。本轮结论限定为目标身份和调试链路可达，供电、执行器隔离、Flash 内容与功能运行仍需按具体现场试次记录。

## 2026-12-11 Board C 只读扇区预检

Board C 由 Horco PnP 后缀 `8147221232`、COM11 和 DPIDR `0x2BA01477` 确认。使用 xPack OpenOCD `0.12.0+dev-02228-ge5888bda3-dirty`、250 kHz、`read-sector.cfg` 只读读取 Sector 0 和 Sector 1，各执行两次独立进程。Flash 身份为 STM32F407、1024 KiB，保护寄存器符合预期，CFSR/HFSR 为零。四次读取退出码均为 0。

| 扇区 | 起始地址 | 长度 | Read A SHA-256 | Read B SHA-256 | 逐字节 |
| --- | --- | ---: | --- | --- | --- |
| S0 | `0x08000000` | 16,384 | `cff1d96b102cba48a6b2b31412eb8e2817f981d7485fce158f2ecca3f68fc239` | `cff1d96b102cba48a6b2b31412eb8e2817f981d7485fce158f2ecca3f68fc239` | MATCH |
| S1 | `0x08004000` | 16,384 | `e982c7a52921af9e87bc7676e43b4c6cc9869ffe787fa35c8c325390ec2aa4fb` | `e982c7a52921af9e87bc7676e43b4c6cc9869ffe787fa35c8c325390ec2aa4fb` | MATCH |

本次预检针对 RC `8335026138da018ef9d9cd88a3fb6f5accfe99e7` 的 `f407-robot-debug` HEX，SHA-256 `8fe5dace08515f19d1ed465884e8e94737902e7782f2b45d3bd837d70e2dd828`。离线生成的候选整扇区 SHA-256 为 S0 `eaa76a0827f2bd0c9f83d0436b7e22d9fbf871863579038dd85d99b81d284381`、S1 `a51bc48130efe0b5b2a54bdfad5efee28976b63595dd661e925ed784641d36e2`。恢复件沿用本次可信读回，写入、Verify、写后读回和运行态仍 **NOT TESTED**。原始日志、读回和 `images.json` 位于 H 盘 `out/board-c-readonly-20261211/`。

## 2026-12-10 MC02 Topic/Daemon Debug/Release 实板试次

本次源码基线为远端 `develop` `979a11dbfd4776182532ef697893c1106048e01f`。现场工作树分支 `codex/record-can-instance-979a` 的未提交差异仅为文档。软件候选为 `dmmc02-topic-debug` 和 `dmmc02-topic-release`，ARM GNU `13.3.1`。现行远端 `develop` Actions [41/41](https://github.com/StKooofw/RM-EC/actions/runs/48410733832) 与候选源码 SHA 一致。

目标由 Horco PnP 后缀 `0340448332`、COM5 和只读 SWD 识别共同确认。Horco CMSIS-DAP FW `2.1.0`，xPack OpenOCD `0.12.0+dev-02228-ge5888bda3-dirty`，SWD `250 kHz`。只读检查得到 DPIDR `0x6ba02477`、AP IDR `0x84770001`、DBGMCU ID `0x10016483`、Flash `1024 KiB`。上一份现场记录报告 SWD VTref–GND `3.29 V`，执行器已物理断开，测量日期为 2026-12-08。本轮未重新测量电压，故以下试次保留此条件。

| 配置 | ELF SHA-256 | MAP SHA-256 | HEX SHA-256 | ELF 入口 | HEX 内容与写入范围 |
| --- | --- | --- | --- | --- | --- |
| Debug | `ed445214c5a837c298f1029ca6259b388c58c8205c60aa66f1e6030e2452f1ba` | `12d3839316684f44227fb7a5ee85efb399ac166c1995281b9c1270c0cfb268a5` | `2c4c5029253c41e9d3ded189fa041be054c3dcddeef21f792e14ac72a9f68945` | `0x08000629` | 12,804 payload bytes in Sector 0 only, `0x08000000–0x0801FFFF` |
| Release | `3aaf22ced12530e5b2c04618924d056a8e04b53f4460d163e0dc96be9bc3df19` | `1a613b1e4ca79e4f0f88789a7e70ac49ca051e2a1ab9019da17fb9a2cacb5c0f` | `a92d2d52f2c45f5970a9558a26dd1928d66b2897a5ee6256027cabe8836156d3` | `0x080005F9` | 15,456 payload bytes in Sector 0 only, `0x08000000–0x0801FFFF` |

两种 HEX 均由 `firmware_evidence.py inspect dmmc02` 确认为只覆盖 Sector 0。Debug 写前的两次 131,072 字节读取分别为独立 OpenOCD 会话，均与可信归档 `5e141bdeb51c463b441a63bec420aef7aa444d4b4328ea4498e1ef57d166f0ec` 逐字节一致。Debug 整扇区候选 SHA-256 为 `1fb1f741bc04956476edef7f14e7562ea60df5e29c3f77e127bbd08d67c5c26f`，恢复镜像 SHA-256 为 `5e141bdeb51c463b441a63bec420aef7aa444d4b4328ea4498e1ef57d166f0ec`。仅擦除 bank 0 Sector 0，工具写入后 `verify_image` 覆盖 12,804 字节并通过。另一只读会话完整读取 131,072 字节，SHA-256 与候选整扇区预期匹配，无逐字节差异。

Debug 复位运行 1,000 ms 后读取两个消费者的真实结果结构。两路均依序记录首值 `11`、恢复值 `29`、过期结果 `RMEC_TOPIC_STALE`（枚举值 3）、错误数 0、完成标志 1。两路超时采样为 110 ms，恢复采样为 190 ms。FreeRTOS tick 读数为 1,131。

Release 写前另开两次会话读取 Debug 当前 Sector 0，均与 Debug 候选整扇区逐字节一致。Release 整扇区候选 SHA-256 为 `65625e68a2757c3e1afb51cfe025bf9cfdc650011746d82b9af28de29eae481c`，其恢复镜像是已通过实测的 Debug 候选，SHA-256 为 `1fb1f741bc04956476edef7f14e7562ea60df5e29c3f77e127bbd08d67c5c26f`。仅擦除 bank 0 Sector 0，工具写入及 `verify_image` 覆盖 15,456 字节并通过。随后另一只读会话完整读取 131,072 字节，与 Release 预期逐字节一致。

Release 复位运行 1,000 ms 后，两路消费者同样记录 `11` → `STALE` → `29`，错误数 0、完成标志 1，FreeRTOS tick 为 1,148。**Debug 和 Release Topic/Daemon 现场子测试均 PASS WITH CONDITIONS**。条件为电压值沿用两日前的实测记录，未于本次试次重测。

本试次证明 MC02 System Core/RTOS 应用入口启动、Topic 通知、过期判定及恢复路径在所测候选上运行。它没有验证真实 UART/CAN/RS485 对端、电机、BMI088、SPI DMA、I2C、ADC/PWM 或完整 Robot 输入输出。Release 镜像在本次试次后保留运行。日志、读取原始文件、候选与恢复整扇区和构建产物位于 H 盘工作树 `out/team/mc02-topic-develop-979a11db-20261210/`。Issue #18 已关闭，不再构成其他 MC02 候选的长期写入阻塞。

## 2026-12-10 MC02 Robot Debug/Release 启动试次

源码基线为远端 `develop` `979a11dbfd4776182532ef697893c1106048e01f`。DM-MC02 Robot Debug/Release 分别使用 `dmmc02-robot-debug`、`dmmc02-robot-release`，ARM GNU `13.3.1`。Host CTest **183/183**，MSVC `19.44.35223.0`；两种 ARM 构建均完成 System Core、Robot 依赖和 post-link 检查。

| 配置 | ELF SHA-256 | MAP SHA-256 | HEX SHA-256 | ELF 入口 | HEX 有效字节 |
| --- | --- | --- | --- | --- | ---: |
| Debug | `8eb7309def5ddd652793abbc999495f288eb088b8cc3a0dcba38859446e1eb64` | `0aa26bdea5c686d9129ffc703985f61c5910de7728ee74bad569538bb8a88ee1` | `c8824d8b3b9d126594475dd159dec2852b8fa38c8b606bf837509a61039deb2c` | `0x08000639` | 34,509 B |
| Release | `09688045c2ff02b95a734992b3905bab8688ade04e35d29e494d39f987644d89` | `99fa1ee1193af41b956576680190ea77432d3dd432875e1767766f88dc50fdc0` | `2db8d269755e011d4abcaaaaa80ed239cb6a184b86406c1041b336c46b4208ee` | `0x0800060D` | 43,505 B |

两份 HEX 均仅覆盖 bank 0 Sector 0。Debug 写入前的两份独立完整 S0 读取均与当前 Topic/Daemon Release 扇区匹配，SHA-256 为 `65625e68a2757c3e1afb51cfe025bf9cfdc650011746d82b9af28de29eae481c`。Debug 预期完整扇区 SHA-256 为 `8a07d58c49bf87e817f97a772bf9fddad92202888f02e432d540e60bf9de341d`，备份恢复件为上述 Topic/Daemon Release 扇区。写入会话重新读取 H723 ID `0x10016483`、容量 `0x0400` KiB 和保护寄存器后仅擦除 Sector 0。OpenOCD 写入 34,528 字节，`verify_image` 覆盖 34,509 字节并通过。另一会话的 131,072 字节 S0 读回与 Debug 预期逐字节相同。

Debug 复位运行约 1 s 后，Robot 控制任务计数为 383，最大观测执行时间 1 ms、超预算 0、stack high-water `370` words。CAN 状态为 `RMEC_OK`，CAN instance 为 RUNNING、模式 SILENT、无 RX overrun。`rmec_robot_arm=0`、`robot.inhibit=true`、`robot.command.enabled=false`，DBUS 和 referee 链路均为 WAITING，启动状态均为 `RMEC_OK`。在没有外部对端的条件下，未验证通信或机器人行为。

**Debug 启动与静默安全子测试 PASS WITH CONDITIONS**。现场条件沿用 2026-12-08 的 3.29 V VTref–GND 和执行器物理隔离记录，本轮未重新量电压。另观察到 referee RX 累计 58 个 gap，末次原因位为 framing，但相应分类计数读取为 0；未接裁判设备，物理原因未判定，故串口错误分类的实板结果为 **UNKNOWN**。

Release 写入前的两份独立完整 S0 读取均与刚验证的 Debug Robot 扇区匹配，SHA-256 为 `8a07d58c49bf87e817f97a772bf9fddad92202888f02e432d540e60bf9de341d`。Release 完整候选扇区预期 SHA-256 为 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`，恢复件为已验证 Debug Robot 扇区。写入会话再次核对 H723 ID、Flash 容量和保护值，随后仅擦除 bank 0 Sector 0。OpenOCD 在 Flash algorithm 阶段报 `Error connecting DP: cannot read IDR`、`error waiting for target flash write algorithm`，并报告对 Flash 写入失败。该会话未到达 `verify_image`。

写入会话退出后，两次新的 Horco 只读会话均在 CMSIS-DAP `CMD_INFO` 阶段失败，没有取得 S0 内容或完整读回。Windows 主机端重新枚举 Horco USB 设备后再次只读仍失败。**Release Flash 实际内容与核心状态 UNKNOWN，Release 烧录/Verify/运行 NOT TESTED，当前 Release 写入工作包 BLOCKED 于 Horco CMSIS-DAP 通讯失效。** 没有进行第二次擦写或恢复写入。候选 Debug 固件的 full-sector 恢复文件仍被保留，待只读链路可用后先获取目标实际 S0、确认身份及差异，再决定是否执行恢复。

完整日志、预写和写后扇区原始数据、离线候选/恢复件及 ELF/MAP/HEX 已打包为 `mc02-robot-field-979a11db-r1.zip`，SHA-256 `73efd8fb4b936a3d5390d6d8fd5a96beebf2ddcc6735231c71436db40cea18ab`。ZIP 内 35 项有 SHA-256 清单，另有清单本身，解包后逐项重算验证通过。包位于 H 盘工作树 `H:\rm27\worktrees\RM-EC\dmmc02-robot-runtime-field\out\team\`。此工作包的离线源码和双板功能开发继续推进；只有 MC02 当前 Flash 恢复与 Release 实测依赖恢复 Horco 只读链路。Issue #18 保持 CLOSED。

后续 r2 现场补充已恢复只读链路并重新处理 Release 候选。Release HEX `verify_image` 通过，完整 S0 独立读回与预期逐字节一致，SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。现场包 `mc02-robot-field-979a11db-r2.zip` SHA-256 `109dcf030b1da4e608b1528ca5366f6b98b8b720eb8073b53527cf2def6857f5`，55 项清单复核通过。因此前述“Release Flash UNKNOWN”仅描述 r1 快照，已由 r2 Flash 读回结论取代。后续静默启动和运行证据见下方 Horco 调查记录。

早期 r1 记录的 ZIP SHA-256 为 `73efd8fb4b936a3d5390d6d8fd5a96beebf2ddcc6735231c71436db40cea18ab`。H 盘同目录现存 r1 ZIP 的 SHA-256 为 `4dfda750eb79e2180939d096fededa9fc3e3532eecb27977cf5c832b75702477`。现存 r1 ZIP 的 35 条内部清单均已重新核对路径、长度及摘要，清单文件的 SHA-256 为 `24984b658b21584b72ecd455362e42e077ed27f49c3515fd5b79bc148d69a1ce`。

## 2026-12-10 Horco CMSIS-DAP 只读错帧调查

调查基线 `d3247c5b8d3628e93592ad660337ae139936704c`，现有 Robot Release 构建源 `979a11dbfd4776182532ef697893c1106048e01f`，目标为 DM-MC02/H723，Horco `0340448332`，FW 2.1.0。历史 Debug 和 Release 运行采样脚本均在目标未暂停时先执行 `verify_image`。两份日志都记录 `target not halted` 和 Cortex-M CRC 算法失败，随后分别出现 DAP transfer count mismatch 与 CMSIS-DAP 响应 `0xff` 错帧。

在更换 USB 端口后，xPack 250 kHz 的初次会话在 `CMD_INFO` 失败。再次执行相同停核试次完成 10/10，直接 HIDAPI 的 `DAP_Info`、SWD 连接及 10/10 DPIDR 读取也成功。同一端口原线和替换线的 10 轮采样均完成。随后长循环在默认和 `quirk` 单包设置下均复现 `expected 2, got 54`。直接 HIDAPI 在同一探针、替换线和端口上四次独立会话共 320 批 54/2 笔读取通过，直接 HID 仅验证同步 DPIDR 序列，未执行相同 AP/目标地址批次。同请求直接 HIDAPI 重放在无 OpenOCD 进程中复现重复响应。同步进程与 UCX 证据确认旧报告在 Windows ReadFile 边界重复交付，并对应额外 IN URB。UCX 未保存 USB payload，物理发送端仍 UNKNOWN。固定 OpenOCD 0.12.0 同样复现，非 xPack 专属。故障现场已保全，MC02 恢复后非停机采样记录任务推进和零核心故障。Board C 独立 MEM-AP 读取 16,384 B，S0 与归档逐字节一致。

Release 的真实异常帧位于 PSP，指向 UART `check_context`，解引用地址 `0x40480609` 来自被 OpenOCD Verify CRC 程序覆盖的 `.data.referee`。H7 默认工作区与固件 DTCM 重叠，先 `halt` 仍会覆盖。改为 MEM-AP 读取 S0 并在主机逐字节比对，再用关闭工作区的独立入口采样。S0 131,072 B 与候选一致，禁用工作区的验证会话和仓库入口各 10/10，无错帧，验证会话的 DTCM 前 64 字节前后一致。随后在关闭工作区的会话中对现有 Release 执行一次系统复位。10/10 快照 `CFSR/HFSR` 均为零，RTOS tick 从 1136 增至 2073，Robot 已执行周期从 379 增至 691，CAN RUNNING/SILENT，`arm=0`、`inhibit=1`。Release 静默启动与任务推进 **PASS**。Debug 同流程和真实对端验收 **HARDWARE VERIFICATION PENDING**。全程没有 Flash 写入或擦除。 [调试取证](cmsis-dap-command-framing-investigation.md)

**2026-12-10 重连后复测：** 用户重新连接 Horco 后，Windows PnP 父节点确认 MC02 Horco `0340448332` 当前映射 COM5。使用 xPack OpenOCD `0.12.0+dev-02228-ge5888bda3-dirty`、Horco FW 2.1.0、HID、250 kHz、零目标工作区。只读预检 DP `0x6ba02477`、AP `0x84770001`、MCU `0x10016483` 匹配，核心入口为 running，`CFSR/HFSR=0`，tick `19870344→19871350`。仓库无工作区运行态配置随后完成 10/10 halt/采样/resume，10 轮 `CFSR/HFSR=0`，未访问 Flash。采样后无 `poll` 的一次新会话返回 `curstate=unknown`，未取得目标样本且未执行控制操作；带 `poll` 重复预检确认核心仍 running，tick `20114456→20115463`。日志分别为 `post-reconnect-preflight-20261210-201926.log`（SHA-256 `a0cf12bf10373fbd7df449b0a6f902e04ffa30510f21878e2c0078d15af37965`）、`post-reconnect-halt-snapshot-20261210-202012.log`（`b6e8d9e486a69c7061ac0b802b16509775a00a9387d8f3f87b8d9fe43de8b9e8`）、`post-snapshot-runtime-check-20261210-202311.log`（`0a1534b3c319a55f9df7ab38386c6263db11529fd1781ab1d504ecc1e3c7191c`，状态未知，不能用作运行判据）和 `post-snapshot-runtime-check-poll-20261210-202332.log`（`6349f6ccd9aaefcd681c6b805faf398f0689b97168206ff4b442d0b410fbc7b2`）。当前成功重连不消除历史 `expected 2, got 54` 复现，也不证明探针或 Windows USB/HID 故障根因已修复。无 Flash 写入、擦除、Verify 或复位。
证据索引 `post-reconnect-evidence.json` SHA-256 `c1bbeac8cc13403abc2ce9dd15f5d6dfd4faac92777b09adf045053e28266bb1`，见 H 盘 `dmmc02-robot-runtime-field/out/cmsis-dap-investigation-20261210/`。

驻板 Robot Release `979a11dbfd4776182532ef697893c1106048e01f` 后续完成非停机 MEM-AP 采样 **10/10 PASS**。RTOS tick `30419605 → 30424337`，Robot 周期 `10129731 → 10131306`，全部样本 CAN 静默、`arm=0`、命令未使能、`inhibit=true`、`CFSR/HFSR=0`。该试次保留驻板 Flash，和 r2 的 HEX Verify 及整扇区对账分别验收。新版停核快照在第 2 轮复现 `expected 2, got 54`，该试次 **FAIL（1/10）**。Debug 同流程和真实通信对端仍 **NOT TESTED**。 [完整记录](cmsis-dap-command-framing-investigation.md#2026-12-10-重连恢复与新版配置实测)

## 2026-12-10 Board C Topic/Daemon 双任务现场试次

现场包 `TOPIC-DAEMON-FIELD-ba2d995-r2.zip` 固定 `develop` `ba2d99593add0a4d67a05ca207e43360fedd4465`，源码 ZIP SHA-256 `aed47ab8bbd9adf5184bfb12ce0380fca23fb1d8172d4611cfac017e1cac49a0`，现场 ZIP SHA-256 `aa2c640494afe525edfb533128d33e7ae007077563d2a5ad84b88973641c9989`。ZIP 含 162 项文件摘要、163 个成员。H 盘现场包目录为 `H:\rm27\RM-EC\out\team\topic-daemon-field-ba2d995-r2\`。空目录源码复建 Host CTest 183/183、双板标准 ARM 10/10，仓库外双任务 Topic/Daemon 应用 Debug/Release 4/4。530 个源码文件重新解包和 Git 提交绑定均核对通过。

现场 PnP 对照 COM5/Horco `8147221232` 为 Board C，COM11/Horco `0340448332` 枚举于 H723/MC02 路径。Board C 试次采用 Horco FW 2.1.0、250 kHz、F407 MCU ID `0x100f6413`。执行器及外部外设未连接；现场由负责人确认板卡已供电，但未记录数值电压。Debug 与 Release 均保留两份独立完整 Sector 0 写前读回，与可信原始 SHA `cff1d96b102cba48a6b2b31412eb8e2817f981d7485fce158f2ecca3f68fc239` 逐字节相同。两种候选经离线预检后只写 Sector 0。工具写入/Verify 退出码为 0；之后新会话完整 16,384 B 读回分别与候选整扇区预期完全相同。每种配置结束后恢复原始 Sector 0，恢复读回仍与可信原件完全相同。

两种固件均以 16 次 GDB 样本观察到 `ONLINE`/`OFFLINE` 周期、任务 tick 前进，以及 samples/timeouts/recoveries 递增。Debug 结果 **PASS WITH CONDITIONS**，其 GDB 采样期间出现一次 CMSIS-DAP `expected 2, got 54`，OpenOCD 重新检查后继续采样，未观察到重启或 Flash 差异。Release 结果 **PASS WITH CONDITIONS**，首次 GDB 连接因本机服务未启动而超时；板卡随后恢复并读回确认，第二次独立完整试次完成采样与恢复。两项保留条件是本轮没有数值供电记录。原始回执、写前双读、工具 Verify、写后读回、GDB 样本和恢复材料见 r2 包的 `trials/`、`evidence/BOARD-C-FIELD-RESULT.json` 和 `tests/hardware/TRIAL-RECEIPT.csv`。

该现场试次只验证 Board C 上的双任务 Topic/Daemon 参考应用调度、通知、新鲜度超时和恢复。UART、CAN、RS485、传感器、PWM、整车输入输出和执行器行为仍须独立验收。该 Board C 现场包记录生成时，DM-MC02 Debug/Release 试次尚未执行；后续试次结果见上方 MC02 Topic/Daemon 记录。

## 2026-12-10 Board C Classic CAN internal silent-loopback 子测试

现场证据包 `BOARD-C-CAN-INTERNAL-ba2d995-r1.zip` 固定 `develop` `ba2d99593add0a4d67a05ca207e43360fedd4465`，包 SHA-256 `355d21d3fd35e1902208e399603863c32c9bb4d739beb26f7ef44064b810be0a`。候选 `f407-can-bench-debug` 设置 `RMEC_CAN_INSTANCE_VALIDATION=ON`、`RMEC_CAN_BENCH_ACTIVE=OFF`，HEX SHA-256 `a2c0cf090b4c30a3eb6cfd887cfea2e03dc16e153d62d1d71871090c215cb9e8`，覆盖 S0/S1。Host 之外，此项在 Board C F407、Horco `8147221232`（FW 2.1.0，250 kHz）实测。没有连接外部 CAN 对端或执行器，候选启动 SILENT，GDB 只发内部-loopback 命令 2，不调用 normal-active 命令。

**内部功能子测试 PASS。** 命令和恢复状态为 `RMEC_OK`，16 帧逐序列发出并由内部 loopback 接收，TX/RX 错误、unexpected、bad payload、out-of-order 与 Bus-Off 均为零，命令结束后回到 SILENT。写后在两个独立 OpenOCD 会话中完整读回 S0/S1，各自均与候选完整扇区映像逐字节一致。

**完整现场试次 PARTIAL，恢复读回 BLOCKED。** 两个原扇区的写前完整独立读取相符。S0 与已有可信基线相符；S1 无历史归档，两次现场读回一致，第一份作为唯一可用恢复基线，历史来源 UNKNOWN。恢复流程对 S0/S1 执行擦除、写入及工具 `verify_image`，OpenOCD 退出码为 0。恢复后的独立读回随后遇到 Horco CMSIS-DAP 命令和传输计数错误，250 kHz 仅得到 4096 B 的 S0 部分文件；一次 125 kHz 只读诊断也在读取 DP IDR 时失败，ST-LINK 未连接。没有进行更多 Flash 写入。当前不把恢复完整性记录为 PASS，完整原扇区回读仍待完成。原始数据、候选、恢复件、GDB 报告与两次失败日志见现场 ZIP 的 `trials/`。

该内部测试不验证外部 CAN 线路、ACK、对端接收、仲裁或 Bus-Off 故障恢复。Issue #15 双板物理总线验收继续 **HARDWARE VERIFICATION PENDING**。

## 2026-12-08 MC02 Horco 只读 S0 复核

USB 复枚举确认 COM5 的父设备为 Horco `0340448332`。首次用 OpenOCD 0.12.0 载入项目 `read-sector.cfg` 时，`cmsis-dap backend hid` 在配置阶段报错。随后改用 xPack OpenOCD 0.12.0-7 和归档中的 `mc02-s0-r1.cfg`、`mc02-s0-r2.cfg`，各启动一次独立进程。两份配置使用 AP0 `mem_ap` 与 `reset_config none`，以 Horco FW 2.1.0、250 kHz 读取 STM32H723 S0（`0x08000000`，131072 B），并采样 PWR 和运行状态。目标标识 `0x10016483`、Flash 1024 KiB；两次开始和结束均为运行状态，RTOS tick 推进，CFSR/HFSR 为零。两份原始文件 SHA-256 均为 `5e141bdeb51c463b441a63bec420aef7aa444d4b4328ea4498e1ef57d166f0ec`，逐字节一致。各份也分别与 2026-12-06 同一 Horco 读取的归档 S0 逐字节一致。保护快照符合 Issue #18 记录，PWR_CSR1 为 `0x00004000`。

证据包 `RM-EC-issue18-live-read-20261208-r2.zip`，SHA-256 `c37d48133c76655e30ab7f33e7fd285ead44fdfb2c4de6f1ad419b4d9cb270c7`，在 E: 与 D: 有逐字节相同的副本。此较早试次只覆盖当前 S0 只读内容和该时刻的运行观察，当时未记录实测电压与执行器隔离。后续同日 S0/S1 归档已记录 3.29 V（SWD VTref–GND）及执行器物理断开，见下节。该复读复用同一 Horco 与 SWD 线路，不构成独立硬件路径。每次新镜像写入仍按 Issue #18 核验当次目标、线束、保护、涉写完整扇区备份、恢复件和写后 Verify。

通信工装补充离线核验绑定 `0a0f2ebc3367d8406fdcc113e4bde2e073dca64a`。UART 6/6、Classic CAN 4/4、MC02 P4 RS485 4/4 共 14 套 ARM 构建通过，14 份 HEX 均与各自 ELF 重导及原现场归档逐字节一致。对账工具回归分别为 17/17、24/24 和 14/14。双盘证据包 `RM-EC-wire-offline-0a0f2eb.zip` 的 SHA-256 为 `30e84bca2ab927a08882902a2ca6169c135f8cd54c4a817d81839906e3f7c1bf`。现场沿用各原包配对 ELF/HEX 及步骤，真实线路验收仍为 **HARDWARE VERIFICATION PENDING**。 [组合 Actions 37/37](https://github.com/StKooofw/RM-EC/actions/runs/47963609991)

## 2026-12-08 MC02 S0 和 S1 只读归档

同日后续试次由现场报告 SWD VTref 对 GND 实测 3.29 V，执行器已物理断开。Horco 通过四个独立 OpenOCD 进程，各读两份完整 S0 和 S1，每份 131072 B。各扇区两份读回与 2026-12-06 归档逐字节一致。S0 SHA-256 为 `5e141bdeb51c463b441a63bec420aef7aa444d4b4328ea4498e1ef57d166f0ec`，S1 为 `b5a41c3758763bbec72769fab4a2533bf2db0b6312d93d25a695f9e4b9e02260`。

只读归档 **PASS**。`mc02-bmi088-trial-20261208-175514/mc02-readonly-evidence.zip` 的 23 个成员与原始文件逐字节一致，SHA-256 为 `e69eae8b7ae21c1e8ac1dd4696f43c64d108b69a2313dbbddc717198fd21bced`。E、D 双盘各保留一份同内容归档和 `archive-integrity-receipt.json`。本试次烧录及候选运行 **NOT TESTED**。写入审批状态及每次操作要求见 [Issue #18](https://github.com/StKooofw/RM-EC/issues/18)。

该试次记录了 SWD VTref 对 GND 实测 3.29 V，执行器物理断开。该状态完成只读与归档工作包，不代替后续具体候选写入前的目标、保护状态、涉写扇区备份和恢复预期核对，也不将候选烧录或运行升级为 PASS。

## 可用现场包

本轮双板现场包采用系统验证候选 `6b239a8ea339f02dde40daf92cb3f41821845648`。每项现场结果绑定对应包的源码、构建配置和 HEX SHA-256。按包内清单核对所选 ELF、HEX 和实际扇区范围。当前所列试次均为 **HARDWARE VERIFICATION PENDING**。

| 现场任务 | 固定源码与包 | 需要采集的证据 |
| --- | --- | --- |
| 双板 UART、CAN 与 MC02 P4 | `RM-EC-wire-field-6b239a8.zip`，SHA-256 `31472b19139ad15039ec4a84e14df91e4bc60c1521b165584a2634f8f936c5f1`。 [通信包记录](#双板通信组合现场包) | 真实 DBUS、裁判和 921600 RX。CAN 保存 ACK、FIFO 溢出、Bus-Off 及恢复后首帧。P4 保留对端数据、方向、TC 及差分周转的同基准采样。 |
| 双板 Robot 故障恢复 | `RM-EC-robot-recovery-6b239a8.zip`，SHA-256 `3010f3c19e8a4858af7ca2f2b4cc1cfa0a8d0a6310e02c0b37ea7950b25081ba`。 [故障恢复包记录](https://github.com/StKooofw/RM-EC/pull/71) | 隔离台架断开实际执行器，关联输入断流、旧票据、零帧确认和新显式使能。 |
| 双板 Robot＋BMI088 | `RM-EC-robot-imu-field-6b239a8.zip`，SHA-256 `fa35ef7e44117b3d7f707e2de46a478ac6a96d1845a37a9f03acc32a169e1c91`。 [BMI088 包记录](https://github.com/StKooofw/RM-EC/pull/71) | 两次同连接 V3 快照、有效样本时标和序号。姿态精度另记录板边、夹具角度和原始测量。 |
| 双板达妙只收与 Motor Supervision | `aa9999676ee77444315017016161339855e608a8`，`RM-EC-dm-listen-aa99996.zip`，SHA-256 `44b5e4eeec76d5321beac96b706c22ad87f9144b2286df27897195e523062234`。 [PR #70](https://github.com/StKooofw/RM-EC/pull/70) | `5966a0b` 重建的两板 Debug/Release HEX 与归档逐字节一致。沿用原配对 ELF/HEX，按 `FIELD.md` 记录真实对端反馈、超时、FIFO 溢出及恢复。 |
| Board C 单电机定位 | `f0310c19e875b1829dd6d81b9daf8d51d5f9a4f0`，`RM-EC-board-c-position-f0310c1-audit.zip`，SHA-256 `66180ec4fd7504c1eabf6665e347ee15f5e00befad82c3b8210d53efd346f1f3`。 [定位复测记录](https://github.com/StKooofw/RM-EC/pull/71) | 复测 4096 转子计数目标、±256 计数及 100 ms 保持。保存板端原始结果、采样和停止记录。 |

三份双板包的 `FIELD.md` 对应本次候选，证据目录依次为 `wire-field-6b239a8/`、`robot-recovery-field-6b239a8/` 和 `imu-field-6b239a8/`。三份归档均已完成文件摘要及另一块物理磁盘上的副本核验。Board C 单电机定位保留专用试次及其源码 SHA。

### 双板应用框架现场包 · `2d360dd`

正式集成基线 `2d360dd19fd98d371acb6bc2faec68b0dc9eb592` 的 `RM-EC-starter-field-2d360dd.zip` 含 64 项，SHA-256 `7f01016bf0814928f22e7de10d9fff39d30de9d06a0369c51c80ed2908702ffa`。包内 `START-HERE.md` 和 `RECEIPT.md` 分别给出团队独立复建、外置应用开发及板端试次流程。两板的 starter 和仓库外 Topic/Daemon 应用共八套 Debug/Release 镜像，均覆盖 S0，分别提供配对 ELF/MAP/HEX、应用源码哈希、Flash 范围及 System Core 检查。与配对 ELF 的独立重导均逐字节匹配。

采样补充包 `RM-EC-external-application-sampling-2d360dd.zip` SHA-256 `5dfd148369f0cba8be4d5a9090e1bffe7fe99ad931d76ceec78e1ee167389b16`。四份外置应用 ELF 的 GDB 采样已用合成状态复核。两个归档位于外置证据目录 `develop-release-2d360dd/`，D、E 两盘副本逐字节一致。实际调度、超时、恢复及换手 **HARDWARE VERIFICATION PENDING**。MC02 写入按 Issue #18 当次准入。

### 双板 Topic/Daemon 外置应用现场包 · `4ed1fa9`

以 `TOPIC-DAEMON-FIELD-r2.zip` 为当前正式现场包，固定应用源码基线 `4ed1fa9ac9894456896ee5e0d8f532c8be68a81d`，67 个归档成员，其中 66 个文件列于 `SHA256SUMS-r2.csv`，包 SHA-256 为 `aad0b3a42d885fbe9454e647d06ea342a13da33e58036fd7d3c6bb832836a48e`。包内记录当前 `develop` 集成 SHA `84ee578a274d1f001ebbeb6056d0789b1b9fd8e6`，并纠正 MC02 当前试次门禁状态。H 盘目录 `out/team/topic-daemon-field-4ed1fa9/` 保留初始包及 r2 修正版。r2 含四份板端候选、匹配 ELF/MAP、System Core 检查、两种探针目标配置、只读/候选写入/恢复配置、离线完整扇区预检器、可信 S0 基线及独立试次回执。索引中所有 66 个文件均通过 SHA-256 回读校验。

候选 SHA 与当前前序现场包 `2d360dd` 的双任务外置应用 HEX 逐字节一致。源码 529 项固定包 Host 183/183、双板 ARM 10/10；外置 Topic/Daemon 四套 Debug/Release 独立构建 4/4、无编译警告。两个应用任务的实板运行、超时/恢复计数和最终回退仍 **NOT TESTED**。Issue #18 当前继续 OPEN，MC02 Debug/Release 试次回执初始为 **BLOCKED**，须按本次操作重新完成门禁；Board C 两项为 **NOT TESTED**，不受该门禁限制。

### 双板 Topic/Daemon 外置应用现场包 r3 · `003c171`

`TOPIC-DAEMON-FIELD-r3.zip` 固定最终 `develop` 源码 `003c171cd9e218909fbf3ea99f421bb6456ebebc`，ZIP SHA-256 `8bced2f1b55b9e9e833c3a45c4e5847a2611f5c0c5606b48f647ea6908cde0fb`。r3 独立复建源码包 SHA-256 `62d1c8f1910169e94c39685f5368ab31cf96534316972b3ade915baf1c970ebd`，提交绑定 530 项校验通过。Host CTest 183/183，标准双板 ARM 10/10，外置应用双板 Debug/Release 4/4，编译 warning 0。文件 SHA 索引在包内 `SHA256SUMS-r3.csv`，四份候选 HEX 与配对 ELF/postlink SHA 一致，且与已审双任务候选逐字节一致。r3 归档、sidecar 和目录位于 H 盘 `out/team/topic-daemon-field-003c171-r3/`。

现场用 r3 的 `FIELD.md` 和独立试次回执。Board C Debug/Release 为 **NOT TESTED**，可独立执行。DM-MC02 Debug/Release 当前准入为 **BLOCKED**，在对应试次满足 Issue #18 后才可写入。该现场包不验外部通信。

### 双板 Topic/Daemon 外置应用现场包 r5 · `4ca7d1b`

`TOPIC-DAEMON-FIELD-r5.zip` 绑定 `develop` 固定源码 `4ca7d1b544d7295d0deff9aa1fc443d64d767b52`。源码包 SHA-256 `b4608a49dd0ba57602e4d5725fdd666acaac8f96e107e4aacafc5e2313fc150d`，Host CTest 183/183、双板标准 ARM 10/10，外置应用四套 Debug/Release 4/4，零 warning。r5 ZIP SHA-256 `3b98036d299517e16d5ecaec7d297f7be03eb55026965b7aa9bcff9ffca9106f`，51 项 SHA 清单与 52 个 ZIP 成员逐项一致。r5 修正了现场说明中的归档解包路径，保留同一提交和四份候选固件。

现场包位于 `H:\rm27\RM-EC\out\team\topic-daemon-field-4ca7d1b-r5\`。Board C Debug/Release 仍 **NOT TESTED**，可以在无外设、执行器隔离条件下执行。DM-MC02 Debug/Release 写入当前 **BLOCKED**，现场须重新完成 Issue #18 当次准入。该包不验 UART/CAN/RS485 线侧通信。

### 双板 Topic 与 INFRA 诊断现场包 · `01a1978`

`RM-EC-topic-infra-field-01a1978-r2.zip` 固定 `develop` `01a1978367ce81c7ccb0a09f992f5c2c37302441`。包内 82 项，SHA-256 `efca63f01ba7e7ddb37cf8299fe2ed2d4e480ef4e604590b46e145ca4209d3be`。两板 Topic 与 INFRA 各有 Debug/Release 镜像，共八套 ARM 构建，HEX 均与配对 ELF 重导一致。包内含 `firmware.csv`、实际 Flash 范围、符号地址、预链接与链接后检查及构建日志。在 D、E 两盘的 `topic-infra-01a1978/` 留存逐字节一致副本。 [同 SHA Actions 41/41](https://github.com/StKooofw/RM-EC/actions/runs/48147770679)

`TOPIC.md` 的试次仅需板卡与 Horco，核对两路通知、过期及恢复和 RAM 日志。四份 Topic ELF 的合成采样均通过，Release 脚本按核对过的符号布局读取。`INFRA.md` 的试次另需 UART 接收链路，核对故障汇总、丢弃与恢复顺序。两项当前均为 **HARDWARE VERIFICATION PENDING**；既有 Board C Topic PASS 限原镜像。DM-MC02 候选写入按 Issue #18 逐次准入。

### 现场包补充件

| 用途 | 固定来源、归档及 SHA-256 | 使用范围 |
| --- | --- | --- |
| 双板底盘台架 DBUS 邮箱 | `ca1d634f59e48dc5a4e92b8786e055a1554734eb`，`RM-EC-chassis-core-field-ca1d634.zip`，`7091425759ace0f9ba2c2313cbeb600cd6fe7076362be61266ea64b1280be2be` | 两板默认静默 Debug/Release 已通过 System Core 隔离门禁。使用配对 Debug ELF 与合成邮箱向量，核对有效帧、非法鼠标标志拒绝和零发送。真实 DBUS 按 #14 采证。Board C 涉及 S0/S1，DM-MC02 涉及 S0，写入按 #18 准入。历史 `8682163` 台架镜像按原包追溯。 [PR #102](https://github.com/StKooofw/RM-EC/pull/102) |
| 双板主动底盘隔离台架 | `3c669d11b184b92ddfc2bda786dee68e10855c1a`，`RM-EC-active-chassis-field-3c669d1-r2.zip`，`c4e38d802560718f9451df34b7f402479e0854ecfb65d1e1cb388a0fa68f5e0d` | 两板主动 Debug/Release。仅在执行器物理断开的隔离 CAN 台架使用合成反馈和邮箱输入，记录超时、零帧送达、ACK 与显式重新使能。Board C 涉及 S0/S1，DM-MC02 涉及 S0 且受 #18 写入门禁约束。Release 用配对调试 ELF，在 `armed` 读取前注入邮箱和显式使能。两板重导 HEX 与原归档逐字节一致。无控制器终态证据的单笔取消标为 UNKNOWN。实板待验。 [PR #102](https://github.com/StKooofw/RM-EC/pull/102) |
| 双板轮式装配启动采证 | `d7256e3b8909fe7000ac049cc70de04504aef90c`，`RM-EC-wheeled-startup-d7256e3-r2.zip`，SHA-256 `044881e56b5c56499bb5b72105115457faa6af5a14fe8badfbd069346e1dcece` | 双板 Debug/Release 与 MC02 921600 Debug/Release 共六套镜像，另有三份 Release 配对调试 ELF。Board C 涉及 S0/S1/S2，MC02 涉及 S0。按 `FIELD.md` 采集两个时基、Robot 周期、CAN 与 UART 启动状态和回退记录。双盘归档及 GDB 合成状态回归 24/24 已独立复核。双板启动待现场验证，MC02 写入按 #18 准入。 [PR #110](https://github.com/StKooofw/RM-EC/pull/110) |
| Board C 轮式装配写前预检 | `d7256e3b8909fe7000ac049cc70de04504aef90c`，`RM-EC-board-c-wheeled-preflight-d7256e3.zip`，SHA-256 `3da702c0e412484c72587173c139229fb6a7ca3c066ddcf64e7dfbb5b2eb8281` | 2026-12-08 经同一 Horco 完成 S0–S2 各两次只读采集，全部与 2026-12-04 恢复后归档逐字节一致。Debug 与 Release 的六份写后整扇区预期及完整回退内容均通过独立复核。实际试次按启动现场包 r2 核对当次供电、隔离和写前双读。候选写入、启动和恢复待现场验证。 [PR #110](https://github.com/StKooofw/RM-EC/pull/110) |
| 双板 Robot/BMI088 当前候选 | `03a013c5b2b916e949431db7d0ee778adca7945a`，`RM-EC-robot-imu-field-03a013c.zip`，SHA-256 `3beb2614013e5b6cfd36db2846e36d1b259319721298212f8ccbdcb2bcac9256` | 含 #109 认领前预检与 #108 完整清单配对。四份候选和两份 Release 调试配对已核对。使用完整 `candidate-sha256.csv` 运行 V3 对账。Board C 涉及 S0/S1/S2，MC02 涉及 S0，写入按 #18 准入。实板待验。 [PR #109](https://github.com/StKooofw/RM-EC/pull/109) |
| 双板 Robot/BMI088 恢复期限 | `f0ea2802f9af40d213bcde2b69a17d26ad66709d`，`RM-EC-robot-imu-field-f0ea280-r2.zip`，SHA-256 `30f41e22c6da29027fc99f6c78e050439df4f97e6694d5cbda0de061311b85fd` | 两板四份候选和两份 Release 配对符号。使用各配置的独立清单按 V3 采证运行和倾角。有可靠传输故障工装及连续时序证据时另验 100 ms 边界与确认释放。Board C 涉及 S0/S1/S2，MC02 涉及 S0，按 #18 准入。实板待验。 [PR #107](https://github.com/StKooofw/RM-EC/pull/107) |
| 双组 Robot CAN 恢复对账 | `RM-EC-robot-can-recovery-audit-8ae3d26.zip`，SHA-256 `b644dbd971f2b74b346ed2c5dad27cae9ecefb087b92994fa5d9e7ab524fedb9` | 与 `a4cd471` 隔离主动双组现场包配用。按包内 `robot-can-line-audit.md` 留存完整命令尝试、实测 ACK 槽和同步时标。单笔取消无控制器终态时仍为 UNKNOWN。实板待验。 [PR #106](https://github.com/StKooofw/RM-EC/pull/106) |
| 双板 Robot 主动双组隔离运行时 | `a4cd471a4518ec88551e6a55f8dc2938634815df`，`RM-EC-robot-fixture-isolated-a4cd471.zip`，SHA-256 `0d02cf6733f43d30da71094f893517bee52b0889bcc393d95509a5365541729f` | 两板主动 Debug/Release 与配对 Release 调试 ELF 均使用隔离运行时。两板主动镜像使用本补充件，静默对照沿用 `437489a` 的独立包和摘要。Board C 涉及 S0/S1/S2，DM-MC02 涉及 S0 且按 #18 准入。要求断开实际执行器。实板待验。 [PR #105](https://github.com/StKooofw/RM-EC/pull/105) |
| 双板 Robot 超预算后输入恢复 | `f3e43e8fc3e17b3123a62936a2e5a01c2fa4e2d4`，`RM-EC-robot-deadline-inputs-f3e43e8-r3.zip`，SHA-256 `f7bd062dee0ef2d2157aa6ef170456c35bf6b35e1b1a629ff8ba0dbd9261221c` | 双板隔离主动 Debug/Release 及两份 Release 采证配对。Board C 涉及 S0/S1/S2，MC02 涉及 S0。按 `FIELD.md` 采集旧输入失效、双组零帧票据终态与实际 ACK、新输入和显式使能。连续运行试次用于超预算阶段归因。双盘清单与六套合成回放已独立复核，双板实测待验。 [PR #111](https://github.com/StKooofw/RM-EC/pull/111) |
| 双板 Robot 周期尾段超预算 | `437489a2102061c3c9c1ce70aa919d615799f0ea`，`RM-EC-robot-deadline-field-437489a.zip`，SHA-256 `177d2dc2e198b784e78dcbbad81758c3307388d9e0c64cd0932b0e512763c0b2` | 两板默认静默与双组主动台架 Debug/Release，主动 Release 配同载荷调试 ELF。主动配置登记为 `legacy` 运行时，仅在执行器物理断开的 CAN 台架使用。Board C 涉及 S0/S1/S2，MC02 涉及 S0 且按 #18 准入。现场核对 2 ms 周期预算、撤权、零帧确认和重新使能。缺少同一时基时将尾段归因标为 UNKNOWN。 [PR #104](https://github.com/StKooofw/RM-EC/pull/104) |
| 双板 INFRA UART 故障汇总 | `b761ef26c4f55ab6f6da81011e2aee21f8d67fb3`，`RM-EC-infra-uart-field-b761ef2.zip`，SHA-256 `14dbf941c54ba7949962d838b5f116ed1af6d1f8c19fe20bb37a39e73a57647c` | 两板 Debug/Release 各取一次原始 115200 8N1 日志，核对最终次数、末次时标及恢复行顺序。Board C Debug 涉及 S0/S1，Release 涉及 S0。DM-MC02 两份均涉及 S0，写入依 #18 准入。实板待验。 [PR #103](https://github.com/StKooofw/RM-EC/pull/103) |
| 双板 UART Release | `58686e4766f2ab082f44fc775cca7e59bfa019a3`，`RM-EC-uart-release-58686e4.zip`，`44af6e01ea9217a144d73e46667efa2944b7cb2438389b469a0b7d15934c3a2f` | 两板裁判 115200 与 MC02 921600。配对 ELF 可读取采证结构。原 `6b239a8` Debug HEX 已复建且逐字节一致。 [PR #85](https://github.com/StKooofw/RM-EC/pull/85) |
| UART GDB 快照导出 | `0fb60292d209afae17dcca75346b3ed8bef217bd`，`RM-EC-uart-snapshot-0fb6029.zip`，`138d1a612371e478043f3ff564a3c493148c2b0fafacb28a68ca17cb107dc1f0` | 保留上列配对 Release ELF/HEX，用补充件导出 DBUS 和裁判的对账 JSON，保留队列峰值、分原因 GAP 计数、暂停起止和重启统计。按包内 README 采窗口边界并留存 GDB 会话和原始线路数据。 [PR #85](https://github.com/StKooofw/RM-EC/pull/85) |
| CAN 命令 3 对账 | `ebb0b09689cae294b375f004c322bcd1f2a32479`，`RM-EC-can-ack-audit-ebb0b09.zip`，`4f7ac31e019dd8af5cfc7040f4bc5dfd47dea0d3cc52257f46475a3ceae1654f` | 使用 `6b239a8` CAN 镜像，按补充件核对对端时间是否对应获显性 ACK 的发送。保留原始采集及解码的对应证据。 [PR #87](https://github.com/StKooofw/RM-EC/pull/87) |
| MC02 P4 转储对账 | `0ad70494f3bc6b55548180b41fec6eed3fd6228e`，`RM-EC-p4-audit-0ad7049.zip`，`f8016e6b80f396757fa273b1f97938eda8fa4c659979b55f3c3d246e0dc52500` | 使用 `6b239a8` P4 镜像，按补充件核对板端拼接文件的未索引字节。物理方向和周转仍须线侧采证。 [PR #93](https://github.com/StKooofw/RM-EC/pull/93) |

以上试次均为 **HARDWARE VERIFICATION PENDING**。每次按实际使用的固件包与补充件记录对应摘要。Board C UART Release 已按 `feb59f800d5ea6dc19e21215cd0b4dbfd9773621e0fd18ec714ddf9a68a47169` 准备 S0/S1 写后预期及恢复件，S2 保留完整副本。现场按双板流程确认供电、隔离和当次读回，再开始测试。

DM-MC02 破坏性 Flash 操作继续执行 Issue #18 的 Horco 准入。最近一次试次的实测电压、测点及执行器隔离见[只读归档](#2026-12-08-mc02-s0-和-s1-只读归档)。现有镜像可继续非破坏性验证。 [Issue #18](https://github.com/StKooofw/RM-EC/issues/18)

## 现场测试包与批次执行

本页后续细化各工作包的技术步骤。现场执行前，总控须在对应批次记录中填写当前已核实的源码完整 SHA、实际构建选项、ELF/HEX 文件及 SHA-256、HEX 装载扇区、目标板修订和探针映射。未填齐这些字段的批次只能用于准备，不能作为可烧录现场包。下文日期较早的源码 SHA 和固件哈希是对应历史批次的记录，不能直接用于当前 `develop`。

| 批次 | 测试顺序 | 共用条件 | 当前准入 |
| --- | --- | --- | --- |
| Board C 通信批次 | 先按[UART Issue #14 验收矩阵](uart-bench-validation.md#issue-14-验收矩阵)完成输入、吞吐和故障恢复并保存日志；按双板流程回退镜像并核对恢复后，再按[CAN Issue #15 台架流程](../architecture/ra04-can-bench-validation.md)下载 CAN 候选，执行静默 RX/过滤、隔离 ACK/TX 和恢复用例 | Board C、映射已确认的 Horco、核实供电与执行器隔离；UART 信号源和协议对端；CAN 活动对端、终端和可记录 ACK 槽的监听器。按对应子节准备逻辑分析仪或示波器 | **HARDWARE VERIFICATION PENDING**。当前现场只有两块板与两只 Horco，缺少 UART 对端、CAN 对端/监听器及已记录的隔离与供电状态 |
| DM-MC02 通信批次 | 现有镜像可做非破坏性运行、状态和外设观察。新候选按 Issue #18 逐次满足 Flash 写入条件后，先按 UART 矩阵测试真实输入和 921600 RX，再按 [CAN Issue #15 台架流程](../architecture/ra04-can-bench-validation.md)测试静默 RX/过滤、物理 ACK、RX 溢出及 Bus-Off/恢复，最后按 RS485 P4 指南测试 RX-only、DE/RE/TC 周转、对端应答和恢复。CAN 需要活动对端、独立 ACK 槽监听/抓帧设备、正确终端与隔离总线；各工作包按对应工装命令和判据采原始数据。每次更换候选前按双板流程回退并核对镜像 | UART/DBUS 与裁判输入源；CAN 活动对端、端接和 ACK 槽监听器；RS485 对端、差分及 GPIO 同步采样设备；现场核对的线序和供电 | 新候选烧录按具体试次门禁审查，不能由只读归档单独放行。当前只读归档 **PASS**；当前候选烧录/运行 **NOT TESTED**。现有镜像非破坏性验证可继续 |
| MC02 Flash 安全准入 | 核对 Horco 序列号、链路、MCU 身份、保护状态、线束、供电及隔离，复核备份和恢复件 | 同一 Horco 的两次独立进程整扇区采集、可信恢复载荷、实测电压与测点、执行器隔离记录 | 只读归档工作包 **PASS**。当前候选烧录及运行 **NOT TESTED**；每次写入按 Issue #18 核验候选、涉写扇区、恢复件及 Verify。ST-LINK 仅作备用或专项诊断，使用时记录原因 |

### 首轮集中回执

`RM-EC-concentrated-field-intake-5836891.zip` 将本页的现场包和试次回执汇在同一入口，SHA-256 `f345ca4915c0b627e4767f5a67e9de0444ff07386dfa34bc695c8862728e0275`。`TRIALS.csv` 预填八个配置的源码、镜像与配对 ELF 摘要及涉写扇区，每次试验另复制 `RECEIPT.md` 并保存原始采样。Board C 先完成 UART，再在相同隔离总线上依次安排 CAN 和主动双组 Robot；MC02 五项候选在 #18 写入准入后排队。`MC02-POWER.md` 可先记录实测电压、测点和执行器隔离。归档中的固件与工具继续使用各自原始 SHA，当前线侧验收为 **HARDWARE VERIFICATION PENDING**。

### 现场记录表

每个试次复制一份并填写，不得只保留汇总结论。

```text
Issue / 场景：
源码完整 SHA：
构建 preset 与选项：
ELF 文件 / SHA-256：
HEX 文件 / SHA-256：
HEX 地址范围与涉写扇区：
板卡型号 / PCB 修订 / MCU 身份：
探针型号、固件、序列号、USB 接口及目标接线：
目标供电实测点 / 电压 / 共地：
执行器隔离方式：
对端、线缆、终端 / 偏置及仪器型号：
仪器通道、采样率、带宽、触发、时间基准：
试次编号 / 起止时间 / 输入参数：
预期结果 / 量化通过判据：
现场观察 / 实际计数 / 错误与恢复结果：
原始日志、波形、抓包文件及 SHA-256：
停止条件 / 回退动作 / 恢复结果：
结论：PASS / FAIL / UNKNOWN / NOT TESTED / BLOCKED
```

Codex 负责准备并复核以上测试步骤与候选文件。用户按包执行现场接线、烧录和仪器采集后，将原始文件及记录交回。Codex 负责整理证据和异常分析。硬件结论须由独立审查者复核。软件验证通过但未有现场证据的项目标记 **HARDWARE VERIFICATION PENDING**，不得记录为实板 PASS。

## Issue #15 单帧物理 ACK 对账工具

`codex/can-active-tx-audit` 从 `develop` `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71` 增加 active TX 线侧证据核验。command 3 的序号默认维持 0，台架可在每次命令前写入独一序号，生成可将该次 `tx_last_ticket`、CAN 线侧帧、ACK 槽和唯一对端接收关联的证据。离线 Host 与双板编译结果记录在对应 Issue/PR 交付中。

CAN 现场仍 **HARDWARE VERIFICATION PENDING**。需使用隔离且无执行器的总线，一次只启用指定 ACK 对端。原始分析仪采样须能复核每次 TX 尝试和其 ACK 槽。另保存对端实际 RX 原始记录与板端同一试次的稳定双快照。应用层消费不从链路 ACK 推断。独立有线探针安全门禁只约束 MC02 Flash，新候选写入按 #18 继续 **BLOCKED**。

## 2026-12-04 双板运行与 Flash 复核

| 板卡与配置 | 当次结论 | 待验范围 |
| --- | --- | --- |
| Board C，Robot 静默 Release，源码 `303b77cd0dc39e06d48248d49c7dcbfedb43d6ec`，HEX SHA-256 `e7f1289578eefc958a2dec71e11ad73e39ec87141b726c4b5af8e3d8657eb02c` | **PASS**。Horco / COM11、250 kHz 识别 STM32F407。S0–S2 两次写前整扇区读取与历史恢复件逐字节一致。候选写入和 Verify 完成，三扇区共 49,152 字节写后读回与完整预期一致。System Core 为 RUNNING，HAL/RTOS 时基各推进 3,196 ms，Robot 周期计数 `31952 → 33018`，七次采样均为 `arm=0`、CAN monitor-only 且硬件 `SILM=1`、CFSR/HFSR 为零。已恢复原 CAN 台架镜像，S0–S2 逐字节匹配写前归档，复位后双时基推进。 | 真实 DBUS/裁判输入、CAN 对端及 ACK、恢复与重使能仍 **HARDWARE VERIFICATION PENDING**。RGB 实际波形安排到集中验收。 |
| Board C，Robot 静默 Debug，同源码，HEX SHA-256 `0305ac606e075aab2a5154d12ddf1ee07d433f8a27f9311bdb4de79ad79ee9ef` | **PASS**。该 Debug 构建关闭 active 和 fixture 选项，ELF 重导出与 HEX 逐字节一致。重新写前双读，限定 S0–S2 写入并 Verify，三扇区完整读回匹配候选。HAL/RTOS 各推进 3,195 ms，Robot 周期计数 `72 → 1137`，七次采样均为 `arm=0`、CAN monitor-only 且硬件 `SILM=1`、CFSR/HFSR 为零。原镜像三扇区逐字节恢复，复位后双时基推进。 | 验收范围为静默启动、运行、读回和回退。真实线侧与故障恢复继续集中验收。 |
| DM-MC02，历史普通 RTOS Debug，HEX SHA-256 `ea32d49c292a9c9d0418bf8e4aa71cc3ee9095e524463019acea25d6e63f8b73` | **PASS**，限历史镜像识别和非破坏性运行观察。Horco / COM5、250 kHz 识别 STM32H723，S0/S1 各两轮完整读取，逐字节一致。S0 与历史有线恢复原件一致。12 次采样中 HAL/RTOS 各推进 6,128 ms，System Core 持续为 RUNNING，Bootstrap 和 Idle 计数推进，CFSR/HFSR 为零。 | 历史镜像只有普通 RTOS 和外设弱向量，SPI2 时钟门保持关闭。当前 UART、CAN、P4 RS485、BMI088、SPI2 DMA、I2C 候选 **HARDWARE VERIFICATION PENDING**。当前有线独立路径 **NOT TESTED**，涉及 Flash 的破坏性操作 **BLOCKED**。 |

实测 VTref 数值未采集。Board C 使用现场已确认的供电、隔离和接线。日志、回退镜像、完整扇区及哈希索引保存在受控外置批次 `dual-board-readonly-issue18-20261204-121033`。`evidence-manifest.csv` 的 SHA-256 为 `58d33f807c73de20ae185197efcfd740883b992ddc3d2553b9d60551438f1244`。 [执行日志](../architecture/execution-log.md#2026-12-04-双板运行与-flash-复核)

## 2026-12-03 双板现场窗口

| 板卡 | 已取得的证据 | 当前限制 |
| --- | --- | --- |
| Board C | 现场确认 COM11 Horco 接已供电的 Board C，外设断开。250 kHz SWD 核对 MCU `0x100f6413`、1024 KiB 与 OPTCR。写前 S0/S1/S2 各两次完整读取，逐字节匹配可信备份。`develop` `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71` 的 `f407-robot-release` 已写入 S0/S1，两轮写后完整读回匹配候选和擦除尾部，S2 匹配原备份。随后仅复位启动，静默 Release 启动 **PASS**，RTOS、HAL 和 Robot 任务计数推进，`arm=0`，CAN 和两路 UART 初始化状态为 OK。 | 原烧录会话有 Horco 传输计数、轮询及 Cortex CRC 算法错误。独立复核确认字节比较通过。后续擦写与恢复先核实独立调试路径。Debug、真实输入、线路和执行器行为 **NOT TESTED**。 |
| DM-MC02 | COM5 Horco 250 kHz 核对 MCU `0x10016483`、1024 KiB 与保护快照。当前完整 S0 匹配历史普通 RTOS Debug，HAL/RTOS tick 分别推进 262 ms，采样时故障寄存器为零。 | 本次读取属于既有 Horco 链路。#18 独立只读准入和写入仍 **BLOCKED**。新 Robot、BMI088/DMA、UART、CAN、P4 RS485 及其他候选保持 **NOT TESTED**。 |

两板的实时供电数值和外设对端均未取得。原始读回、日志、匹配的 ELF/MAP/HEX、全扇区恢复件及哈希单在受控外置证据。详见[执行日志](../architecture/execution-log.md#2026-12-03-双板现场窗口)。

| Issue / 工作流 | 当前状态与前置条件 | 执行步骤与判定 |
| --- | --- | --- |
| [#14 UART](https://github.com/StKooofw/RM-EC/issues/14) | **HARDWARE VERIFICATION PENDING**。Board C Horco 身份和只读已核验。真实 DBUS、裁判对端和采样链路尚未接入。MC02 可用现有镜像做非破坏性验证；写新 UART 候选时按 #18 逐次核验具体镜像与扇区条件。 | 锁定下文登记的 UART RX 专用候选。Board C 新路径 Sector 0/1 各两份全量读回及当前候选预期见下文。每次写入前按双板流程核对备份、恢复和目标状态。记录真实输入、持续 RX、溢出、错误及恢复，另按工装判据核对 V1 与 MC02 921600。 |
| [#15 CAN](https://github.com/StKooofw/RM-EC/issues/15) | **NOT TESTED**。两板需隔离总线、端接、真实活动对端和抓帧设备。锁定下文登记的 CAN 实例候选。 | 对端核验帧和 ACK。分别记录发送终态、定序接收、接受和拒绝的过滤帧、FIFO 溢出以及硬件报告的 Bus-Off。恢复后重新验证新帧和 ACK。 |
| [#16 RS485](https://github.com/StKooofw/RM-EC/issues/16) | **NOT TESTED**。MC02 P4 新候选受 #18 约束。确认真实对端、终端、差分采样和 P4 模式。使用下文登记的异步 P4 候选，基线已含 #35 的 V1/异步所有权收敛。 | 先同步采集 DE/RE 与 A/B，测外部末位、线路释放和半双工周转。精确 USART2 内部 TC 到 A/B 释放的延迟需经同步校验的观测链路，保持待验，见 [RS485 工装判据](rs485-p4-bench-validation.md)。用真实对端验证应答、部分发送、中止和超时，恢复后对账一条独立的新应答。 |
| [#18 MC02 Flash 安全准入](https://github.com/StKooofw/RM-EC/issues/18) | Horco 单工具路径。S0/S1 只读归档 **PASS**，最近一次试次已记录 3.29 V 和执行器隔离。当前候选烧录/运行 **NOT TESTED**。 | 每次写前复核 MCU、保护状态、线束及全部涉写扇区，另起两次 Horco 进程采集整扇区，核对哈希、字节和恢复预期。写后保存 Verify 与新会话整扇区读回，匹配后复位并核实运行。按 Issue #18 执行异常中止和回退。 |
| MC02 SPI2 DMA / BMI088 | **NOT TESTED**，当前新镜像受 #18 约束。锁定 DMA 候选、缓存配置及轮询对照。 | 对比同一传感器轮询与 DMA 的有效样本、超时、缓冲区内容和恢复后样本。负载窗口应记录缓存配置、可复现数据来源及错误计数。 |

双板 Topic 工装见 [PR #21](https://github.com/StKooofw/RM-EC/pull/21)。独立 RTOS 镜像中核对双订阅者的合并通知、过期和新消息恢复，保存两路调试结果和导出的 timeout、recover 日志。双板 **NOT TESTED**，MC02 受 #18 门禁。

## 轮式 Robot 与 BMI088 组合观测

Board C [停核观测](#board-c-同会话停核观测)已完成，MC02 当前候选停核观测待测。使用同一组合版本的 ELF、HEX 和哈希清单。启用 `RMEC_BMI088_EXAMPLE=ON` 的 Release 现场候选编译时保留优化和 NDEBUG，另加 `-g` 供 GDB 读取成员类型。若从既有 Release 补建带类型的 ELF，必须逐字节比对 HEX，再将新的 ELF 哈希与原装载载荷登记为同一候选。GDB 使用该 ELF 加载符号。两板按[双板验收流程](dual-board-validation.md)保全所有涉写扇区。

在确认板卡、供电、探针、接线、执行器隔离、当前镜像和写前恢复预期后，按双板规程准备。用 GDB 连接获准的现场候选。在任务完成至少一次周期后暂停目标，把以下命令输出保存在同一 UTF-8 原始日志。启用 GDB 输出日志时保留完整内容。

使用支持 Python 的 `arm-none-eabi-gdb-py3.exe` 并保持 all-stop 模式。保留本次会话开始和结束的完整日志。示例为 Board C，DM-MC02 使用 `dmmc02` 和对应 HEX。

```gdb
set trust-readonly-sections off
source tools/debug/robot-diagnostics.gdb
source tools/debug/robot-imu-capture.py
rmec-imu-snapshot 1 board_c "path/to/candidate.hex"
```

恢复运行至少 10 s。再次暂停，在同一日志执行 `rmec-imu-snapshot 2 board_c "path/to/candidate.hex"`。如果提示 `RMEC_IMU_SKIP`，恢复目标并重新暂停，直到取得所需编号的一行。每个编号只保留一次成功采集。两次记录使用同一连接和 GDB inferior。其间不复位、不重连、不切换目标。保存 `rmec_wheeled_tilt` 的轴向夹具位置、板卡朝向和独立线侧原始数据。

```powershell
python tools/team/imu_field_audit.py board-c-gdb.log --manifest candidate-sha256.csv `
    --board board_c --elf path/to/candidate.elf --hex path/to/candidate.hex
```

工具按板卡和 ELF 摘要选出唯一清单记录，再按该记录的源码 SHA 与 preset 核对同一配置中的 HEX。标准 Release 和调试配对的 HEX 摘要可以相同，完整候选清单可直接用于对账。使用单配置清单时，仍需保留同一配置的 ELF 与 HEX 记录。

退出 0 表示快照检查通过，退出 1 表示已读出有效记录但有判据失败，退出 2 表示证据不完整。每条记录包含 GDB 所加载 ELF 的 SHA-256、两次暂停时目标 HEX 地址范围内实际读回的 SHA-256、MCU 身份及同一会话标记。只接受 V3 日志，旧版 V1 无镜像身份，V2 可能仅绑定 GDB 进程，均须重新采集。报告校验这些字段及目标计时运行窗、累计超预算次数增量、累计最大周期执行时间、任务栈记录余量和最新单位向上向量。最大执行时间自启动累计，两个端点的暂停不能替代板端连续时序和独立线侧证据。夹具精度、写后读回和主动执行器验收继续使用专用证据。

`tilt_consumed_in_window` 要求末次有效向量的样本完成时标晚于第一次暂停，且不晚于第二次暂停。其序号须晚于第一次暂停的采样计数。末次序号最多可比第二次暂停的采样计数领先一次，因为采样任务先发布 Topic，再更新调试计数。时标和序号均按 32 位回绕计算。

## 2026-12-01 现场接线

现场确认两块板各接一只 Horco，Board C 原 ST-LINK 接线为历史记录。Windows 17:15（UTC+08:00）仅枚举到 COM5 对应的 Horco。现场重接后，17:22 枚举到 COM5 和 COM11，各对应独立的 Horco USB 复合设备及其 HID 接口。经现场对应关系和只读 SWD 核实，COM11 所属 Horco 连接 Board C。当前实物只有板卡与探针，示波器可按需增配。

Board C 使用指定 USB 探针的 Horco FW 2.1.0、250 kHz 和 MEM-AP，只读确认 STM32F407、Flash 1024 KiB 及保护状态匹配。Sector 0 和 1 各采集两次完整读回，每份 16384 字节，各自与可信归档逐字节一致。新读回共享同一探针和线束。按当前 UART 与 CAN 候选 HEX 生成逐扇区写后与恢复预期，原始日志、读回及比对见外置证据目录 `2026-12-01-target-integration/board-c-horco-readiness/`。本轮未擦写或复位。正式上板测试前仍须现场核实执行器隔离、目标供电和对应台架信号源。

该轮尚无真实 UART 输入、CAN 活动对端和 RS485 对端。MC02 独立有线链路按当时的准入要求待验。现行写入条件见上方 #18 准入条目。

## 2026-12-06 双板现存镜像只读复核

两只 Horco FW 2.1.0 分别按 USB 序列绑定，SWD 250 kHz。COM11 对应 Board C STM32F407，COM5 对应 DM-MC02 STM32H723。两板均识别为 1024 KiB，保护快照匹配可信归档。使用 `3cc265e831cf0e1974c648aabcdb1e401d6c235f` 中的 MEM-AP 只读入口，共十个独立进程。采集未暂停或复位核心，未执行 Flash 写入、擦除或保护配置修改。

| 板卡 | 完整扇区复核 | 已安装镜像运行观察 |
| --- | --- | --- |
| Board C | S0–S2 各读两份，每份 16,384 B，与 2026-12-04 恢复的 CAN 台架镜像逐字节一致。S2 保留读回原件。 | 三次快照中 HAL、RTOS 各推进 636 ms。CAN BTR `0x80290002` 保持静默，CFSR/HFSR 为零。 |
| DM-MC02 | S0/S1 各读两份，每份 131,072 B。S0 匹配可信历史 09.2W 恢复件，S1 匹配既有完整归档。 | 普通 RTOS 历史镜像十二次快照中 HAL、RTOS 各推进 6,141 ms，Bootstrap 增加 61，Idle 计数推进。CFSR/HFSR 为零。 |

本批只读镜像身份、保护及上述运行观测 **PASS**。双板真实 UART、CAN 和 P4 线侧及当前候选仍为 **HARDWARE VERIFICATION PENDING**。数字 SWD 连接和 PWR 寄存器只覆盖其观测范围。MC02 新镜像写入 **BLOCKED**，待取得现场供电实测、测点及执行器物理隔离记录。原始日志、整扇区、逐字节对账及运行摘要批次 `dual-board-readonly-refresh-20261206` 已镜像到另一块物理磁盘。`sha256.csv` SHA-256 `fac1c2d625d4e1c4b63e6c0d0c7a7ccc6957be067b7f90bba013277661dee854`。 [Issue #18](https://github.com/StKooofw/RM-EC/issues/18)

## 2026-12-01 验收候选

候选源码基线为 `67e0e6be260584c5f05c047dbb40dc14f0712ebd`。原组合树 `64700005ced110951940f0c8290bc1964a66336d` 的构建记录保留为历史证据。

| Issue | 现场候选 | 离线核验 | 实板 |
| --- | --- | --- | --- |
| #14 | Board C RX 诊断、MC02 默认与 921600 RX 诊断 | 3 个 Debug 构建、诊断符号、IRQ 向量、环形缓冲区布局 | **NOT TESTED** |
| #15 | Board C 与 MC02 CAN 实例专用台架 | 2 个 Debug 构建、实例台架报告符号 | **NOT TESTED** |
| #16 | MC02 P4 异步 RX-only 与 Echo | 2 个 Debug 构建、异步驱动入口符号 | **NOT TESTED** |

团队外置证据目录 `2026-12-01-target-integration/wire-acceptance-67e0e6b/` 的 `candidates.csv` 记录了完整源码 SHA、构建参数、ELF/MAP/HEX SHA-256 及镜像扇区。7 份 HEX 均与对应 ELF 独立重导出逐字节一致。Board C 的两个候选涉及 Sector 0 和 1，MC02 的五个候选涉及 Sector 0。现场仍须独立确认 Board C 的既有扇区数据与恢复预期。MC02 的独立读回和写入仍按 #18 保持 **BLOCKED**。这些候选属于历史基线，不作为当前 `develop` 烧录文件。

### 2026-12-02 develop UART RX 诊断候选归档

Board C 与 MC02 默认速率候选通过 `tests/diagnostics/ra03g/build.ps1` 构建。MC02 921600 变体使用 `dmmc02-robot-referee-921600-debug` preset 和同一 `tests/diagnostics/ra03g/overlay.cmake`。三份 RA-03g UART RX 诊断镜像包含接收观测入口，不包含 Robot 电机控制入口，均已核对强 IRQ 向量、63/511 槽缓冲区地址与大小、`firmware_evidence.py inspect` 和 ELF 重导 HEX 一致性。当前候选已整理至外置证据包 `2026-12-02-hardware-batch/current-develop-candidates/`，包含 ELF、HEX、MAP、构建配置和 SHA-256 清单。原始 UART 初轮输出另保存在同日期的 `hardware-batch-develop-ec2c37f/hardware-batch-develop-ec2c37f-retry2/`。

| 板卡与候选 | Preset / 构建入口 | HEX SHA-256 | ELF / MAP SHA-256 | 装载范围 | 现场状态 |
| --- | --- | --- | --- | --- | --- |
| Board C UART RX 诊断 | `f407-robot-debug`，`tests/diagnostics/ra03g/build.ps1` overlay | `36fd792b93b8abeea2908815d0ec01289485b4122fabbe6f635aafeb02ac5b6b` | ELF `41767cfb2e1a3dabb2e52489e6bae29eafdbc1b493bb007005d914bbd4e97188`，MAP `0750fe7bdfc708751f57c607ba26e49be9ac5d7c92ae560d1582ab7d668cce09` | `0x08000000` 起 28672 B，Sector 0/1 | **HARDWARE VERIFICATION PENDING**。还需真实 DBUS/裁判信号源、供电与执行器隔离现场核验。部署前重新执行 Board C 当前扇区双会话备份及恢复预期核对。 |
| DM-MC02 UART RX 诊断 | `dmmc02-robot-debug`，同一 overlay | `c745c8ae34c00a9d484d8c3d048f6f84328327d4477cf7abc6b28d176faf43b6` | ELF `9055f93249c1bd74b2c537c599fbda8b192ecaf2a1a1de475a92703d777f3150`，MAP `acc4344a6cc1da204f9f8f5add2e21386a972b5057cd51c5ecbf6566663cdeb5` | `0x08000000` 起 24536 B，Sector 0 | 离线候选。当时写入 **BLOCKED**。现行准入见上方 #18 条目。 |
| DM-MC02 UART RX 921600 | `dmmc02-robot-referee-921600-debug`，RA-03g overlay | `996bcb76b36176bbcb71a02ec0762eb35904862741efe318a5d7010fd2de6b44` | ELF `31834da2ac2a874e0ec4ff7a1efb6f9f39c7615aefce37bf248a1d896f308968`，MAP `c6937ddd0e11ed25e2e97e3fe6bb13f595208fb844dcb9299fbff5a79f13a11b` | `0x08000000` 起 24536 B，Sector 0 | **BLOCKED**。诊断镜像已离线构建和校验，#18 未放行前不得写入。 |

上述三个 UART HEX 与源码基线 `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71` 一一对应，构建工具为 xPack ARM GNU GCC 13.3.1。运行 `python tools/debug/firmware_evidence.py inspect <board> <hex>` 可复查地址与扇区。现场执行仍须按 [UART 验收矩阵](uart-bench-validation.md#issue-14-验收矩阵)补齐线束、供电、对端、仪器、采集、判据和回退记录。Board C 候选尚未下载到板，两个板卡均未开始通信验收。

### 2026-12-02 CAN 与 RS485 台架候选归档

以下 Debug 候选均以 `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71` 为源码基线，使用 ARM GCC 13.3.1，并通过 `firmware_evidence.py inspect`。CAN 台架镜像启用 `RMEC_CAN_INSTANCE_VALIDATION=ON`。RS485 两份镜像启用 `RMEC_RS485_BENCH=ON`、`RMEC_RS485_ASYNC_BENCH=ON`，Echo 版另启用 `RMEC_RS485_ECHO_BENCH=ON`。构建产物与检查结果已外置保存在证据包 `2026-12-02-hardware-batch/current-develop-candidates/`。Debug 与 Release 共 14 个候选，清单登记 42 个 ELF/HEX/MAP 文件。`manifest.csv` 的 SHA-256 为 `311012050fc29621658be103be1f1e293d9e769f3bf0556362c83a156f143ea4`。`evidence-sha256.csv` 的 SHA-256 为 `b8c064613aa68789272e6653fa3f4ad387333bb48ea331bb90d6e72a77889844`，索引逐项校验证据包文件。构建目录在仓库忽略的 `out/` 中。

| Issue / 候选 | Preset 和选项 | ELF SHA-256 | HEX SHA-256 | MAP SHA-256 | 装载范围 | 现场状态 |
| --- | --- | --- | --- | --- | --- | --- |
| #15 Board C CAN 实例台架 | `f407-can-bench-debug`，`RMEC_CAN_INSTANCE_VALIDATION=ON` | `d2f8216b8d175b0418dd7fc1f58bdead7f61833d51b0323674a184e47b78cfd5` | `768962f3f09bae6633980939a8f2aa1905430f392abab62b377b6f551146952a` | `d5a7397003d4ae24771f425768aef09e275220a1ee4b8d226d19dd7107efe5a8` | `0x08000000` 起 21280 B，Sector 0/1 | **HARDWARE VERIFICATION PENDING**。需隔离 CAN 对端、端接和 ACK 槽监听器。 |
| #15 MC02 CAN 实例台架 | `dmmc02-can-bench-debug`，`RMEC_CAN_INSTANCE_VALIDATION=ON` | `7c39e268217e8b2bea25b1dd13fc64200e794395767b5c2aea1710aeb1e748a9` | `f2ae836d15ca51cc9f676c36d1cba1aa4eb72a5d4a2944f263eb6e0c87e29ce5` | `3677bcab6444606817249abf05a7f721c400d59b0fc6e335cf07b9aee580b025` | `0x08000000` 起 18216 B，Sector 0 | **BLOCKED**。仅离线准备，#18 未放行前不得写入。 |
| #16 MC02 P4 RS485 RX-only | `dmmc02-debug`，异步 RS485 选项，Echo OFF | `a7a47fff15d1dc4ce3cffb79f77d1df5b1b535856c9e0945350e31a16dc20c54` | `144eff8032e1e311cbf9c60825da4454609e432d0fe6b156dc5d7e32e9d5f186` | `53114c57de77aadce7b6e5ddce05374f49c90266d47ad57f2b99597cdc5fc20a` | `0x08000000` 起 7732 B，Sector 0 | **BLOCKED**。只收镜像离线就绪，#18 未放行前不得写入。 |
| #16 MC02 P4 RS485 Echo/TX | `dmmc02-debug`，异步 RS485 选项，Echo ON | `e7bffc19f3ab8f9f29a3a3eb16d2dd4d0da1505dbfb6713e0b02a5bea0be42f6` | `9ad3cba810d2ee326d07f5073e78e42f04a1fd2c691a31161c8365640f79f9fc` | `7fbb4038ed4ef5c2cbbd3a8b2d8c88987909a125d466696796026ed8ae5b4363` | `0x08000000` 起 8159 B，另有 `0x08001fe0` 起 24 B，Sector 0 | **BLOCKED**。实板需真实对端及同步差分采样，且 #18 未放行。 |

### 2026-12-02 develop Release 镜像归档

下表为同一源码 `ec2c37f67d6fac8fa5fb8b8e5f5dee02f3de6d71` 的 Release 镜像。UART 使用 RA-03g overlay；CAN 开启 `RMEC_CAN_INSTANCE_VALIDATION=ON` 并设置 `CMAKE_BUILD_TYPE=Release`；RS485 开启异步 P4 工装并设置 Release。镜像均通过 `firmware_evidence.py inspect`，HEX 与 ELF 独立重导出逐字节一致。清单和原始构建日志位于外置证据包 `2026-12-02-hardware-batch/current-develop-candidates/`。MC02 镜像只用于离线准备，#18 放行前禁止烧写。

| Issue / 候选 | HEX SHA-256 | ELF SHA-256 | MAP SHA-256 | 涉写范围 | 状态 |
| --- | --- | --- | --- | --- | --- |
| #14 Board C UART RX 诊断 | `065322cf23828f38152d13d2a7fa136b05752f171ea259a6aeb9fc16d280db4f` | `5651e216919ed3ceb44a22587a9776cdee0a6a196d6158db0ea110cbcd860487` | `a03df199bc09dcb9942d82ce6b94d5ae2371867aa499ddfc69ce1990911d2212` | `0x08000000+23780`，Sector 0,Sector 1 | PASS 离线构建，实板 **HARDWARE VERIFICATION PENDING**。真实输入源、供电和执行器隔离仍待现场核验。 |
| #14 MC02 UART RX 诊断 | `6ae6d24cbf5ef25040b8502c16da2ab0001f3952c9dd1d7412e04344bcc47f43` | `9e9aad980a207d94c00964b823171ae40febce68ad834fadb93d65e231e41623` | `d68346ee9f9a2269c310a41c60c90c13347da8d2f78222a6c25cdd9e2304dcf6` | `0x08000000+28096`，Sector 0 | **BLOCKED**。只做离线准备，#18 未放行前不得写入。 |
| #14 MC02 UART RX 921600 | `5171ceba1399b0d69c441e493cd073ee46b2be0388b2206d2713b3fb26d8d8f8` | `d100a039fec13523344fde884898e003499fe765082dad181156c2078755dd4b` | `013e2a5c17b85e8e4830f6cfac952fc82685146fc455b97c20710a821d2697a2` | `0x08000000+28132`，Sector 0 | **BLOCKED**。只做离线准备，#18 未放行前不得写入。 |
| #15 Board C CAN 实例台架 | `9e7580e20bb27686835184823d2ad2e38a78e53d54537b6328fa5e13c3d12d10` | `c0630398a16100391d204fae4c389265f35f60d6ec4c1dfd871d65a5536a6324` | `1b475de589f3d3b1cbd631a2b7869441b092505a157b5ad700b4ffa62723a478` | `0x08000000+17916`，Sector 0,Sector 1 | PASS 离线构建，实板 **HARDWARE VERIFICATION PENDING**。活动对端、端接、隔离和 ACK 监听器待现场。 |
| #15 MC02 CAN 实例台架 | `c22947e74198f39da99d73d9162d1e445f09aa5b853944a823b76a4425619ad4` | `1c41ef39cbe3ebc4986cb95bb5a99cc373a428ed9a6126d887eebc213c28ebdd` | `a4fdc1e8f480fe02639e7465ee0a8d9bbce385f86e67bf4a0509cf69666cfb2f` | `0x08000000+21440`，Sector 0 | **BLOCKED**。只做离线准备，#18 未放行前不得写入。 |
| #16 MC02 P4 RS485 RX-only | `7551529e232c8e7fb5be905af6695219843b0cdd23ad59271738b53b6ff2476f` | `e67524370ed83d79db87074083cf580c5e9a3d6fe51effa8af1d4bfc62d65127` | `2ae9891f946a558993d58a8b7a87e51cf5e69a06f068396817d53c43d961494e` | `0x08000000+9072`，Sector 0 | **BLOCKED**。只做离线准备，#18 未放行前不得写入。 |
| #16 MC02 P4 RS485 Echo/TX | `d97084d9819271ea63cbf86f8c050e65edaab55980109b6824022ceab46c0f2d` | `e114dfd854e2571184ae86ca9d4b2cdeb4266c5850594ac71dc9c4710b319523` | `3c8f2b68f8630b667600b46835878a8a47e7bf69ee9127f0e540b4b742ee3846` | `0x08000000+9547; 0x0800254c+24`，Sector 0 | **BLOCKED**。只做离线准备，#18 未放行前不得写入。 |

板卡批次顺序、接线、参数和判据分别按 [CAN 现场工装](../architecture/ra04-can-bench-validation.md)与 [RS485 P4 现场工装](rs485-p4-bench-validation.md)执行。此处的 HEX 哈希和范围只适用于列出的 SHA、preset 和选项。新的源码 SHA 必须重建并生成新测试包。Board C CAN 尚未下载到板，MC02 CAN 与 RS485 禁止烧录，全部线侧验收仍未完成。

历史候选记录（非当前镜像）：UART RX 曾按 `develop` `2b4efaf2d2be4c813e034ded8132b15a63e5063b` 重建三种镜像，历史清单位于 `2026-12-01-target-integration/uart-rx-2b4efaf/sha256.csv`。Board C 镜像涉及 Sector 0/1，MC02 镜像涉及 Sector 0。该批次仅供追溯，禁止作为当前 `ec2c37f` 的现场候选。新试次按[可用现场包](#可用现场包)选择 HEX 并记录摘要。

每次运行记录板卡版本、固件完整 SHA、构建参数、探针、接线、对端或仪器、输入参数、通过判据和原始日志或波形。Board C 共用窗口先 UART 后 CAN，切换前核对安全状态和备份。保持 Board C Sector 1 原始全量备份。软件结果按 PR 单独追踪。


## 双板通信组合现场包

历史现场包 `RM-EC-wire-field-2e14459.zip` 固定源码 `2e144599eb1ca882266be172d63299734027459f`，包含三份 UART RX 工装、四份 CAN 实例工装、四份 MC02 P4 工装和四份 Release 调试 ELF。UART 原始采样检查和 RS485 解码记录覆盖检查随包交付。从 `FIELD.md` 进入，按 `firmware-sha256.csv` 锁定固件，按 `manifest.json` 核对其余文件。ZIP SHA-256 为 `e76ef8c486fe677dfc2dff844b4873433edf6688e00a87a43ef5fdd7a55ed76b`，外置证据批次为 `wire-field-2e14459`。

110 个成员均通过校验。独立解包后 UART 专项 14/14、CAN 与 RS485 专项 35/35。Board C 的两份 CAN HEX 与已通过三轮静默内环回的 Debug 和 Release 载荷逐字节一致。真实通信、物理 ACK、Bus-Off 和 P4 周转仍为 **HARDWARE VERIFICATION PENDING**。MC02 新镜像写入继续按 Issue #18 的供电与隔离条件执行。 [组合候选 Actions 35/35](https://github.com/StKooofw/RM-EC/actions/runs/47276983373)

当前 `RM-EC-wire-field-6b239a8.zip` 从 `6b239a8ea339f02dde40daf92cb3f41821845648` 重建 15 套 ARM 配置，包含 11 份镜像及四份与 Release HEX 逐字节一致的调试 ELF。与 `2e14459` 对比，三份 UART 与四份 CAN HEX 均有变化，四份 P4 HEX 逐字节一致。该归档保留当时版本的对账工具。新试次的 CAN 命令 3 和 P4 对账按[现场包补充件](#现场包补充件)选用更新后的工具。Board C 镜像覆盖 S0/S1，DM-MC02 镜像覆盖 S0。按 `FIELD.md`、`firmware-sha256.csv` 和逐镜像的 `flash.json` 核对现场试次。 [组合 Actions 35/35](https://github.com/StKooofw/RM-EC/actions/runs/47399913610)

### CAN 恢复采证与 P4 对端对账

现行试次从 `RM-EC-wire-field-6b239a8.zip` 的 `firmware-sha256.csv` 选择对应板卡和 Release 配置，按 `symbols_elf` 加载调试 ELF，并用 `symbols_elf_sha256` 核对文件。使用组合包的 `FIELD.md` 采集同试次的稳定快照、对端记录和分析仪原始记录。CAN 命令 3 的对账使用 `RM-EC-can-ack-audit-ebb0b09.zip` 中的工具和说明。线侧状态为 **HARDWARE VERIFICATION PENDING**。

历史 FIFO 溢出和 Bus-Off 恢复首帧工装 `RM-EC-can-field-4055313-typed.zip` 固定源码 `40553132f576e6778673886a28c9ea9c85dcfda1`，含两板 Debug/Release 镜像及两份 Release 调试 ELF。历史对账使用该包 `firmware.json` 的 `debugger_elf` 项读取 Release 报告。GDB 已核对 `rx_first_sequence` 与 `recovery_rx_first_ms` 的类型，调试 ELF 重导的两份 HEX 分别与包内 Release 镜像逐字节一致。ZIP SHA-256 为 `84bd92a8cebc82f9bb95b76ff94bf88ed1975ea218412b234b30f5affb2f9238`。[PR #98](https://github.com/StKooofw/RM-EC/pull/98) · [固件源码 Actions 35/35](https://github.com/StKooofw/RM-EC/actions/runs/47305621868)

P4 现场使用 `RM-EC-wire-field-6b239a8.zip` 的镜像和 `RM-EC-p4-audit-0ad7049.zip` 的对账工具及指南。历史独立工具归档 `RM-EC-rs485-p4-audit-b92d4a6.zip` 的 SHA-256 为 `bb64970f0776dd09e187fddebd9290503cb098394f2fd2f89d2582ceffd76e24`。故障后的恢复回显须保存 RX-only 重启、重新武装和新回显的板端快照。DE/TC 时序、差分释放与真实对端仍 **HARDWARE VERIFICATION PENDING**，MC02 新镜像写入按 #18 执行。 [PR #93](https://github.com/StKooofw/RM-EC/pull/93)

### 前一现场包归档

历史 Robot 故障恢复包 `RM-EC-robot-recovery-7d071d6.zip` 固定 `7d071d669b46288fbc3b5406dcf5a705a04c5748`，SHA-256 `126c300dae63e6d1be962d7d7e039d04ca00b21f06c56264eb8003543bf691f9`。历史 Robot＋BMI088 包 `RM-EC-robot-imu-field-e5d97d7.zip` 固定 `e5d97d7273cfba0729ce957dc9cb2e6f072c5a5c`，SHA-256 `c8b8bbba18ede49753d1e53398ec101039951344842a14a735772579887ac693`。原试次继续使用各自的包和镜像摘要对账。

`RM-EC-wire-field-bb9b9d3-typed.zip` 绑定组合源码 `bb9b9d33653e9b396820b8d8714c037158705f95`。包内包含三份 UART RX 专用 Debug 镜像、两板四份 CAN 实例验收 Debug/Release 镜像和 MC02 P4 四份 RX-only/Echo Debug/Release 镜像，以及同提交的离线对账工具。CAN 四份均开启 `RMEC_CAN_INSTANCE_VALIDATION=ON` 并验证报告及序号符号。四份 CAN/P4 Release 附带独立的 `*-symbols.elf`，其 HEX 重导与标准 Release 逐字节一致。

ZIP SHA-256 为 `cb61ee0a0d439b77f93504def2841a5e0530f208cb44e07abf9ef485200ccbb4`。外置证据目录 `wire-field-bb9b9d3/` 保留双副本。`firmware-sha256.csv`（`7755db878c3453e90bc3472594e0b875174d2256d79166949b1efa63e137d704`）登记构建参数及每份 ELF/MAP/HEX；`manifest.json`（`3dbb2f44de427abdb6ade5143bf26f088fc7d2732722c7f7627002986957c634`）索引压缩包的文件。空目录解包核验 110 个成员，6 个 CLI 入口、UART 专项 14/14 及 CAN/RS485 专项 34/34 通过。 [源码对应 Actions 35/35](https://github.com/StKooofw/RM-EC/actions/runs/47196204253)

现场从包内 `FIELD.md` 进入。Board C 三份镜像覆盖 S0/S1，S2 继续保全。MC02 八份镜像仅覆盖 S0，新镜像写入按 #18 保持 **BLOCKED**。本批真实线侧为 **HARDWARE VERIFICATION PENDING**。实际写入前须按当次板端读回确认备份和恢复件。

## 轮式 Robot 电机监督

当前轮式底盘验收包 `RM-EC-robot-recovery-8556154.zip` 固定源码 `85561543dd5ab3669e781f3a3cb8447579b4ae23`，包含 DBUS 同批撤销、CAN 发送阶段取消和裁判重同步修复。两板各有静默对照和隔离台架的 Debug、Release 镜像，两份台架 Release 另附同载荷调试 ELF。归档 SHA-256 为 `4219d05eb0326199857d38419caa2095ea344b03a2e52bcf88d8c3ce751d0dd7`。外置批次 `robot-recovery-field-8556154` 保存镜像清单、扇区范围、两份裁判回放刺激及试验步骤。

10 个 ARM 构建配置通过，65 个归档成员逐项校验。裁判回放分别在损坏外帧后触发停用与零缓冲，试验须核对该周期使能清除、旧发送票据终态和后续零帧。两板线侧验收为 **HARDWARE VERIFICATION PENDING**。Board C 镜像覆盖 S0–S2，MC02 仅覆盖 S0，写入按 Issue #18 的供电与隔离准入执行。 [裁判重同步修复](https://github.com/StKooofw/RM-EC/pull/96) · [组合候选 CI 35/35](https://github.com/StKooofw/RM-EC/actions/runs/47286325754)

### 历史验收包

`RM-EC-robot-recovery-8340085.zip` 对应源码 `8340085cc32d13b7e3d083a00772c24c39ee1a70`，归档 SHA-256 为 `d5c188ce70c19b25867bce3116b05c72028315636f391b0d1eee5ffda575625c`。该包保留 PR #95 的 DBUS 同批撤销试验。 [组合候选 CI](https://github.com/StKooofw/RM-EC/actions/runs/47280869427)

`RM-EC-robot-recovery-020ba60.zip` 对应源码 `020ba6006401f7aa104d86d305503fcf0d594994`，归档 SHA-256 为 `e3723991e12c3fb23ce53335178801a38d6d3f104ef836346bf761e71acd9743`。该包的 RX 溢出与撤销台架早于 PR #95。 [组合候选 CI](https://github.com/StKooofw/RM-EC/actions/runs/47278146958)

组合候选 `303b77cd0dc39e06d48248d49c7dcbfedb43d6ec` 的轮式底盘验收包位于团队外置证据 `robot-recovery-field-303b77c/`。`RM-EC-robot-recovery-303b77c.zip` 的 SHA-256 为 `750ac20cb6bcb245e6ad9deb146b388006c2cbb6e33427055b18bf1ee47c8d07`。空目录逐文件核验 44 项，包含双板静默 Release 对照、双组台架 Debug/Release 和两个与标准 Release 载荷相同的调试 ELF。`firmware.csv` SHA-256 为 `62029d37cb9ada4a9bd96b68e1a46d50fdcda5182a7624326ba1c07f5decb031`。镜像覆盖 Board C S0–S2、DM-MC02 S0。现场按包内 `FIELD.md` 验证 DBUS、裁判状态和裁判功率分别超时、挂起非零帧撤销、两组零帧确认与显式重新使能。隔离台架须断开实际执行器。双板状态为 **HARDWARE VERIFICATION PENDING**，MC02 写入保持 **BLOCKED**。 [组合 Actions 35/35](https://github.com/StKooofw/RM-EC/actions/runs/47261924164)

监督功能随 `a96b02bfa56fde6a9368afc029ee9c48231c81ab` 合入。两板静默和双组 Debug 候选使用源码 `17d09375497f6995a38dc027e834222628e0d416`。团队外置证据目录 `2026-12-01-target-integration/robot-acceptance-17d0937/` 的 `candidates.csv` 登记了构建选项、产物哈希和涉写扇区。四份 HEX 均与各自 ELF 重导出逐字节一致。两板实物验证 **NOT TESTED**。

Board C 的这两份 Robot 候选涉及 Sector 0、1、2。部署前在两个独立会话中分别取得这三个扇区的完整写前读回，逐扇区比较两份原始数据及 SHA-256。按当前 HEX 和已核对的原始数据分别核对每个扇区的写后预期和恢复预期，保全 Sector 1 既有数据。UART/CAN 工装的 Sector 0/1 记录属于各自的历史候选。MC02 的两份候选涉及 Sector 0，独立读回和写入仍按 #18 保持 **BLOCKED**。

2026-12-01 已补采 Board C Sector 2 两份完整读回，并与受控归档的官方 Board C 二进制偏移 `0x8000` 起的相同范围逐字节比对。Sector 0/1 沿用同日新读回与可信归档对账。两份 Robot 候选的三扇区写后和恢复预期见外置 `2026-12-01-target-integration/board-c-robot-sector2/expectations.json`。仍须按当前选定镜像、现场供电和隔离条件安排实板试验。

| 现场阶段 | 观测与判定 |
| --- | --- |
| 默认静默镜像 | 在确认隔离的总线上由对端提供有效反馈。在整个观测窗口采集线端记录与 `rmec_robot_tasks.slots[0].stats.runs`，确认任务计数持续增长且线上无 Robot 命令。记录 `rmec_robot_can_status` 以核对启动结果。 |
| 故障与恢复 | 在已确认隔离、断开电机的台架，使用明确选配的 CAN 活动候选和受控输入。同步记录反馈、命令、`rmec_robot_arm` 和板端故障槽，观察 50 ms 反馈失效、旧命令退出、所有已配置组完成零帧扫尾，以及重新显式使能。标准轮式配置的 ID 1–4 只检查 `0x200`。双组对照使用 `RMEC_ROBOT_FIXTURE=ON` 的 ID 7/2/5/4 配置，检查 `0x200` 和 `0x1FF`。线侧记录须区分板端提出取消、对端实际收到的帧和协议确认。 |
| 周期和栈 | 在相同负载窗口记录 `rmec_robot_tasks.slots[0].stats` 的 `runs`、`max_execution_ms`、`max_jitter_ms`、`overruns` 和 `stack_free_words`，同时记录 `rmec_robot_deadline_fault`。对齐 3 ms 周期、2 ms 预算及 512 words 栈配置，按实际负载记录最小栈余量。 |

启动和板端证据采集沿用[双板验收流程](dual-board-validation.md)。

### Robot CAN 运行期恢复

双板为 **HARDWARE VERIFICATION PENDING**。选用与候选完整 SHA 和产物哈希匹配的轮式 Robot 静默镜像及双组主动台架镜像。主动台架断开实际电机和其他执行器，由隔离的 1 Mbit/s 总线对端回放反馈并独立抓取总线和错误事件。供电、端接、探针、备份及恢复按双板验收流程与 [CAN 工装判据](../architecture/ra04-can-bench-validation.md)执行。Issue #18 已关闭。MC02 适用常规写前备份、范围核对与恢复流程。

1. 静默镜像回放有效反馈，记录任务计数和 CAN 代次。通过判据为监督更新且 Robot 发送帧为零条。
2. 主动台架提供有效 DBUS、裁判及四路具名反馈。显式使能，记录两组命令和 ACK，再按 CAN 工装判据由隔离台架复现控制器 Bus-Off。保全原始总线及错误帧记录，同时采集 `rmec_robot_can_last_fault`、`rmec_robot_can_generation`、`rmec_robot_can_status`、`rmec_robot_arm` 和故障槽。
3. 恢复正常线路后观测新代次。保持旧使能无效，分别保全 `0x200` 和 `0x1FF` 的零帧及 ACK。恢复后先发送有效反馈和 UART 输入，再发出新使能请求。通过判据为故障窗口与恢复条件满足前无新的非零命令，新使能后允许产生新命令。
4. 分别核对 FIFO 溢出与实际 Bus-Off。FIFO 溢出应重新建立空 FIFO 边界，新反馈进入监督时控制器代次保持原值。记录每次恢复时长、未确认结果及后续稳定窗口。取证结束后恢复原设备接线和已核对的镜像。

## 2026-12-04 Board C RGB PWM 台架预检

独立 RGB 镜像来自组合源码 `9ab49cad94bf81e38622bb6659bb4402d110a79c`。实测时间为 UTC+08:00。使用已供电、外设与执行器隔离的 Board C，经 Horco COM11、FW 2.1.0、SWD 250 kHz 核对目标 `0x100f6413`、Flash 1024 KiB。该批次无 VTref 实测值。

| 构建 | HEX SHA-256 | ELF SHA-256 | 原始证据 `sha256.csv` 的 SHA-256 |
| --- | --- | --- | --- |
| `f407-rgb-debug` | `3cf4880c1a5046186210f5f844bac8fc87e09ec49fb2bc8d26b0f351d0d12442` | `ab032ea11936e277dbfaf7d90030dfa1d7a6cae359e276a22c519052fcaae701` | `ea46a1b4c7c33f73b47a76bba9d1e5989010345c70de2c63bf13eacaa9676aaf` |
| `f407-rgb-release` | `aa1be7287a7b93c33f83513ea98a8939979a2883dc28268795f16037120d7dfa` | `d0d83d3960681ea63daa3ac895483d79f5ba417e17e116d526f0eba3a3612b97` | `f5dbf8f4aadb6d284590b6ef3c78053a357f0de4e1eb8dc5e66828378aaec8b9` |

两配置活跃快照均显示 TIM5 计数与三路输出使能，`PSC=0`、`ARR=83999`、`CCR1/2/3=8400/16800/25200`，PH10/11/12 为 AF2。按 84 MHz 定时器配置计算得到 1 kHz 与 10%/20%/30%。释放后 TIM5 门控关闭，PH10/11/12 切回 GPIO 输出低，三脚 `IDR`、`ODR` 对应位均低，三路 `board_c_rgb_status` 均为 `RMEC_OK`。GDB 快照验证了寄存器配置和释放状态。三路实际频率、占空比和启停瞬态为 **NOT TESTED**。

两个候选及回退均只擦写 S0。各次 S0–S2 写前双读、候选写后及回退后的整扇区内容均按各自预期逐字节核对。两次回退后的 S0–S2 均匹配各自写前数据。末次复位后 CAN bench Release 静默运行，HAL 和 RTOS 时基各推进 636 ms，CFSR/HFSR 均为零。

两份原始证据副本的目录名均为 `2026-12-04-board-c-rgb-preflight-9ab49ca/`。每个 `f407-rgb-*-register-run/` 中的 `sha256.csv` 索引 75 个文件，复核覆盖两份副本的长度与摘要。候选 ELF/MAP/HEX 位于对应 `f407-rgb-*` 目录。

### RGB 示波器验收卡

1. 先断电，保持外设和执行器隔离。按实物 PCB 修订和板图确认蓝/绿/红控制网络 PH10/PH11/PH12（TIM5 CH1/2/3），在板图与照片上标出可接触的测点和板上 GND。本批只核实了 MCU 网络映射，实物焊盘编号尚未核实。无法确认安全测点时记录 **NOT TESTED**。确认后接高阻 10× 探头与板上 GND，重新上电并记录 VTref、板卡修订和探头配置。
2. 按[双板验收流程](dual-board-validation.md#身份备份下载与恢复)复核 Board C 身份、保护状态、上表的镜像摘要及当日 S0–S2 双读。写前以当日读回锁定回退载荷。候选只擦写 S0，完成 Verify 后逐字节核对候选 S0 与保全的 S1/S2。
3. 每种构建用单次上升沿触发，示波器触发电平可先设为实测 VTref 的约一半。启动后约 100 ms 内输出 PWM。触发前预留至少 5 ms，捕获触发后至少 120 ms，采样率至少 1 MSa/s。运行控制保持不设断点。通道不足时可分别测量蓝、绿、红，每个测点重新复位并保留独立采集。
4. 本台架以中段 10 个完整周期判定频率为 990–1010 Hz，蓝/绿/红占空比分别为 9–11%、19–21%、29–31%。同时保留启停边沿，确认启动前测点处于稳态低电平、输出只出现在一次启动指示窗内，释放后至少 10 ms 无新脉冲。记录首末脉宽与窗口长度，启停观测窗口以仪器实际采样为准。每配置保留原始波形和截图，并登记测点照片、采样设置、实测值、镜像摘要与判定。
5. 完成或中止后按已锁定的 S0 恢复载荷回退，验证 S0–S2 全量匹配当次写前读回，并记录复位后的静默运行及故障寄存器。

## 2026-12-04 Board C CAN 组合候选重复内环回

组合源码 `b3f5771b8559c209b52ff0c5148994fcfae799ad` 的 Board C CAN 台架启用 `RMEC_CAN_INSTANCE_VALIDATION=ON`。Debug HEX SHA-256 `6b41a361ff9a97a6d30ef888b686f7151764ea2f4b4ec01992702870dbf60772`，Release `6cafda9a586ae13eb9f994c3bc96da1546b7039dc046b915e294877e2a532c5e`。两份均与对应 ELF 重导一致，只覆盖 S0/S1。Horco / COM11、250 kHz 确认 STM32F407 身份和保护状态。两次部署分别从双读的完整 S0–S2 准备，原镜像与可信回退归档逐字节一致。

Debug 和 Release 各连续三次执行 command 2。每次均有 16 条 TX 终态与 16 条 RX，耗时 31 ms，错误、失序、额外接收及外部 ACK 计数均为零。每组的控制器运行代次按 `3 → 5 → 7` 推进，命令前后的 BTR 均为 `0x80290002`。写后完整读回比对了候选 S0/S1 及保全的 S2。每次试验结束恢复原镜像，S0–S2 完整读回与写前逐字节一致，复位后 HAL/RTOS 时基推进，CAN 静默，CFSR/HFSR 为零。

当前结论为 Board C 控制器重复静默内环回 **PASS**。接线端收发、物理 ACK、线侧取消与 Bus-Off 恢复仍为 **HARDWARE VERIFICATION PENDING**。本批未采集电压数值。六份原始板端报告、S0–S2 转储和验证日志位于外置批次 `board-c-can-b3f5771`。证据清单 SHA-256 `fb2bcd7598b43eb97090f743e4b693aa08ae649741a8ebe4a5ce3e94e4034bd7`。 [Issue #15](https://github.com/StKooofw/RM-EC/issues/15)

## 2026-12-03 Board C CAN 内环回实测

Issue #15 的 Board C CAN 控制器内环回已在真实 STM32F407 上使用 Horco 序列号 `8147221232`、FW 2.1.0、SWD 250 kHz 完成 Debug 与 Release 候选验证。Windows 设备父节点核验为 COM11。验证时 MCU ID 为 `0x100f6413`，Flash 1024 KiB。另一只 Horco 序列号 `0340448332` 由 Windows 设备父节点核验为 COM5，只读识别为 Cortex-M7、DBGMCU ID `0x10016483`。SWD 目标由探针序列号和 MCU ID 双重确认。现场负责人确认 Board C 已供电且外设和执行器断开，但本轮没有记录 VTref/3.3 V 数值。测试镜像来自源码提交 `151eb6d9b9280b7207611f55700011abea9b2f7e`，验证工具来自 PR #87 head `7ca816e862b37aac756839668f501588e25f6a94`。Debug HEX SHA-256 `4ddbcf4a48268ea4cfcbb3fe8a10d8e0cec72eb3ed5eda0a37316dab335701da`，Release HEX SHA-256 `6a7a8ae86dd3f8c7ed27b65fcfc312dd4bef9f0a5a0476819ade244b67c023e8`。两者均只影响 Sector 0/1，执行器与外设断开。

两种配置的 command 2 内环回各完成 16/16 发送终态和 16/16 接收，`command_status=OK`、`restore_status=OK`、`tx_errors=0`、`tx_failed=0`、`tx_unconfirmed=0`、`tx_cancelled=0`、`tx_fault=0`、`bus_off_detected=false`，之后恢复静默模式。对应完整板端报告二进制 SHA-256 分别为 Debug `1d3feaaf3944efe21b6b46cde5921c3979be8e30a61b4718928ed9a95c1e34ad` 和 Release `075e14f88abb314fd2d4cf6ac1194246d11a0c4b220196158f0c2e4cc190c49a`。

Debug 写入后的两次全扇区读回均与候选 S0/S1 预期逐字节相同，S2 均与既有保全副本相同。随后恢复正式 Robot Release，恢复会话内 S0/S1 整扇区 Verify 通过。另起会话取得一轮完整 S0–S2 原始转储，S0/S1 匹配 Robot Release 预期，S2 匹配保全副本。随后完成静默运行采样。之后为补做 Release CAN 台架，Release 镜像已写入并通过 HEX Verify 与工具返回成功。首轮完整读回匹配，第二轮因 Horco CMSIS-DAP 传输计数与命令不匹配中断。重连复读完整匹配。异常原始日志和短读文件已保留，根因 **UNKNOWN**。随后以独立的非停机 MEM-AP 会话再次逐扇区对账，S0/S1 匹配 Release，S2 匹配保全副本，HAL 和 RTOS 时基各推进 648 ms，CAN1 保持静默，采样时 CFSR/HFSR 均为零。当前运行 CAN bench Release。后续 Flash 写入前复核链路及恢复副本。

Board C 沿用已验证的 Horco 250 kHz 和指定探针序列号。读回遇到传输中断时，保留原始日志和短读文件，退出 OpenOCD，再用新会话复核目标身份并重读完整扇区。完整长度、会话日志和逐字节内容均核对通过后，可继续当次验收。写入会话中断时，先用新的只读会话核对全部涉写扇区，再依据实读结果及已核验的恢复副本处置。遇到反复中断、身份或保护状态变化、内容不匹配时，暂停当次写入环节并定位链路问题。板端功能按对应测试的运行证据判定。Issue #18 继续按独立探针准入执行。

上述是板载控制器内部环回，不验证外部收发器、连接器、电气终端、物理 ACK、真实对端过滤行为或 Bus-Off 恢复。Issue #15 整体仍 **HARDWARE VERIFICATION PENDING**。外部总线测试待 CAN 对端、端接与 ACK 槽采样设备齐备。完整日志、三扇区读回、候选镜像、写入/恢复命令和比较文件保存在外置 `D:/RM-EC-evidence/2026-12-03-dual-board-live-20261203-103454/` 与 `D:/RM-EC-evidence/2026-12-03-can-active-tx-audit/`。现场报告 SHA-256 `6dc9560ebfd6e1dca8f2cd68ecc569c6695a663eb002c27bdc2128f17571b718`，逐扇区比较 SHA-256 `58b18faa6cd997268ccb2dd801500a791341169db5fb9ae5e29d11ad50f8cdd9`，证据清单 SHA-256 `c73ede388a392a37fe27c343fe5d98ebf4bde5b4e9d78347e05ac156a4c7c3e0`。追加核验在 `2026-12-03-dual-board-live-20261203-103454/readonly-closeout-20261203-141725/`，其中 `closeout.md` 校正旧报告的串口推断、CAN Release 写前镜像和读回顺序，`ports.json` 保留 USB 设备父节点，`sha256.csv` 的 SHA-256 为 `8510d4d6a065c6181589cb65146925aa496671f72987a29aef3daefb8a552971`。

双板 Topic 工装见 [PR #21](https://github.com/StKooofw/RM-EC/pull/21)。2026-12-04（UTC+08:00）Board C 使用 `216eed9c6555194a9fb50f4925da9713d35fd75c` 的 `f407-topic-debug` 实测 **PASS**。HEX SHA-256 为 `d3d45d590ac19a60500bc2830adf26dec92bb1e9537f9bb66faab2d307ed080a`。两路订阅者均读到合并通知后的最新值 11，随后报告过期和超时，最终重新收到值 29。HAL 时基的超时与恢复记录分别为 91 ms 和 171 ms，两路错误计数均为零。

Debug 写入及 Verify 覆盖 S0/S1，独立会话整扇区核对了候选内容和保全的 S2。回退到 CAN bench Release 后，S0–S2 与本次写前数据一致，复位后确认静默运行。原始证据保留了 GDB 字符编码告警和完整的两路记录。证据清单 SHA-256 为 `efe0c6b0f0a84375ac0e440c8776f3fb6a96bf8fb06d47d1cf45a36410f07977`。

同一源码的标准 `f407-topic-release` 实测 **PASS**，HEX SHA-256 为 `a668d0bef430108446032f569331275c4ef055ad7d034c4dd8715827594dbdc2`。标准 ELF 重导出 HEX 与烧录文件一致。按 ELF 符号地址采集两路结果及诊断缓冲原始字节，两路均得到值 11、91 ms 超时、171 ms 收到值 29 并恢复，错误数为零。Release 只擦写 S0，写后新会话验证候选 S0 及保全的 S1/S2。回退 CAN bench Release 后，S0–S2 匹配写前数据，复位后确认静默运行，HAL 和 RTOS 时基均推进 644 ms。证据清单 SHA-256 为 `acab976860e8e17ae621b000ceb0d9979097dcf610d2b41d14261485fa1ff6ef`。MC02 Topic **NOT TESTED**，MC02 写入按 #18 保持 **BLOCKED**。

## 2026-12-04 Board C 静默 Robot／BMI088 Release 实板复测

Board C 的 **静默运行及 BMI088 持续采样 PASS**。现场时间 UTC+08:00。候选源码 `216eed9c6555194a9fb50f4925da9713d35fd75c`，Release HEX SHA-256 `03f84c58e56bf6c9615f2455b256bc1804a9aa91392b0ebb27205e50fc9d881e`。通过 Horco COM11、FW 2.1.0 及 250 kHz SWD 连接到目标 `0x100f6413`、1024 KiB。现场确认供电和隔离，未采集电压数值。

写前 S0/S1/S2 各两次完整读回，均匹配事前归档。候选 Verify、三个整扇区逐字节检查和复位均成功。两次 GDB V3 快照绑定同一连接、实读载荷与候选 ELF。11.264 秒内 Robot 任务完成 3,755 个周期，BMI088 新增 536 个有效样本，超预算次数增量为零。记录的最大周期执行时间为 1 ms，预算 2 ms，栈余量 370 words，末次姿态样本龄 12 ms。V3 六项判据通过。Robot 诊断导出没有记录。姿态精度、外部通信及带执行器整车仍待验收。

恢复 CAN bench Release 后，S0/S1/S2 完整读回与当次写前数据逐字节一致。复位后 HAL 和 RTOS 时基分别推进 644 ms 和 643 ms。CAN1 静默，环回位清零，CFSR/HFSR 均为零。原始采证、完整扇区、候选与恢复件保存在 `E:/RM-EC-evidence/board-c-imu-live-20261204-000215/`，第二份副本在 `H:/rm27/outputs/board-c-imu-live-20261204-000215/`。证据清单 SHA-256 为 `c2af65a43b4cb512321f4e70ece06f9169f62d1679d84a3f38a96b4ef4304523`。MC02 新镜像写入按 Issue #18 保持 **BLOCKED**。

## 2026-12-04 Board C 静默 Robot／BMI088 Debug 实板补测

同源码 `216eed9c6555194a9fb50f4925da9713d35fd75c` 的 Debug 静默运行及 BMI088 持续采样 **PASS**。使用 `f407-robot-debug-bmi088`，HEX SHA-256 `9c3cc3c6a4ef2a8847b90f1ad7d824285adff76307df0c1c4fd7e82b6da8c900`。沿用现场确认的供电与外设隔离，通过 Horco COM11、FW 2.1.0 和 250 kHz SWD 核对 STM32F407 身份。S0/S1/S2 各通过写前双读、候选写后单独会话完整读回和回退后完整读回。

V3 两次同连接快照通过六项判据。11.267 秒内完成 3,755 个 Robot 周期，新增 536 个 BMI088 有效样本，新增超预算次数为零，栈余量 368 words，末次姿态龄 12 ms。周期执行时间计数为 0 ms，受时基分辨率限制。CAN bench Release 回退后复位并通过静默运行核验，HAL 和 RTOS 时基均推进 646 ms，故障寄存器读值为零。

原始证据保存在 `E:/RM-EC-evidence/board-c-imu-debug-live-20261204-002053/`，对照副本位于 `H:/rm27/outputs/board-c-imu-debug-live-20261204-002053/`。证据清单 SHA-256 为 `b7eb077e780390250abb08fd442a32d62ff80537cedff33a0f8895cc98312060`。姿态夹具、真实线侧和整车仍待验收。MC02 新镜像按 #18 保持 **BLOCKED**。

## 2026-12-04 Board C BMI088 三姿态响应

使用 `216eed9c6555194a9fb50f4925da9713d35fd75c` 的同一 Board C 静默 Release 镜像。在现场分别确认的水平、竖直、放回水平姿态下采集 V3 快照。末次向上向量依次为 `(0.013621, 0.002123, 0.999905)`、`(-0.035400, 0.999356, 0.005853)` 和 `(0.036165, -0.013070, 0.999260)`，使用芯片坐标。向量夹角分别为水平至竖直 89.57°、竖直至放回水平 90.49°，两次水平相差 1.56°。三个窗口分别新增 536 个有效样本，超预算增量均为零，V3 六项判据均通过。

本轮验证姿态响应。朝上板边和角度计读数未记录，夹具精度与 PCB 安装轴核验仍为 **HARDWARE VERIFICATION PENDING**。已恢复 CAN bench Release，S0–S2 完整读回与当次写前数据一致，复位后确认静默运行。证据清单 SHA-256 为 `6415ee352c97e360aa6aa3d00d01598e4d39a144edc0612cadaf4ba668682bed`。

## 2026-12-04 Board C UART 诊断无输入启动

从 `d80e49ef1baec466a60a90f7fe692ae42dc22f2d` 重建 RX 专用诊断镜像。Board C HEX SHA-256 为 `e7be62759456e287e8251a0388136060aa66c7ce57c58f0c766a2f3ad769532b`。Horco COM11、250 kHz。S0/S1 写入、Verify 和完整读回通过，S2 匹配原始数据。无外部输入时，两次稳定快照相隔 2,215 ms，诊断任务推进 738 轮，DBUS 和裁判端口均为 `RUNNING`、运行代次 1，DATA 字节和 GAP 事件均为零。回退后 S0–S2 匹配当次写前数据，CAN bench Release 静默运行。

UART/CAN 现场包 v2 包含五份诊断镜像、合成回放、完整对账工具和操作步骤。ZIP SHA-256 为 `31e0a881b81d099dc381feb4fa39d8d2154f4341c7fc16959df7131c96c1a8b8`。空目录解包通过五个 CLI 入口检查、UART 12/12 和 CAN 20/20。实板原始证据清单 SHA-256 为 `ee819be004c751de877c06e6a2a6af829d08a8178e5ba08613ca2ba0f2be6c87`。现场只有两块板和 Horco，真实 UART/CAN 线侧仍为 **HARDWARE VERIFICATION PENDING**。MC02 新镜像写入保持 **BLOCKED**。

## 2026-12-29 ADC 启动故障双板实测

PR #293 合入 `33606170cac9e779a1f91675a58333c2db8fec54` 后，使用 Horco 完成 Board C STM32F407 与 DM-MC02 STM32H723 的 Debug/Release 正常候选及 ADC 资源冲突候选试次。现场两板稳定供电，执行器和外接负载断开，未采集外部波形，因此本节只覆盖板内状态、Flash 读回、启动和运行状态。

- Board C 恢复镜像 S0/S1 SHA-256 `e81a4552e8fa954ffcde8d866f9b498202737a0103041a5de60ac3fb865b2c03`。Debug、Release、Busy Debug、Busy Release 均完成写前双读、Verify、整区读回、运行采样及恢复整区读回。候选运行均报告 `GUARD_COMPLETE`，CFSR/HFSR 为零，Busy 试次进入 FAULT 且 PWM 保持低电平。
- DM-MC02 恢复镜像 S0 SHA-256 `4a4ad2b84c7b1f60e2bf8c8f3fc175f74f0bd263f8b91b2899e8c2f25bae988a`。正常 Debug 候选 HEX SHA-256 `9f08cedc458654297fc8e2f54ab9d17ac78f35f244a8dcc755eb061529f39b50`，正常 Release 候选 HEX SHA-256 `f5b3f9e20630b4bdd150b7587eb7e7f9347bcc0eb6ab36fffe1624aaf6470894`。两者均完成 S0 写入、Verify、32 个 4 KiB 块整区读回、状态机运行检查和原镜像恢复，恢复运行采样 16/16。Busy Debug/Release 也完成同样闭环。
- MC02 曾在 128 字节子读中出现两个只读差异，偏移 `0x0801f839` 和 `0x0801f859`。随后 64 字节正向及反向整区读回均与原镜像逐字节一致，定点读也匹配。物理来源仍为 UNKNOWN，原始差异保留在 `H:/rm27/worktrees/RM-EC/out/adc-start-c58e57d/field-busy-dmmc02-debug/narrow-a-delta.json`，不把它归因于固件。

结论为 Board-local ADC 启动故障和恢复路径 HARDWARE VERIFIED。真实 CAN/UART/RS485 对端、外部波形及负载行为仍 HARDWARE VERIFICATION PENDING。
