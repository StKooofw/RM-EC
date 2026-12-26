# PWM V1 与通用 Timer

Phase 10.3 正式冻结 PWM V1 公共软件接口并接受 DM-MC02 板载蜂鸣器静态绑定 TIM12 CH2／PB15 AF2。PCB 修订 **UNKNOWN**，PB15 直接仪器测量 **NOT TESTED**，均为非阻塞记录。P11 PA0／TIM2 CH1 的示波器数据归入该独立资源。 [定时器资源](../architecture/timer-resource-audit.md)

## 模块边界

| 维度 | A．独立 PWM 和未来 Timer 服务 | B．统一 Timer 抽象及模式子接口 |
|---|---|---|
| 可读性与可移植性 | 输出只关心频率、占空比、启停，易保持跨 MCU 相同语义 | 可集中表达硬件能力，初版就要统一通道模式、事件和状态机 |
| BSP 与冲突 | BSP 静态绑定物理 Timer、通道和 pin，各模块检查整个 Timer 所有权 | 集中管理共享通道更方便，必须定义基时仲裁、跨模式竞争和回滚 |
| Host 与运行环境 | Mock 输出生命周期、边界和错误。裸机前台与 RTOS 单任务语义相同 | Host 需要模拟模式组合和生命周期；IRQ/回调引入更多运行环境差异 |
| 后续扩展 | 可为输入捕获、编码器另定语义。有真实共享用户后再提取内部计数器工具 | 对同一 Timer 上的同步、DMA 和高级 PWM 组合有优势，前期移植和测试成本高 |

推荐 A。Components 定义统一 `rmec_pwm` 输出接口和状态约束，Platform 实现计数器、时钟、GPIO AF、预装载和安全启停，BSP 静态绑定实例、通道、引脚、板级安全值及允许的频率误差。应用层管理负载及用途。通用 Timer 服务留待捕获、编码器或触发有真实需求时设计。毫秒计时和延时仍由 System Core 提供。

## V1 公共契约（FROZEN）

公开 C11 声明沿用 Phase 10.0 的签名。`rmec_pwm_t` 为 BSP 提供的不透明静态句柄，DM-MC02 使用 `dmmc02_buzzer_pwm` 独占 TIM12 并绑定 CH2。极性固定高有效。裸机前台或单一 RTOS 任务持有实例，调用者串行执行涉及共享 RCC/GPIOB 配置的操作。ISR 与屏蔽中断的上下文不可调用。 [公共头文件](../../components/pwm/rmec_pwm.h) · [BSP 绑定](../../bsp/dmmc02/dmmc02_pwm.c)

`rmec_pwm_config_t` 包含 `uint32_t frequency_hz`（Hz）和 `uint16_t duty_permyriad`（万分比）。`rmec_pwm_rate_t` 包含 `uint32_t numerator_hz` 和 `uint64_t denominator`，商为名义实现频率。`RMEC_PWM_DUTY_FULL_SCALE` 为 10,000。`init` 与 `configure` 要求有效的配置及 `achieved` 输出指针。

```c
rmec_status_t rmec_pwm_init(rmec_pwm_t *pwm, const rmec_pwm_config_t *config,
                           rmec_pwm_rate_t *achieved);
rmec_status_t rmec_pwm_deinit(rmec_pwm_t *pwm);
rmec_status_t rmec_pwm_configure(rmec_pwm_t *pwm, const rmec_pwm_config_t *config,
                                rmec_pwm_rate_t *achieved);
rmec_status_t rmec_pwm_set_duty(rmec_pwm_t *pwm, uint16_t duty_permyriad);
rmec_status_t rmec_pwm_set_enabled(rmec_pwm_t *pwm, bool enabled);
```

| API | V1 语义 |
|---|---|
| `rmec_pwm_init` | 检查上下文、资源和配置，绑定并预装初值，输出保持禁用。成功返回实际频率比值 |
| `rmec_pwm_deinit` | 将引脚切回 BSP 安全 GPIO 状态，停止并释放本实例持有的通道、计数器及定时器门控。DM-MC02 保持 PB15 推挽输出低 |
| `rmec_pwm_configure` | 仅在输出禁用时配置频率及占空比。成功时返回实际频率比值。参数或能力失败保留原配置，硬件错误进入故障态 |
| `rmec_pwm_set_duty` | 0–10,000 表示万分比，包括 0% 和 100%。运行时写预装载，生效于下一次可用的周期更新事件。连续提交允许最后一次覆盖尚未生效的值 |
| `rmec_pwm_set_enabled` | 显式启停。重复启用保持运行，每次停用仍重新确认硬件安全态。启动从已知计数状态开始，停用时最后一脉冲可截短 |

