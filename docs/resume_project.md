# 简历项目描述

## 推荐版本

基于 C++17、Linux epoll 与 Qt 6/Qt Quick 3D 实现多机器人遥测数字孪生 MVP。设计 V1/V2 机器人上行协议及服务端到 viewer 的 Online/Telemetry/Offline 长度前缀二进制协议，完成显式小端序编解码、校验、半包/粘包与噪声重同步。Linux 服务端采用单线程非阻塞 epoll，同时管理多台机器人和最多 8 个 viewer，为每个连接维护独立解析器或发送缓冲；Windows Qt 客户端按 robot_id 维护状态并展示三台机器人。增加 ROS 2 网关，将既有 TCP viewer 协议转换为自定义遥测与在线状态 Topic，并提供状态查询 Service、参数化 launch、断线重连及 rosbag2 录制回放。使用 GoogleTest、QtTest、CTest、ASan 和真实 TCP/ROS 2 闭环验证协议、多 viewer、三机接入、离线与重新上线。

## 面试事实边界

- “多连接”同时包含机器人上行和 viewer；viewer 上限为 8 个。
- 每机器人连接有独立 `StreamParser`；每个 viewer 有独立非阻塞发送缓冲。
- Linux 服务端是单线程 epoll，不是每连接一线程。
- Qt 使用主线程 `QTcpSocket` 事件驱动，不是网络工作线程。
- `SafeQueue` 属于遗留 Qt 直连模块，不参与最终 viewer 主链路。
- ROS 2 仅覆盖消息、Topic、Service、参数、launch、重连及 rosbag2 集成；不声称已实现 Action、导航、SLAM、控制、驱动、RTOS 或真实硬件接入。

## 可量化验证

- Ubuntu：18 项 CTest，包含协议和真实 TCP 服务端集成测试。
- Windows：7 个 CTest 测试目标，包含 Qt 网络与三机器人模型测试。
- ROS 2：2 项测试，并通过自动脚本验证 Topic、Service、机器人离线/重新上线及 rosbag2 录制回放。
- ASan 覆盖 Ubuntu 全量测试。
- 实机联调覆盖三模拟器、单机离线、其他机器人继续更新、服务端重启、Qt 自动重连和端口立即重绑。
