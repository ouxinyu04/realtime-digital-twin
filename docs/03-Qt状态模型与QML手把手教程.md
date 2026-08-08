# Qt 状态模型与 QML 手把手教程

## 目标定位

这个项目当前最适合这样理解：

它是机器人多模态系统的上位机监控子系统。机器人端或 `mock_client` 只负责发送遥测数据；上位机负责接收、解析、缓冲、建模和展示。当前版本只做“远程观察”，不做“远程控制”。

面试时可以这样说：

> 我做的是一个机器人实时遥测监控与数字孪生可视化系统。下位机或模拟器通过 TCP 按二进制协议上报位置、朝向、电量、轮速等数据。上位机处理 TCP 粘包/半包、CRC 校验和重同步，再通过线程安全队列交给状态模型。状态模型把协议字段转换成 QML 可绑定属性，最后由 Qt Quick 3D 显示机器人的空间位置、运动状态和基础运行指标。

## 先掌握一条主线

不要一开始就把 Qt 全部学完。先只看这条链路：

```text
AgvPacket
    -> DataController / SafeQueue
    -> TelemetryViewModel::consumePackets()
    -> TelemetryViewModel::applyPacket()
    -> Q_PROPERTY
    -> main.cpp setContextProperty("telemetry", &telemetry)
    -> RobotScene.qml 绑定 telemetry.sceneX / telemetry.sceneZ / telemetry.yaw
    -> robotRoot 的 x / z / eulerRotation.y 改变
```

这条链路就是“实物数据如何变成本机画面”的最短路径。

## 第一步：打开 Qt Creator 后看哪里

打开项目后，按这个顺序看文件：

1. `include/protocol.h`
   看 `agv_protocol::AgvPacket`。它定义了一个合法遥测包里有哪些字段。

2. `upper_monitor/src/TcpReceiver.cpp`
   看 `onReadyRead()` 和 `parseBuffer()`。这里负责从 TCP 字节流中拼出合法包。

3. `upper_monitor/include/upper_monitor/DataController.h`
   看 `pushPacket()` / `tryPopPacket()`。这里是网络层和 UI 层之间的缓冲区。

4. `upper_monitor/include/upper_monitor/TelemetryViewModel.h`
   看 `Q_PROPERTY`。这些属性就是 QML 能读取的状态。

5. `upper_monitor/src/TelemetryViewModel.cpp`
   看 `consumePackets()` 和 `applyPacket()`。这是最关键的状态转换点。

6. `upper_monitor/src/main.cpp`
   看 `engine.rootContext()->setContextProperty("telemetry", &telemetry);`。这句把 C++ 对象交给 QML。

7. `upper_monitor/qml/RobotScene.qml`
   看 `robotRoot` 的 `x`、`z`、`eulerRotation.y`。这些值绑定了 `telemetry` 的属性。

## 第二步：理解 `TelemetryViewModel`

`TelemetryViewModel` 是“状态模型层”。

它不负责收 TCP，也不负责画 3D 模型。它只做一件事：把已经解析好的 `AgvPacket` 变成界面可直接使用的状态。

例如：

```cpp
sceneX_ = packet.pos_x * 1000.0F;
sceneZ_ = -packet.pos_y * 1000.0F;
yaw_ = packet.yaw;
batteryLevel_ = packet.battery_level;
```

这里的意思是：

- `packet.pos_x` 是协议里的位置数据，单位按米理解。
- `sceneX_` 是给 QML 使用的位置数据，先转换成毫米。
- `packet.pos_y` 映射到 Qt Quick 3D 的 Z 轴，因为 Qt Quick 3D 的地面平面是 X-Z。
- `yaw_` 是机器人绕竖直方向的偏航角，用来控制模型朝向。

`applyPacket()` 的含义就是：把一个遥测包应用到当前界面状态上。

## 第三步：理解 `Q_PROPERTY`

`Q_PROPERTY` 是 Qt 的属性声明机制。

例如：

```cpp
Q_PROPERTY(float sceneX READ sceneX NOTIFY telemetryChanged)
```

它表达三件事：

- `sceneX` 是一个 QML 可以读取的属性名。
- QML 读取 `telemetry.sceneX` 时，实际调用 C++ 的 `sceneX()` 函数。
- 当 C++ 发出 `telemetryChanged()` 信号时，QML 知道相关绑定需要重新计算。

所以 `Q_PROPERTY` 的作用不是存数据，而是把 C++ 的 getter、信号和 QML 属性系统连起来。

## 第四步：理解“通知 QML”

QML 的绑定是自动响应式的。

`RobotScene.qml` 里有类似这样的绑定：

```qml
x: root.sceneXInMillimeters() * root.millimetersToMeters
z: root.sceneZInMillimeters() * root.millimetersToMeters
eulerRotation.y: root.safeYaw()
```

这些表达式依赖 `telemetry.sceneX`、`telemetry.sceneZ`、`telemetry.yaw`。

当 C++ 执行：

```cpp
emit telemetryChanged();
```

QML 会重新读取对应属性，于是 `robotRoot.x`、`robotRoot.z`、`robotRoot.eulerRotation.y` 自动更新。你不用手动调用“刷新界面”。

## 第五步：理解 `main.cpp` 为什么重要

`upper_monitor/src/main.cpp` 里这句是 C++ 和 QML 的连接点：

```cpp
engine.rootContext()->setContextProperty("telemetry", &telemetry);
```

它的意思是：把 C++ 对象 `telemetry` 放进 QML 的全局上下文里，并且在 QML 里也叫 `telemetry`。

所以 QML 才能写：

