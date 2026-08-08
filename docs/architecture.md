# Architecture Specification

## Final Architecture Freeze
- Final classification: visualization-only digital twin.
- Control loop: not present.
- Data direction: lower device or `mock_client` sends telemetry to upper monitor only.
- The upper monitor does not send command packets back to the lower device.

## Full Data Flow
```text
mock_client / lower device
        |
        | TCP binary telemetry packet
        v
TcpReceiver
        |
        | packet framing + CRC validation
        v
DataController
        |
        | SafeQueue<AgvPacket>
        v
TelemetryViewModel
        |
        | Q_PROPERTY state
        v
RobotScene.qml
        |
        | QtQuick 3D bindings
        v
3D Scene
```

## Industrial System Abstraction
- System type: real-time telemetry monitor and digital-twin visualization subsystem for a robot multimodal system.
- Primary field function: receive robot telemetry, maintain observable state, visualize position/motion/battery/wheel status, and prepare encoded camera data for network transport.
- Boundary: remote observation and data transport preparation only; no command/control loop, no servo action-group dispatch, and no playback subsystem.

## Extended Multimedia Data Flow
```text
CameraFrame
        |
        | raw frame metadata + pixels
        v
VideoEncoder
        |
        | H264/H265 structure-level encoded packet
        v
DataController
        |
        | SafeQueue<EncodedVideoPacket>
        v
network video send queue
```

## Industrial Capability Mapping
| Existing function | Industrial capability tag |
| --- | --- |
| `TcpReceiver` parser | stream ingestion |
| TCP sticky/half packet FSM | stream reassembly |
| CRC validation and resync | packet integrity and recovery |
| `SafeQueue` | backpressure handling |
| `TelemetryViewModel` | system state modeling |
| `DeviceStatusMonitor` | system lifecycle |
| `TelemetryStatsCollector` | system telemetry |
| `VideoEncoder` | edge media encoding |
| `SafeQueue<EncodedVideoPacket>` | media transport buffering |

## Industrial Uncertainty Dimensions
| Dimension | Project expression |
| --- | --- |
| Latency | 20Hz telemetry input, 16ms UI polling, encoded video waits in send queue |
| Packet loss | dropped frame and CRC counters; video packets carry sequence/frameId |
| Exception recovery | TCP resync, client reset, queue clear APIs |
| State transition | `FindHead -> CheckLength -> ValidateCrc`, device online/offline state |
| Resource bottleneck | packet queue length, max queue length, encoded payload size |

## Frozen Module Responsibilities
- `include/protocol.h`: owns packet layout, payload constants, CRC calculation, and packet factory.
- `mock_client`: owns test telemetry generation and TCP sending.
- `TcpReceiver`: owns networking, stream buffering, parsing, packet framing, and CRC validation.
- `DataController`: owns shared packet queue access.
- `SafeQueue`: owns thread-safe producer-consumer mechanics.
- `VideoEncoder`: owns lightweight camera-frame encode/decode boundary for media transport packets.
- `TelemetryViewModel`: owns telemetry state modeling and QML-facing properties.
- `RobotScene.qml`: owns rendering, camera, scene graph, mesh offsets, and visual animation.

## Layer Ownership
- networking: `TcpReceiver`
- parsing: `TcpReceiver`
- queue transfer: `DataController` + `SafeQueue`
- state modeling: `TelemetryViewModel`
- rendering: `RobotScene.qml`

## Final Coordinate Rules
- Protocol ground plane: `pos_x`, `pos_y`, `yaw`.
- QtQuick 3D ground plane: X-Z plane with Y-up.
- Mapping:
  - `pos_x` -> `sceneX` -> `robotRoot.x`
  - `pos_y` -> `sceneZ` with sign inversion -> `robotRoot.z`
  - `yaw` -> `robotRoot.eulerRotation.y`
- Unit conversion:
  - ViewModel: meters -> millimeters.
  - QML scene binding: millimeters -> meters through `0.001`.
  - CAD mesh assets: millimeters -> scene meters through `robotRoot.scale`.

## Final Scene Graph Rule
```text
robotRoot
├── visualModelOffsetNode
│   └── Model(robot_body.mesh)
├── wheelFl
├── wheelFr
├── wheelRl
└── wheelRr
```
- `robotRoot` owns world position and yaw pivot.
- `visualModelOffsetNode` owns body mesh origin compensation.
- Wheel nodes own local installation offsets and wheel spin.
- Model nodes only load mesh resources and materials.

## Known Limitations
- Mock data intentionally generates a circular trajectory:
  - `pos_x = cos(t) * 10`
  - `pos_y = sin(t) * 10`
- Circular robot motion under the mock client is expected behavior.
- Camera behavior affects perception only; it does not change telemetry state or scene-space trajectory.
- The current system does not validate physical feasibility of telemetry.

1. Data Protocol
- Format: Binary, 1-byte aligned (#pragma pack(push, 1))
- Structure:
  - Header: 0xAA, 0xBB (uint8_t x2)
  - DeviceID: uint8_t
  - DataLength: uint8_t
  - PosX, PosY, Yaw: float
  - BatteryLevel: float
  - CRC8: uint8_t

2. Component: Simulator
- Pure C++ TCP Client. No Qt.
- Loop frequency: 50ms.

3. Component: Ground Station
- Network layer: QTcpServer/QTcpSocket. Must isolate from UI thread.
- Data transfer: Must push parsed valid packets to a thread-safe queue.
- UI layer: Qt6 main thread pops from queue to update UI.

4. QML Coordinate and Unit Strategy
- Protocol position uses the AGV ground plane: `pos_x`, `pos_y`, `yaw`.
- QtQuick 3D uses Y-up coordinates, so the ground plane is X-Z.
- Axis mapping is explicit:
  - Protocol `pos_x` maps to QtQuick 3D world `x`.
  - Protocol `pos_y` maps to QtQuick 3D world `z`; sign adjustment is handled in the view model or QML boundary.
  - Protocol `yaw` maps to QtQuick 3D `eulerRotation.y` because QtQuick 3D is Y-up.
- Mapping rule:
  - Protocol `pos_x` -> QML world `x`.
  - Protocol `pos_y` -> QML world `z` with sign adjustment when needed by camera/front direction.
  - Protocol `yaw` -> QML `eulerRotation.y`.
- Scale rule:
  - CAD assets are exported in millimeters.
  - Runtime scene coordinates use meters.
  - QML applies `0.001` scale to convert mm to m.
  - Position values crossing the QML rendering boundary must be sanitized against NaN and then converted with `millimetersToMeters = 0.001`.
- Transform hierarchy:
  - `robotRoot` represents the robot world pose and yaw pivot.
  - Child mesh nodes hold CAD origin compensation and local actuator animation.
  - Wheel nodes use local rotation only; they do not affect global robot position.

5. Asset Pipeline
- CAD/STL source files are preprocessed by Qt `balsam` into QtQuick 3D `.mesh` binaries.
- Runtime model files:
  - `assets/models/robot_body.mesh`
  - `assets/models/mecanum_wheel.mesh`
- QRC policy:
  - Large `.mesh` files are loaded through `qt_add_big_resources`.
  - QRC file: `upper_monitor/UpperMonitorModels.qrc`.
  - Resource prefix: `/UpperMonitor/qml/assets/models`.
- QML standard loading path:
  - `qrc:/UpperMonitor/qml/assets/models/robot_body.mesh`
  - `qrc:/UpperMonitor/qml/assets/models/mecanum_wheel.mesh`
- Avoid relative model URLs in QML modules loaded with `loadFromModule`, because module resource prefixes can differ from the model resource prefix.
