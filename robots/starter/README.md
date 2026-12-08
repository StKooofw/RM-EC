# 双板应用模板

模板通过 System Core 的 `rmec_system_application_t` 注册一个静态 FreeRTOS 任务。任务每隔 100 ms 将实际调度 tick 发布到公共 Topic，读取新消息并更新 `rmec_starter_observed_tick`。同一任务拥有 Topic 和订阅游标。要加入第二个任务，请使用 `rmec_topic_rtos.h` 的同步接口。

## 构建与观察

从仓库根目录执行。先按[工程入口](../../README.md)准备对应板卡 SDK 和 FreeRTOS。使用不同构建目录保存参考应用和新应用的产物。

```powershell
cmake --preset f407-rtos-debug -B out/build/f407-starter-debug "-DRMEC_APPLICATION_SOURCE=robots/starter/application.c"
cmake --build out/build/f407-starter-debug

cmake --preset dmmc02-rtos-debug -B out/build/dmmc02-starter-debug "-DRMEC_APPLICATION_SOURCE=robots/starter/application.c"
cmake --build out/build/dmmc02-starter-debug
```

Release 使用 `f407-rtos-release` 和 `dmmc02-rtos-release`，并选择独立的 Release 构建目录。Board C 固件目标为 `rmec_board_c_rtos_application`，DM-MC02 固件目标为 `rmec_dmmc02_rtos_application`。各目标生成 ELF、MAP、HEX 和 System Core 依赖检查结果。链接后通过工具链随附的 Arm GDB 模拟器执行固件入口，验证板端启动函数收到应用描述符。

连接板卡后，按[双板验收流程](../../docs/development/dual-board-validation.md)执行。用 ELF 的 Debug 符号查看 `rmec_starter_observed_tick`。在前后两次暂停时读取该值，中间让调度器自由运行约 1 秒。用 `(uint32_t)(after - before)` 计算无符号前向差值，回绕时算法相同。按实际运行窗口核对增量，双板时基均为每毫秒 1 tick，允许至多一个 100 ms 发布周期的采样误差和已记录的计时误差。记录板卡、源码 SHA、固件哈希、运行窗口和两次读数。MC02 写入按 Issue #18 准入。

## 创建新应用

1. 复制 `application.c` 到自己的应用目录，保留 `rmec_application` 描述符，替换任务名称、周期和任务代码。创建函数负责静态分配并返回任务创建结果。
2. 在自己的配置命令中填写 `RMEC_APPLICATION_SOURCE`。应用可置于框架仓库外，此时填写源码绝对路径。用 `-B` 指定独立构建目录。System Core 检查会从实际链接输入识别应用对象，并检查运行时对应用符号的依赖。
3. 从[接口文档](../../docs/modules/interface.md)和[移植指南](../../docs/development/porting.md)选择所需组件。应用声明设备配置、任务所有权、失效行为和恢复策略，板卡提供实际资源绑定。使用新外设时，为对应固件补充源码、库和资源配置。
4. 保存新应用的构建命令、产物摘要、任务运行结果及所用公共接口。用独立的参考应用构建记录核对共用组件和板卡适配。
