# Real-Time Digital Twin Telemetry System

## Industrial System Type

机器人多模态系统的实时遥测监控与数字孪生可视化子系统。

落地功能边界：
- 机器人本体或模拟数据源的遥测通过 TCP 二进制流进入上位机。
- 空间位置、移动姿态、电量、轮速等遥测映射为数字孪生显示状态。
- 相机帧通过 `VideoEncoder` 进行 H264/H265 结构级编码模拟，进入网络发送队列。
- 视频链路只补全 Camera -> encode -> send queue，不包含播放、推流服务或控制闭环。
- 当前版本是监控系统，不向机器人下发舵机、动作组或运动控制命令。

面试表达建议：
> 这个项目可以作为机器人多模态系统的上位机监控子系统。机器人端负责产生位置、电量、轮速、相机帧等数据，上位机负责接收 TCP 遥测流、完成粘包/半包处理和 CRC 校验，再把合法数据转换为状态模型，最终通过 Qt Quick 3D 实时显示机器人位置、朝向和运行状态。当前版本强调“远程观察与状态可视化”，不是闭环控制系统。

## Industrial Capability Tags

| Existing Function | Industrial Capability Tag |
| --- | --- |
| TCP binary parser | stream ingestion |
| Sticky/half packet state machine | stream reassembly |
| CRC validation and resync | packet integrity and recovery |
| SafeQueue producer-consumer model | backpressure handling |
| TelemetryViewModel state boundary | system state modeling |
| DeviceStatusMonitor | system lifecycle |
| TelemetryStatsCollector | system telemetry |
| VideoEncoder | edge media encoding |
| Encoded video send queue | media transport buffering |

## Industrial Uncertainty Dimensions

| Dimension | Current Expression |
| --- | --- |
| 延迟 | 20Hz 输入、UI 定时批量消费、视频包先进入发送队列 |
| 丢包 | CRC 错误计数、dropped frame 统计、视频包可按队列长度观测堆积 |
| 异常恢复 | TCP resync、客户端断开后重置连接、编码包保留 sequence/frameId |
| 状态机切换 | TcpReceiver: FindHead -> CheckLength -> ValidateCrc |
| 资源瓶颈 | SafeQueue 长度、max queue length、视频 payload 大小 |

基于 Qt6 / Qt Quick 3D 的工业设备数字孪生上位机，实现从二进制协议解析到 3D 实时渲染的完整数据管线。

## Architecture

```
┌─────────────────────────────────────────────────────┐
│  Layer 5: 3D Rendering        (RobotScene.qml)      │
│  Qt Quick 3D scene graph, camera, animation         │
├─────────────────────────────────────────────────────┤
│  Layer 4: State Modeling      (TelemetryViewModel)  │
│  Q_PROPERTY → single source of truth for QML        │
├─────────────────────────────────────────────────────┤
│  Layer 3: Concurrency         (DataController       │
│           Engine                 + SafeQueue)       │
│  Thread-safe producer-consumer queue                │
├─────────────────────────────────────────────────────┤
│  Layer 2: Network & Parsing   (TcpReceiver)         │
│  TCP receive, frame sync, CRC validation            │
├─────────────────────────────────────────────────────┤
│  Layer 1: Data Source         (mock_client)         │
│  Binary telemetry generation at 20 Hz               │
└─────────────────────────────────────────────────────┘
```

**Data Flow:**

```
mock_client ──TCP──→ TcpReceiver ──push──→ SafeQueue ──tryPop──→ TelemetryViewModel ──→ RobotScene.qml
  (pure C++)          (state machine)      (mutex+cv)           (MVVM, 60 FPS poll)     (QtQuick 3D)
```

## Technical Highlights

### Binary Protocol State Machine
- 37-byte fixed-frame protocol with `0xAA 0xBB` header, XOR CRC-8 validation
- Three-state FSM (FindHead → CheckLength → ValidateCrc) handles TCP sticky packets, half-packets, and noise

### Thread-Safe Telemetry Pipeline
- `SafeQueue<T>` with `std::mutex` + `std::condition_variable`, RAII lock management
- Producer (TcpReceiver) and consumer (ViewModel) fully decoupled via queue
- Batch drain strategy: consumer empties queue per tick, single UI update per frame

