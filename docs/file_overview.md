# File Overview

## Final Responsibility Summary
- System type: visualization-only digital twin.
- Control loop: not present.
- networking: `upper_monitor/src/TcpReceiver.cpp`
- parsing: `upper_monitor/src/TcpReceiver.cpp`
- packet queue: `upper_monitor/src/DataController.cpp` and `upper_monitor/include/upper_monitor/SafeQueue.h`
- state modeling: `upper_monitor/src/TelemetryViewModel.cpp`
- rendering: `upper_monitor/qml/RobotScene.qml`
- test telemetry generation: `mock_client/main.cpp`

## Major Folder Responsibilities
- `docs`: architecture, task status, finalization notes, maintenance memory.
- `include`: shared protocol definitions.
- `mock_client`: pure C++ telemetry simulator.
- `upper_monitor`: Qt upper-monitor application.
- `upper_monitor/include/upper_monitor`: application class interfaces.
- `upper_monitor/src`: application implementations.
- `upper_monitor/qml`: QtQuick 3D rendering layer.
- `assets/models`: runtime mesh assets.

## Phase 1-2
- `include/protocol.h`: AGV binary packet definition, payload length constants, CRC8 helper, packet factory.
- `mock_client/main.cpp`: Pure C++ TCP client, sends simulated AGV packets every 50ms.
- `CMakeLists.txt`: Root CMake entry, builds Mock Client and Upper Monitor.

## Phase 3
- `upper_monitor/CMakeLists.txt`: Qt6 Core/Network target definition.
- `upper_monitor/include/upper_monitor/TcpReceiver.h`: QTcpServer/QTcpSocket receiver interface and packet signals.
- `upper_monitor/src/TcpReceiver.cpp`: TCP byte-stream buffer, packet state machine, CRC validation.
- `upper_monitor/src/main.cpp`: Console entry for current Upper Monitor network verification.

## Phase 4
- `upper_monitor/include/upper_monitor/SafeQueue.h`: Thread-safe queue template using std::queue, std::mutex, std::condition_variable.
- `upper_monitor/include/upper_monitor/DataController.h`: Singleton interface for shared AGV packet queue.
- `upper_monitor/src/DataController.cpp`: DataController singleton and queue operations.

## Phase 5
- `upper_monitor/include/upper_monitor/TelemetryViewModel.h`: Q_PROPERTY backend for QtQuick telemetry binding.
- `upper_monitor/src/TelemetryViewModel.cpp`: Queue draining, coordinate conversion, yaw binding, wheel rotation integration.
- `upper_monitor/qml/RobotScene.qml`: QtQuick 3D scene, robot root node, `.mesh` body and wheel model placement.
- `upper_monitor/UpperMonitorModels.qrc`: QRC mapping for large `.mesh` resources under `:/UpperMonitor/qml/assets/models/`.
- `assets/models/robot_body.mesh`: Balsam-processed robot chassis mesh.
- `assets/models/mecanum_wheel.mesh`: Balsam-processed wheel mesh instanced four times by the digital twin scene.
- `docs/session_memory_capsule.md`: New-session memory capsule for Phase 5 debugging context.
