# Agents Guide

## Final System Classification
- System type: visualization-only digital twin.
- Control loop: not present.
- Data direction: lower device or mock client sends telemetry to upper monitor only.
- The upper monitor does not send motion commands back to the lower device.

## Architecture Freeze
- Current phase: Phase 6 - Finalization / Documentation / Stabilization.
- Phase 5 UI and digital twin work is completed.
- Networking, parsing, state modeling, and rendering responsibilities are frozen.
- Do not add bidirectional control, protocol commands, or UI command dispatch unless a future phase explicitly reopens architecture.

## Required Data Flow
```text
mock_client / lower device
        |
        | TCP binary telemetry
        v
TcpReceiver
        |
        | parsed AgvPacket
        v
DataController / SafeQueue
        |
        | latest valid packet
        v
TelemetryViewModel
        |
        | Q_PROPERTY telemetry state
        v
RobotScene.qml
        |
        | QtQuick 3D bindings
        v
3D digital twin scene
```

## Module Boundary Rules
- `mock_client`: generates test telemetry; no Qt dependency.
- `TcpReceiver`: owns TCP listening, byte-stream buffering, packet framing, CRC validation.
- `DataController`: owns cross-layer packet queue access.
- `SafeQueue`: owns thread-safe producer-consumer storage.
- `TelemetryViewModel`: owns UI-facing state conversion and Q_PROPERTY exposure.
- `RobotScene.qml`: owns rendering, camera, scene graph, model placement, and animation bindings.
- `assets/models`: stores runtime mesh assets only.
- `docs`: stores architecture, phase status, and maintenance memory.

## Motion Correctness Notes
- Robot world motion is telemetry-driven.
- Mock telemetry intentionally uses a circular trajectory:
  - `pos_x = cos(t) * 10`
  - `pos_y = sin(t) * 10`
- Circular motion in the scene is expected when using the mock client.
- Pivot and camera investigations are classified as non-critical for final architecture.

## Maintenance Rules
- Do not modify telemetry protocol during finalization.
- Do not move responsibilities across layers.
- Do not add local simulation of `x`, `z`, or `yaw` in QML.
- Do not use UI input as lower-device control without a new architecture phase.
