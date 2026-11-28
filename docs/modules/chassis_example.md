# 双板四轮底盘示例

`f407-chassis-debug` 与 `dmmc02-chassis-debug` 继承 CAN 台架入口。运行 `cmake --preset <preset>`、`cmake --build --preset <preset>`。默认静默监听 CAN。主动发送构建使用独立目录和 `-DRMEC_CAN_BENCH_ACTIVE=ON`。Board C 烧录前须根据实际 HEX 地址范围完成涉及扇区的备份门禁。

静态 Message Center 存放带接收时间的最新 Robot Command，由同一 RTOS 任务完成发布和读取。示例输入使用调试器邮箱 `rmec_remote_input`。暂停 CPU 后填满 `bytes`，置 `pending=1`，再恢复。前 18 字节按 Board C 官方固定参考 `59d12b1adcd321dbf1f9e9166aef5eb95ab657bf` 的 `20.standard_robot/application/remote_control.c` 解码。末尾两字节是本例附加的 CRC-16/IBM-3740，小端。实物接收机串口适配仍待现场确认。合成前进帧为 `00 a4 34 00 01 58 00 00 00 00 00 00 00 00 00 00 00 00 ba 13`。该向量可用于静默镜像观察 `target_rpm`。

几何假设为 X 型麦克纳姆轮，X 向前、Y 向左、逆时针为正，轮序为左前、右前、左后、右后，对应电机 ID 1–4。假设轮半径 50 mm、半轴距 180 mm、半轮距 160 mm、减速比 19:1，电机转向因子为 `+ - + -`。运动学对四路同比限幅至 300 电机 rpm。右拨杆值 1 允许 Robot Command。主动控制还要求人工使能和四路新鲜电机反馈。

`rmec_chassis_diag` 保存遥控及四路电机的状态和最近 16 次状态转换。事件 0 源为遥控，1–4 对应电机 ID。遥控 100 ms 无有效命令时目标归零。任一电机反馈超时或遥控失联撤销使能。恢复后显式重新使能。

Host CTest 66/66。两板静默和主动 Debug 4/4 构建。现场待确认输入接线与协议、隔离 CAN 台架、轮序与实际电机转向，再验证运动和失联停车。
