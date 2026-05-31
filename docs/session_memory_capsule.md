# Session Memory Capsule

## 当前系统状态
- 协议已升级：`AgvPacket` 已包含 `wheel_speeds[4]`，用于四个麦克纳姆轮的实时自转驱动。
- 并发架构已跑通：底层 TCP 接收数据后写入 `SafeQueue`，再由 `TelemetryViewModel` 消费并通过 `Q_PROPERTY` 暴露给 QML。
- 渲染管线已调整：已弃用 `.stl`，改为使用 Qt `balsam` 预处理后的 `.mesh` 二进制格式。
- Phase 5 已完成：QtQuick 3D 模型可见，车体位置、yaw 和轮子自转已接入遥测绑定。
- Pivot/camera 现象已完成审计；mock circular trajectory 属于输入数据行为，不作为 Phase 6 阻塞问题。

## 关键路径配置
- 模型资源位置：
  - `assets/models/robot_body.mesh`
  - `assets/models/mecanum_wheel.mesh`
- QRC 别名映射：
  - `qml/assets/models/robot_body.mesh`
  - `qml/assets/models/mecanum_wheel.mesh`
- QML 调用方式：
  - `RobotScene.qml` 使用显式 QRC URL 加载：`qrc:/UpperMonitor/qml/assets/models/xxx.mesh`
  - 资源最终应解析为：`:/UpperMonitor/qml/assets/models/xxx.mesh`
- CMake 资源策略：
  - 大模型不放入 `qt_add_qml_module(RESOURCES)`。
  - 使用 `qt_add_big_resources` 加载 `upper_monitor/UpperMonitorModels.qrc`，避免 MSVC 链接大资源对象时出现 `LNK1136`。

## Phase 5 关键修复记录
- 模型缩放比例：`robotRoot.scale = Qt.vector3d(0.001, 0.001, 0.001)`，统一执行 CAD mm 到场景 m 的转换。
- 材质参数：车体与轮子统一使用 `PrincipledMaterial { baseColor: "#444444"; metalness: 0.7; roughness: 0.3 }`。
- 背景与光照：`SceneEnvironment.clearColor = "#222222"`，保留 `DirectionalLight` 与 `PointLight`。
- 路径坑位：`loadFromModule("UpperMonitor", "RobotScene")` 下相对路径可能落到 QML 模块资源前缀，最终改为显式 `qrc:/UpperMonitor/qml/assets/models/...`。
- Pivot 处理：`robotRoot` 只表示机器人世界位姿；CAD mesh 的几何中心偏置由子节点反向平移处理，当前作为稳定结构冻结。
- 车体中心补偿：根据 STL 包围盒，车体 X/Z 中心约为 `164.09mm / 156.76mm`，用于消除 yaw 圆周运动。
- 机械补偿：保留 `113.12mm` 垂直偏移，用于 CAD 原点与物理安装关系补偿。

## RobotScene.qml 层级结构
- `robotRoot`
  - 负责全局 Position 与 Yaw。
  - `x/z` 由遥测位置映射到 QtQuick 3D 世界坐标。
  - `eulerRotation.y` 对应协议 `yaw`。
- Sub-Nodes
  - 负责局部安装偏移和局部执行机构动画。
  - 轮子节点保存 FL/FR/RL/RR 安装位置。
- Models
  - 只负责加载 `.mesh` 资源和材质。
  - Mesh 原点补偿放在 Model 层，不写入 `robotRoot`。

## 当前 Mechanical Offsets
- 全局缩放：`0.001`，CAD mm -> 场景 m。
- 车体垂直补偿：`113.12mm`。
- 车体 X/Z 几何中心补偿：`164.09mm / 156.76mm`。
- 轮子安装点：
  - FL: `[115.93, -108.58, -155.11]`
  - FR: `[115.93, -108.58, 155.11]`
  - RL: `[-115.93, -108.58, -155.11]`
  - RR: `[-115.93, -108.58, 155.11]`
- 轮子 mesh 中心补偿：`[9.77, 32.39, 32.39]`。

## 新会话读取建议
- 优先读取：
  - `include/protocol.h`
  - `upper_monitor/CMakeLists.txt`
  - `upper_monitor/qml/RobotScene.qml`
- 必要时再读取：
  - `upper_monitor/include/upper_monitor/TelemetryViewModel.h`
  - `upper_monitor/src/TelemetryViewModel.cpp`
  - `upper_monitor/UpperMonitorModels.qrc`

## Finalization Snapshot
- 当前阶段：Phase 6 - Finalization / Documentation / Stabilization。
- 系统分类：visualization-only digital twin。
- 控制闭环：不存在。
- 数据方向：`mock_client / lower device -> upper_monitor -> QML 3D scene`。
- Phase 5 已完成：TCP telemetry、Qt MVVM、QtQuick 3D、mesh 加载、yaw、位置和轮子动画均已接入。
- Pivot/camera 问题已归类为非关键架构问题：
  - `robotRoot` 是世界位姿和 yaw pivot。
  - mesh 原点偏移由子节点处理。
  - mock client 的圆形轨迹是输入数据本身，不是渲染错误。
  - camera 只影响观察方式，不改变 scene-space 轨迹。

## Final Data Flow
```text
mock_client / lower device
        |
        | TCP AgvPacket
        v
TcpReceiver
        |
        | parse + CRC validate
        v
DataController / SafeQueue
        |
        | tryPopPacket()
        v
TelemetryViewModel
        |
        | Q_PROPERTY
        v
RobotScene.qml
        |
        | binding
        v
QtQuick 3D scene
```

## Frozen Responsibility Map
- `include/protocol.h`: binary protocol layout and CRC helper.
- `mock_client/main.cpp`: test telemetry generation and TCP sending.
- `upper_monitor/TcpReceiver`: TCP receive, buffer, packet framing, CRC validation.
- `upper_monitor/DataController`: shared telemetry packet queue access.
- `upper_monitor/SafeQueue`: thread-safe queue mechanics.
- `upper_monitor/TelemetryViewModel`: telemetry state modeling and QML-facing properties.
- `upper_monitor/qml/RobotScene.qml`: rendering, scene graph, camera, mesh offsets, visual animation.

## Coordinate Freeze
- `sceneX = pos_x * 1000`
- `sceneZ = -pos_y * 1000`
- `robotRoot.x = sceneX * 0.001`
- `robotRoot.z = sceneZ * 0.001`
- `robotRoot.eulerRotation.y = yaw`
