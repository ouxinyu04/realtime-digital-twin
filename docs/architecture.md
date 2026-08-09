# 最终架构

## 总览

```mermaid
flowchart LR
    R1[robot_simulator 1] -->|V2 TCP 9100| S[telemetry_server]
    R2[robot_simulator 2] -->|V2 TCP 9100| S
    R3[robot_simulator 3] -->|V2 TCP 9100| S
    S -->|viewer V1 TCP 9200| V[ViewerClient]
    V --> P[ServerStreamParser]
    P --> M[RobotListModel]
    M --> Q[Repeater3D]
    Q --> E[RobotEntity × 3]
```

## Linux 服务端

`telemetry_server` 是单进程、单线程、非阻塞 `epoll` 服务端：

- 机器人端口默认 `9100`，viewer 端口默认 `9200`。
- 每个机器人连接拥有独立 `StreamParser` 和 `optional<robot_id>`。
- 首个合法帧绑定 Socket 与机器人 ID。
- 同连接切换 ID 会被断开。
- 重复在线 ID 拒绝新连接，保留旧连接。
- `RobotState` 保留最新遥测与 `online`，断开时只修改对应机器人。
- viewer 晚连接时收到所有在线机器人的 Online + 最新 Telemetry 快照。

第一版仅支持一个 viewer。其非阻塞发送状态为：

```text
enqueue message
  → append send_buffer
  → send remaining bytes
      ├─ partial: advance bytes_sent
      ├─ EAGAIN: enable EPOLLOUT
      └─ complete: clear buffer and disable EPOLLOUT
```

`UniqueFd` 负责 Socket 与 epoll fd 的 RAII 释放；`SO_REUSEADDR` 支持服务端停止后立即重绑。

## Windows Qt

`ViewerClient`、`RobotListModel` 和 QML 均运行在 Qt 主线程事件循环：

- `QTcpSocket` 主动连接 Ubuntu `9200`。
- 局域网连接使用 `QNetworkProxy::NoProxy`。
- `readyRead` 数据交给纯 C++ `ServerStreamParser`。
- Online、Telemetry、Offline 通过信号更新 `RobotListModel`。
- Socket 断开时重置解析器、全部机器人离线，并每秒重连。
- 模型按 `robot_id` 查找或新增行，离线不删除最后遥测。
- QML 用固定 `Repeater3D` 创建 `RobotEntity`，避免实时遥测触发 3D 对象重建。

最终 viewer 主链路没有 `QThread`、`std::thread` 或线程安全队列。

## 状态语义

```text
ViewerClient.connected  = Windows 与 Linux 服务端的 TCP 状态
RobotListModel.online   = 某台机器人的在线状态
```

两者不能混用。服务端断开时 Qt 将所有机器人离线；单台机器人 Offline 只修改该 ID。

## 遗留兼容模块

仓库仍保留旧 `TcpReceiver → DataController/SafeQueue → TelemetryViewModel` 单机器人链路，以及统计、历史、告警模块。当前 `main.cpp` 不再调用 `TcpReceiver::startListen()`，因此这些模块不属于最终三机器人跨平台主链路。

不能将最终实现描述为多线程服务端、每机器人一线程、Qt 网络工作线程或多 viewer 广播。