### Runtime Observability
- Frame counters: received frames, dropped frames, CRC errors, and resync count
- Per-second telemetry stats: throughput, error rate, CRC error rate, queue length, and max queue length
- Qt message logging plus SQLite persistence for telemetry history and stats snapshots

### Protocol Verification
- Mock TCP client supports `normal`, `sticky`, `half`, `error`, and `mixed` send modes
- CTest/QtTest coverage for normal packets, sticky packets, half packets, and CRC-error resync

### MVVM Architecture
- `TelemetryViewModel` exposes 8 `Q_PROPERTY` values with a shared `NOTIFY` signal
- Coordinate transformation: protocol meters → CAD millimeters, Y-up axis mapping
- Wheel rotation angle integration from angular velocity (rad/s → deg)

### Qt Quick 3D Digital Twin
- Scene graph hierarchy: robot root node → body mesh + 4 independently rotating mecanum wheels
- CAD model pipeline: SolidWorks → STL → Qt balsam → .mesh binary
- Third-person camera tracking with fixed offset

## Tech Stack

| Component | Technology |
|-----------|-----------|
| Language | C++17 |
| UI Framework | Qt 6 (Core, Network, Qml, Quick, Quick3D, Sql, Test) |
| 3D Rendering | Qt Quick 3D |
| Build System | CMake ≥ 3.16 |
| Concurrency | std::mutex, std::condition_variable, QTimer |
| Protocol | Custom binary frame, XOR CRC-8 |
| Architecture | MVVM, Producer-Consumer, Observability |

## Build & Run

### Prerequisites
- Qt 6.5+ with Quick3D module
- CMake 3.16+
- C++17 compiler (MSVC 2019+ / GCC 10+ / Clang 12+)

### Build

```bash
cmake -B build -DCMAKE_PREFIX_PATH=<Qt_install_path>
cmake --build build
ctest --test-dir build
```

### Run

```bash
# Terminal 1: Start the mock client (generates telemetry at 20 Hz)
./build/agv_mock_client [host] [port] [device_id]

# Terminal 2: Start the upper monitor (digital twin UI)
./build/upper_monitor/UpperMonitor
```

Default: `127.0.0.1:9000`, device_id = 1

## Project Structure

```
├── include/
│   └── protocol.h              # Binary protocol definition (37-byte frame, CRC-8)
├── mock_client/
│   └── main.cpp                # Pure C++ TCP telemetry simulator (20 Hz)
├── upper_monitor/
│   ├── include/upper_monitor/
│   │   ├── TcpReceiver.h       # TCP receiver + packet parser
│   │   ├── SafeQueue.h         # Thread-safe queue (mutex + cv)
│   │   ├── DataController.h    # Singleton queue facade
│   │   └── TelemetryViewModel.h# MVVM view model (8 Q_PROPERTYs)
│   ├── src/
│   │   ├── main.cpp            # Qt application entry point
│   │   ├── TcpReceiver.cpp     # State machine: FindHead → CheckLength → ValidateCrc
│   │   ├── DataController.cpp  # Singleton implementation
│   │   ├── TelemetryStatsCollector.cpp # Throughput/error-rate/queue stats
│   │   └── TelemetryViewModel.cpp # Coordinate transform + wheel integration
│   ├── tests/
│   │   └── TcpReceiverTests.cpp # QtTest protocol parser tests
│   ├── qml/
│   │   └── RobotScene.qml      # Qt Quick 3D scene (AGV model + camera)
│   └── assets/models/          # CAD meshes (robot_body, mecanum_wheel)
└── docs/
    ├── architecture.md         # Frozen architecture specification
    └── 03-Qt状态模型与QML手把手教程.md # State model to QML walkthrough
```

## Acknowledgment

This project is a fork of [RoboticUserInterface](https://github.com/ADrownFish/RoboticUserInterface) by [ADrownFish](https://github.com/ADrownFish), originally licensed under the MIT License. The digital twin upper monitor (`upper_monitor/`) is an independent module built on top of the original framework's concepts.

## License

MIT License - see [LICENSE](LICENSE) for details.
