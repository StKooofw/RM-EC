# Components

首个模块落地时建立对应目录。`drivers/` 用于跨板驱动，`algorithms/` 用于可独立执行的算法，`communication/` 用于协议编解码和会话，`system/` 用于通用系统服务，`utilities/` 用于共享工具函数。

组件通过公开 C 接口与平台解耦。新模块同时说明接口契约和主机测试入口。见 [模块接口](../docs/modules/interface.md)。
