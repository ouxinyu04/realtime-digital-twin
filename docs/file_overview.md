# 最终目录结构

| 路径 | 职责 |
|---|---|
| `telemetry_core/include/telemetry_core/telemetry_data.h` | 跨平台遥测数据模型 |
| `telemetry_core/*/wire_protocol.*` | 机器人上行 V1/V2 编解码 |
| `telemetry_core/*/stream_parser.*` | 上行半包、粘包与重同步 |
| `telemetry_core/*/server_protocol.*` | viewer V1 消息编解码 |
| `telemetry_core/*/server_stream_parser.*` | viewer TCP 流解析 |
| `telemetry_core/tests/` | 协议和解析器 GoogleTest |
| `telemetry_server/include/` | RAII fd、连接与机器人状态结构 |
| `telemetry_server/src/` | 单线程 epoll 服务端与入口 |
| `telemetry_server/tests/` | 真实子进程/TCP 集成测试 |
| `mock_client/main.cpp` | V2 模拟器及 normal/half/sticky/error/mixed 模式 |
| `upper_monitor/*/ViewerClient.*` | Qt 主动连接、重连和消息分发 |
| `upper_monitor/*/RobotListModel.*` | 按 robot_id 管理状态 |
| `upper_monitor/qml/RobotScene.qml` | Quick 3D 场景与 Repeater3D |
| `upper_monitor/qml/RobotEntity.qml` | 单机器人 3D 委托 |
| `upper_monitor/tests/Stage10Tests.cpp` | Qt 网络与模型测试 |
| `config/upper_monitor.json` | viewerHost、viewerPort 和遗留配置 |
| `docs/` | 架构、协议、交付与简历材料 |

## 运行目标

| CMake 目标 | 平台 | 作用 |
|---|---|---|
| `telemetry_core` | 跨平台 | 纯 C++17 静态库 |
| `telemetry_server` | Linux | 机器人接入与 viewer 转发 |
| `robot_simulator` | 跨平台 | 机器人遥测模拟 |
| `upper_monitor` | Windows/Qt | 三机器人数字孪生客户端 |

`include/protocol.h`、`TcpReceiver`、`SafeQueue` 和 `TelemetryViewModel` 属于旧 Qt 直连兼容代码，不是最终 viewer 主链路。
