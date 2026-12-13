# GPIO V1

`rmec_gpio.h` 提供单脚 `init`、`deinit`、`read` 和 `write`。BSP 分配静态实例，调用者通过不透明的 `rmec_gpio_t` 使用实例。方向支持输入和输出，内部上下拉可选无、上拉、下拉。输出可选推挽或开漏，并指定初值。输入忽略 `output_type` 和 `initial_high`。

## API 与生命周期

| 操作 | 合同 |
| --- | --- |
| `rmec_gpio_init(pin, config)` | 初始化成功后才允许读写。重复初始化或尝试配置预留脚返回 `RMEC_ERROR_BUSY`。非法枚举、空指针或无效绑定返回 `RMEC_ERROR_INVALID_PARAM`。板级策略拒绝的有效配置返回 `RMEC_ERROR_NOT_SUPPORTED`。 |
| `rmec_gpio_read(pin, &high)` | 对输入和输出均读取 pad 的物理电平。失败时保持 `high`。 |
| `rmec_gpio_write(pin, high)` | 仅输出模式可写。开漏的 `true` 释放线路，实际电平取决于外部电路。输入返回 `RMEC_ERROR_NOT_SUPPORTED`。 |
| `rmec_gpio_deinit(pin)` | 恢复 BSP 指定的输入安全态。释放活动状态，共享 GPIO 时钟继续可用，静态所有权仍归原 Owner。重复关闭或访问未初始化实例返回 `RMEC_ERROR_NOT_INITIALIZED`。 |

裸机前台与 RTOS 任务使用相同的同步、无等待合同。每个实例由单一 Owner 串行使用，配置及释放还应与同端口和 RCC 的其他配置者串行。四个接口在有效参数下对 ISR 返回 `RMEC_ERROR_NOT_SUPPORTED`。实例状态检查不提供互斥。

H723 初始化先写输出锁存，再配置输出，并检查目标配置位。配置回读失败会尝试恢复安全态。恢复失败时实例保留为隔离状态，读写和关闭返回 `RMEC_ERROR_HARDWARE`，重新初始化返回 `RMEC_ERROR_BUSY`，由上层处理故障。隔离表示软件停止使用该实例，pad 的实际电气状态须由上层按故障处理。释放回到 BSP 指定的输入和上下拉，只有下次输出初始化才重新设置锁存、输出类型和速度。

## 分层与静态引脚所有权

| 层 | 职责 |
| --- | --- |
| Components | 处理入参、统一状态码和实例生命周期，通过私有 Backend 合同分派操作 |
| BSP | 为物理 pad 分配唯一配置 Owner，组装静态实例，指定允许配置与释放安全态 |
| Platform | 处理 MCU 端口、RCC、HAL、寄存器和执行上下文。外设各自负责其 AF 初始化和释放 |

同一 GPIO 实例重复初始化返回 `BUSY`。DM-MC02 的 GPIO 策略在使能端口时钟前拒绝预留脚，Host 测试将该策略与实际 UART BSP 绑定交叉核对。静态所有权仍依赖 BSP 只发布一个有效绑定。GPIO 释放只影响目标 pad 和它的活动状态，UART 后端负责释放 PA9/PA10。若未来需要多个服务在运行时转移同一物理引脚的控制权，应先定义交接、串行化和失败恢复合同。

## DM-MC02 接入与验证

用默认关闭的 `-DRMEC_DMMC02_GPIO_V1=ON` 启用独立候选。System Core 初始化 Platform 后通过 `rmec_board_init` 配置 PA15 为输入、无内部上下拉。Board 初始化成功后从合法上下文调用 `rmec_board_read_user_key` 读取原始电平。外部上拉使释放为高、按下为低。现有 Board 回调采用 `bool`，调用者须遵守初始化和上下文要求。

PA9/PA10 保留给 USART1 AF7，PA13/PA14 保留给 SWD，PC13–PC15 保留给板级功率控制。H723 GPIO 后端支持 A/C 端口策略，输出速度固定为 `GPIO_SPEED_FREQ_LOW`，现有 DM-MC02 BSP 仅提供 PA15 输入。公开 API 涵盖普通 GPIO，复用功能仍由外设及其 BSP 管理。

| 验证层 | 已有证据 |
| --- | --- |
| Host | 覆盖输入和输出、推挽和开漏、上下拉、配置失败与回滚、ISR 拒绝、静态预留 |
| ARM | H723 后端随 GPIO 启用的裸机和 RTOS Debug/Release 目标通过构建。编译覆盖后端配置和输出锁存实现，当前板端候选仅使用输入 |
| DM-MC02 实板 | Phase 08.3 完成 100 个 PA15 实体周期，GPIO Driver、Board API 与 IDR 一致。与 USART1 115200 8N1 同板环回共存。该轮通过 2,499 笔事务 |
| 普通输出实板 | **NOT TESTED**。PD10 为 LCD 控制路径。PE14 可作为调查候选，仍需确认扩展口实际负载、可达测点和测试专用绑定 |

## 外置应用读取板载用户键

选择 `RMEC_APPLICATION_COMPONENTS=gpio` 后，两板应用都可以调用 `rmec_gpio_read_user_key(&high)`。Board C 复用既有 PA0 HAL 输入与上拉配置。DM-MC02 复用已验证的 GPIO V1 PA15 输入配置。BSP 持有实例及初始化所有权，应用在任务上下文读取原始电平并检查返回码。电平输出仅在调用返回 `RMEC_OK` 时有效。 [双板示例](../../robots/starter/gpio_key.c)

## 后续板端移植

- Board C 的普通 GPIO 扩展仍按具体板卡修订核对；PH10–PH12 由 RGB 和 TIM5 PWM 使用。 [Board C 资料](../hardware/board_c.md)
- STM32G431 使用 G4 的 `AHB2ENR`，需确认目标板和具体封装，接入 G4 CMSIS Device 与 HAL，分别验证引脚、上下拉、驱动速度、AF 和上电状态。 [G431 平台说明](../../platform/stm32g431/README.md)
- 新板沿用 GPIO 合同和 Host 用例模式，分别验证 Platform 适配与实板行为。
