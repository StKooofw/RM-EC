# STM32F407 Platform

开发板 C 使用 F407 平台。真实板端工程从 `firmware/CMakeLists.txt` 接入，负责 MCU 配置、时钟、启动、链接布局、CMSIS 和 HAL。板级资源归 `bsp/board_c/`。导入前按 [板卡资料清单](../../docs/hardware/board_c.md) 核对工程来源。