```qml
telemetry.sceneX
telemetry.sceneZ
telemetry.yaw
telemetry.batteryLevel
```

没有这一步，QML 不知道 `TelemetryViewModel` 的存在。

## 第六步：理解 `QTimer`

`TelemetryViewModel` 构造函数里有：

```cpp
connect(timer_, &QTimer::timeout, this, &TelemetryViewModel::consumePackets);
timer_->start(16);
```

意思是：Qt 事件循环大约每 16 毫秒触发一次 `timeout`，然后调用 `consumePackets()`。

注意这里是 16 毫秒，不是 60 毫秒。

```text
1000ms / 16ms = 62.5 次/秒
```

所以它约等于每秒 60 次。这个频率接近常见 UI 的 60 FPS。

这里消费的是项目自己的 `SafeQueue<AgvPacket>`，不是 Qt 内部事件队列。Qt 事件队列只负责定时器、socket 信号、窗口刷新等事件调度。

## 第七步：动手小实验

下面这些实验建议按顺序做，每次只改一个地方。

### 实验 1：确认 QML 正在读 C++ 属性

打开 `upper_monitor/qml/RobotScene.qml`，找到左上角状态面板，临时加一行：

```qml
Text {
    text: "Yaw: " + (telemetry ? telemetry.yaw.toFixed(1) : "--")
    color: "#d0d0d0"
    font.pixelSize: 14
}
```

运行后如果角度在变化，就说明：

```text
C++ TelemetryViewModel -> Q_PROPERTY -> QML Text
```

这条链路是通的。

### 实验 2：确认 `applyPacket()` 控制画面

打开 `upper_monitor/src/TelemetryViewModel.cpp`，临时把：

```cpp
yaw_ = packet.yaw;
```

改成：

```cpp
yaw_ = 0.0F;
```

重新运行后，如果机器人不再按遥测数据转向，就说明 `applyPacket()` 确实在决定界面状态。

实验结束后把它改回：

```cpp
yaw_ = packet.yaw;
```

### 实验 3：确认坐标映射

打开 `upper_monitor/src/TelemetryViewModel.cpp`，临时把：

```cpp
sceneZ_ = -packet.pos_y * kMetersToMillimeters;
```

改成：

```cpp
sceneZ_ = packet.pos_y * kMetersToMillimeters;
```

重新运行后，机器人轨迹的前后方向会反过来。这个实验能帮助你理解为什么要做坐标映射。

实验结束后改回原来的负号。

### 实验 4：确认 `QTimer` 消费频率

打开 `upper_monitor/src/TelemetryViewModel.cpp`，把：

```cpp
constexpr int kUiRefreshMs = 16;
```

临时改成：

```cpp
constexpr int kUiRefreshMs = 1000;
```

重新运行后，界面会变成每秒更新一次。你会直观看到：队列里的包仍然会积攒，但状态模型只有定时消费时才更新 QML。

实验结束后改回 16。

## 第八步：几个容易混淆的概念

`QML` 是 Qt 的界面描述语言，不是独立系统。它负责描述窗口、按钮、文字、3D 场景、模型、灯光和绑定关系。

`Q_PROPERTY` 是 C++ 对象暴露给 QML 的属性入口。QML 不是直接读 C++ 成员变量，而是通过 Qt 元对象系统读取属性。

`NOTIFY` 信号用于告诉 QML：属性可能变了，依赖这个属性的绑定表达式需要重新计算。

`applyPacket()` 不是解析网络包。解析已经在 `TcpReceiver` 完成了。`applyPacket()` 是把合法包转换成界面状态。

`yaw` 不是必须显示成文字，但对 3D 模型很重要。只有 `x/z` 没有 `yaw`，界面只能显示机器人移动，不能显示机器人朝向。

## 第九步：这个项目能做什么，不能做什么

当前能做：

- 远程接收机器人或模拟器的遥测数据。
- 展示机器人空间位置和移动状态。
- 展示电量、连接状态、包统计、CRC 错误、队列长度等运行状态。
- 用 3D 模型增强观察效果，辅助调试和演示。
- 作为机器人多模态系统的上位机监控子系统。

当前不能直接做：

- 不能向机器人下发运动控制命令。
- 不能调用舵机控制板里预存的动作组。
- 不能作为完整酒店送餐机器人系统。
- 不能同时独立展示多个机器人状态。

这些功能可以作为后续架构阶段扩展，但不能在当前版本里直接宣称已经实现。

## 第十步：多机器人应该怎么理解

多机器人不等于必须一个机器人一个线程。

真正需要的是：

- 协议里用 `device_id` 区分机器人。
- 状态模型从单个 `TelemetryViewModel` 扩展为 `device_id -> RobotState` 的集合。
- QML 用模型列表生成多个 3D 机器人节点。
- 网络层可以一个连接对应一个机器人，也可以一个连接里混合多个 `device_id`。

线程是否增加取决于数据量和阻塞风险，不取决于机器人数量本身。UI 更新仍然必须回到 Qt 主线程。

## 推荐学习顺序

1. 先跑通 `upper_monitor` + `mock_client`。
2. 在 QML 上显示 `telemetry.yaw`，确认 C++ 属性进入界面。
3. 临时修改 `applyPacket()`，观察 3D 模型变化。
4. 临时修改 `kUiRefreshMs`，观察消费频率和界面更新频率。
5. 再回头学 `Q_PROPERTY`、`setContextProperty`、QML 绑定。
6. 最后再看 Qt Quick 3D 的 `Node`、`Model`、`Camera`、`Light`。

这条路径掌握后，第四层和第五层就不再是背概念，而是可以在代码里指出“数据在哪一行变成状态，状态在哪一行变成画面”。
