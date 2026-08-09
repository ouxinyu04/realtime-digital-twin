# 简历项目描述

## 推荐版本

基于 C++17、Linux epoll 与 Qt 6/Qt Quick 3D 实现多机器人遥测数字孪生 MVP。设计 V1/V2 机器人上行协议及服务端到 Qt 的 Online/Telemetry/Offline 长度前缀二进制协议，完成显式小端序编解码、校验、半包/粘包与噪声重同步。Linux 服务端采用单线程非阻塞 epoll，同时管理多台机器人连接，并为每个连接维护独立流式解析器与 robot_id 绑定；支持重复在线 ID 拒绝、单机离线/重连和状态快照。服务端通过单 viewer 连接的发送缓冲处理部分发送与 EAGAIN；Windows Qt 客户端在主线程使用 QTcpSocket 事件驱动接收，按 robot_id 维护状态并以 Qt Quick 3D 展示三台机器人。使用 GoogleTest、QtTest、CTest、ASan 和真实 TCP 集成测试验证协议、三机并发、断线状态及端口释放。

## 面试事实边界

- “多连接”仅指机器人上行；viewer 第一版只支持一个。
- 每机器人连接有独立 `StreamParser`；viewer 有一个非阻塞发送缓冲。
- Linux 服务端是单线程 epoll，不是每连接一线程。
- Qt 使用主线程 `QTcpSocket` 事件驱动，不是网络工作线程。
- `SafeQueue` 属于遗留 Qt 直连模块，不参与最终 viewer 主链路。
- 不声称已实现 ROS2、数据库化遥测主链路、多 viewer 广播或控制命令。

## 可量化验证

- Ubuntu：18 项 CTest，包含协议和真实 TCP 服务端集成测试。
- Windows：7 个 CTest 测试目标，包含 Qt 网络与三机器人模型测试。
- ASan 覆盖 Ubuntu 全量测试。
- 实机联调覆盖三模拟器、单机离线、其他机器人继续更新、服务端重启、Qt 自动重连和端口立即重绑。