每个 Timer 的 PSC、ARR 与计数器由所有通道共享，后续同一 Timer 多通道只能共同设置频率，每路独立设置占空比。若设备需要独立频率，BSP 应分配不同 Timer。V1 采用静态绑定与单一所有者，禁止与 UART TIM5 或系统时基共享。频率变化禁止在运行时强刷更新事件。暂缓引入通道查询、capabilities、即时占空比写入和多通道原子提交。

重新配置、设置占空比及启用时，后端检查定时器时钟和通道状态。启用后及重复启用时，检查计数器、通道及 GPIO 复用。检测到异常时尝试将该引脚切回低电平，返回 HARDWARE 并锁定故障，调用方须检查 deinit 结果。此检查仅发生在调用时，不能代替连续监测或波形测量。移植自定义后端时需实现内部 healthy 回调，缺失时 init 在申请资源前返回 NOT_SUPPORTED。

## 频率、量化与边界

调用方指定频率 Hz。Platform 从 HCLK、PCLK1、APB1 分频和 TIMPRE 推导 `f_timer`，边沿对齐上数模式使用 `f_pwm = f_timer / ((PSC + 1) × (ARR + 1))`。接口将 `f_timer` 和总分频作为实际频率的整数比返回。蜂鸣器 BSP 绑定接受 500–5,000 Hz，Platform 用最小可装入的预分频比较相邻计数的频率误差，并在误差超过 1,000 ppm 时返回 `NOT_SUPPORTED`。该数值是寄存器量化限，实际输出还受振荡器误差影响。 [时钟及整数计算](../../platform/stm32h7/firmware/stm32h7_pwm_timing.h)

PWM1 内部高电平计数为 `round(duty_permyriad × (ARR + 1) / 10000)`，半个计数向上取整。0% 取 CCR=0，100% 取 CCR=ARR+1。TIM12 后端限制周期计数不超过 65,535，使两个端点都能由预装载更新。输入万分比可能因量化落在端点，输出分辨率由实际计数决定。

初始化时先清 PB15 的输出锁存，再配置为推挽低电平。配置 PSC、ARR 和 CCR 时保留 GPIO 低电平。启用时将预装载提交，计数器位于周期末端，开启通道后选择 AF2，再启动计数器。非满占空比在交接时处于非有效比较区间。停用时先以推挽 GPIO 低电平接管 PB15，再停通道和计数器。反初始化保持 GPIO 输出低并关闭 TIM12 门控。Phase 10.1 的 19 个实板快照包含停用和反初始化后 PB15 IDR 读低的记录。 [H723 输出实现](../../platform/stm32h7/firmware/stm32h7_pwm.c)

## 所有权、并发与错误

- `INVALID_PARAM` 用于空指针、零频率、占空比越界。`NOT_SUPPORTED` 用于不支持的引脚/时钟/能力、越限频率及不支持的调用上下文。`BUSY` 用于重复 init、静态资源冲突或启用时请求配置频率。未初始化的操作和重复 deinit 返回 `NOT_INITIALIZED`。
- 参数及频率先校验，再配置输出。后端报告 `HARDWARE` 时，组件进入故障态，后续普通操作返回 `HARDWARE`。后端尝试切回 GPIO 低电平并停止计数器，若低电平回读失败则报告错误。通过 `deinit` 重试释放并确认安全状态，成功后可以重新初始化。失败时 `achieved` 保留原内容。
- V1 由单一所有者串行调用。调用方同时负责协调涉及到同一 RCC 或 GPIO 读改写寄存器的操作。当前实现使用静态绑定和状态机。
- 用户设置 API 不等待周期边界、不依赖延时、无 IRQ/DMA。PWM 的周期由硬件独立产生，配置不会阻塞 RTOS。Platform 检查时钟、计数位宽、通道和预装载支持。BSP 静态处理合法 pin/AF、板级安全态和资源分配。V1 用具体后端和错误码表达能力，无需新增查询接口。

## Board C RGB

官方固定参考 `59d12b1adcd321dbf1f9e9166aef5eb95ab657bf` 的 `4.PWM_light/Src/tim.c:108–117` 与 `4.PWM_light/bsp/boards/bsp_led.c:20–26` 将蓝、绿、红分别绑定到 TIM5 CH1/2/3 与 PH10/11/12 AF2，高电平点亮。BSP 导出 `board_c_blue_led_pwm`、`board_c_green_led_pwm`、`board_c_red_led_pwm`。 [BSP](../../bsp/board_c/board_c_io.h)

