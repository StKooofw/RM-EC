# 架构与依赖方向

依赖箭头表示源码或构建依赖。`robots` 在整机入口绑定模块实例、板级接口与运行配置。

```text
robots ───────┬──> application ──> components
              └──> bsp ──────────> platform ──> CMSIS / STM32 HAL
                    └────────────> components 中的接口契约（按需实现）
```

| 层 | 负责内容 |
| --- | --- |
| Platform | MCU 型号与编译选项、复位启动、向量表、时钟、HAL、链接内存布局和底层资源配置 |
| BSP | 板级资源映射、外设实例所有权、初始化顺序和组件接口适配 |
| Components | 通用驱动、纯算法、协议和系统服务。`components/system/` 承载与 MCU 无关的 [System Core](system_core.md) |
| Application | 可由多种机器人复用的业务模块，依赖组件公开接口 |
| Robots | 选择具体的板卡、模块实例、参数、运行周期和整机装配 |
| Middleware | 固定版本的第三方中间件。板端负责其编译、调度接入与配置 |
| Tools / Tests | 构建、环境、调试流程，以及主机和硬件验收 |

组件通过调用方提供的接口访问硬件。公开头文件使用 C 类型及模块自有类型，HAL 句柄、寄存器和 MCU 宏留在 Platform Adapter。BSP 绑定板卡信息与硬件操作，System Core 调用通用板卡和时间接口，Application 使用 System Core 的公开接口。平台特有能力由具体接口按需表达，例如分别声明经典 CAN 或 CAN FD 的接口需求。板级能力由整机组合显式匹配。

由板端启动入口统一管理硬件初始化，由整机组合统一管理任务、周期和实例生命周期。增加任务、DMA 通道、中断或外设实例时，在对应配置中记录所有者、用途和资源预算。

CMake 根入口选择主机测试或具体板卡。板端在对应 `platform/<mcu>/firmware/CMakeLists.txt` 声明真实固件目标、显式源文件、板卡定义、CPU/FPU/ABI 选项及链接脚本，并接入 BSP、组件和机器人组合。板端配置或主机构建各自使用独立的输出目录。
