# Real-Time Digital Twin Telemetry System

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
│           Engine                 + SafeQueue)        │
│  Thread-safe producer-consumer queue                │
├─────────────────────────────────────────────────────┤
│  Layer 2: Network & Parsing   (TcpReceiver)         │
│  TCP receive, frame sync, CRC validation            │
├─────────────────────────────────────────────────────┤
│  Layer 1: Data Source         (mock_client)          │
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
| UI Framework | Qt 6 (Core, Network, Qml, Quick, Quick3D) |
| 3D Rendering | Qt Quick 3D |
| Build System | CMake ≥ 3.16 |
| Concurrency | std::mutex, std::condition_variable, QTimer |
| Protocol | Custom binary frame, XOR CRC-8 |
| Architecture | MVVM, Producer-Consumer |

## Build & Run

### Prerequisites
- Qt 6.5+ with Quick3D module
- CMake 3.16+
- C++17 compiler (MSVC 2019+ / GCC 10+ / Clang 12+)

### Build

```bash
cmake -B build -DCMAKE_PREFIX_PATH=<Qt_install_path>
cmake --build build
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
│   │   └── TelemetryViewModel.cpp # Coordinate transform + wheel integration
│   ├── qml/
│   │   └── RobotScene.qml      # Qt Quick 3D scene (AGV model + camera)
│   └── assets/models/          # CAD meshes (robot_body, mecanum_wheel)
└── docs/
    └── architecture.md         # Frozen architecture specification
```

## License

MIT License - see [LICENSE](LICENSE) for details.