同一个前台或任务所有者必须串行操作三路。首个通道取得整个 TIM5，存在外部 TIM5 门控或本 PWM 组内的同通道声明时返回 `BUSY`，且不修改定时器或引脚。已初始化的通道共同固定 PSC/ARR，存在其他声明时拒绝改变频率。各通道可以独立设置占空比、启停与反初始化。停用或释放时将对应引脚切回推挽 GPIO，并核对模式、输出锁存和引脚均符合低电平状态。核对失败返回 `HARDWARE`，通道保持认领，调用方可通过 `deinit` 重新核对及释放。任何通道仍在输出时，启停其他通道不产生共享更新事件。最后一路反初始化才关闭 TIM5 门控。Board C UART V1 使用 USART6 和 TIM7，DM-MC02 UART V1 的 TIM5 资源独立于 Board C。

使用 `f407-rtos-debug` 或 `f407-rtos-release` 并传入 `-DRMEC_BOARD_C_SENSOR_DIAGNOSTIC=ON` 构建 `rmec_board_c_rtos_sensors`。同一个 Sensor 任务在 1 kHz 下启动蓝、绿、红三路，占空比分别为 10%、20%、30%，保持约 100 ms 后释放全部通道。`board_c_rgb_status[0..2]` 依次记录蓝、绿、红，原 `board_c_blue_led_status` 仍记录蓝灯结果。Host 替身可验证寄存器与引脚配置。三路实际电平、占空比和启停瞬态均为 **NOT TESTED**。

独立 RGB 镜像使用 `cmake --preset f407-rgb-debug` 和 `cmake --build --preset f407-rgb-debug`，Release 使用同名的 `-release` preset。`rmec_board_c_rgb` 在 System Core 启动成功后通过 `board_c_rgb_observe()` 执行同一段指示，随后进入普通心跳循环。裸机延时由 HAL SysTick 提供，Sensor 任务由现有 RTOS 延时提供。两条入口均只释放自己取得的通道。

## 验证边界及 V2

| 证据 | 归档结果 |
|---|---|
| Phase 10.1 Host 软件 | 36/36 PASS，覆盖频率误差、0/100% 数值边界、生命周期、启用时改频拒绝及失败恢复 |
| Phase 10.1 ARM 与静态检查 | PWM 裸机/RTOS Debug/Release 4 项及既有 26 项均 PASS，66 对历史 HEX 逐字节一致 |
| Phase 10.1 PB15 实板数字 | 5,000、2,400、3,300 Hz 请求期间观察到高低状态。停用、重复停用和反初始化后 IDR 均读低 |
| Phase 10.2 P11 仪器 | PA0／TIM2 CH1 独立诊断共 21 组。5 kHz／25% 首笔为 5,000 Hz、25.00%，高电平 3.20 V。最大频率自动读数偏差 0.364%，最大占空比偏差 0.38 个百分点。恒高结束后记录窗内保持低电平，导出间隔约 1 µs，仪器校准 UNKNOWN |
| Board C 独立 RGB | `9ab49ca` Debug/Release 实测 TIM5 三路配置、引脚低电平释放与整扇区回退。三路波形仍为 **HARDWARE VERIFICATION PENDING**。见[原始证据索引和现场步骤](../development/HARDWARE_ACCEPTANCE.md#2026-12-04-board-c-rgb-pwm-台架预检) |
| 系统运行与恢复 | 10.1、10.2 均留有 Horco 双备份、Verify 与完整 Sector 0 恢复读回证据。恢复后 131,072 B 与可信基线一致，FreeRTOS、HAL 和 System Core 时基推进，Fault 和 Error Manager 均为零 |

TIM12 CH2／PB15 AF2 作为 DM-MC02 板载蜂鸣器 PWM V1 资源 **ACCEPTED**。直接波形及瞬态测量仍为 **NOT TESTED**，PCB Revision 仍为 **UNKNOWN**，两项均为非阻塞。后续复核以可复现的蜂鸣器功能异常、板卡修订差异或实际电气问题为触发条件。原始记录见本机 `out/phase101/phase101-report.md`、`out/phase102/phase102-report.md`，收尾归档见 `out/phase103/phase103-report.md`。

V2 或独立 Timer 服务再评估互补输出、Dead-time、Break、Center-aligned、DMA、同步触发、输入捕获、输出比较、编码器、LPTIM 和多通道共享的公开操作。硬件故障注入、裸机实板和 G431 移植仍待验证。
