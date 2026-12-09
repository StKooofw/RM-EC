# Robots

本目录保存参考机器人和台架的装配。[双板应用模板](starter/README.md)提供单任务起点和双任务 Topic/Daemon 示例。现有[双板轮式参考应用](wheeled/README.md)给出设备配置、任务入口和 Board C / DM-MC02 的构建命令。

应用开发者负责本车型的机构、组件实例、电机分配、参数、任务所有权及状态机。装配通过公开接口连接应用与板级端口，复用框架的生命周期、任务、状态和安全服务。[框架职责](../docs/architecture/framework-target.md#框架与机器人应用的职责) · [应用验收](../docs/architecture/roadmap.md#应用框架验收)
