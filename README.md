# RoboticUserInterface

基于 C++17、Linux `epoll`、Qt 6 与 Qt Quick 3D 的三机器人遥测数字孪生 MVP。

## 最终数据流

```text
3 × robot_simulator
  → V2 / TCP 9100
  → Ubuntu telemetry_server（单线程非阻塞 epoll）
  → viewer V1 / TCP 9200
  ├→ Windows ViewerClient（QTcpSocket）
  │   → RobotListModel（按 robot_id）
  │   → Repeater3D / RobotEntity
  └→ ROS 2 telemetry_gateway_node
      → 遥测/在线状态 Topic、状态查询 Service、rosbag2
```

Linux 服务端支持多个机器人上行连接及最多 8 个 viewer，每个 viewer 使用独立发送缓冲；Qt 与 ROS 2 网关可同时连接。Qt 主链路运行在主线程事件循环中，不使用网络工作线程或 `SafeQueue`。

## 环境

- Ubuntu 24.04：CMake、Ninja、GCC、GoogleTest
- Windows 11：Visual Studio 2022、Qt 6.11.1 MSVC 2022 64-bit、CMake
- 示例 Qt 路径：`D:/dev/Qt/6.11.1/msvc2022_64`

## Ubuntu 构建与测试

```bash
cd ~/projects/RoboticUserInterface

cmake -S . -B build-linux -G Ninja \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DBUILD_QT_CLIENT=OFF \
  -DBUILD_TESTING=ON

cmake --build build-linux -j 4
ctest --test-dir build-linux --output-on-failure
```

Ubuntu 未安装 Qt 时必须设置 `-DBUILD_QT_CLIENT=OFF`。

## ASan

```bash
cmake -S . -B build-asan -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_QT_CLIENT=OFF \
  -DBUILD_TESTING=ON \
  -DCMAKE_CXX_FLAGS="-fsanitize=address -fno-omit-frame-pointer" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address"

cmake --build build-asan -j 4
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 \
  ctest --test-dir build-asan --output-on-failure
```

## Ubuntu 运行

先启动服务端：

```bash
./build-linux/telemetry_server/telemetry_server 9100 9200
```

再在三个终端启动模拟器：

```bash
./build-linux/robot_simulator 127.0.0.1 9100 1 normal
./build-linux/robot_simulator 127.0.0.1 9100 2 normal
./build-linux/robot_simulator 127.0.0.1 9100 3 normal
```

模拟器默认端口仍为旧值 `9000`，最终链路必须显式传入 `9100`。

## Windows 构建与测试

```powershell
cmake -S . -B build-windows `
  -G "Visual Studio 17 2022" `
  -A x64 `
  -DCMAKE_PREFIX_PATH="D:/dev/Qt/6.11.1/msvc2022_64" `
  -DBUILD_TESTING=ON

cmake --build build-windows --config Debug -j 4
ctest --test-dir build-windows -C Debug --output-on-failure
```

运行前设置 Qt DLL 路径，并从仓库根目录启动：

```powershell
$env:PATH = "D:\dev\Qt\6.11.1\msvc2022_64\bin;$env:PATH"
.\build-windows\upper_monitor\Debug\upper_monitor.exe
```

## Windows 与 Ubuntu 网络

Ubuntu 查询地址和监听端口：

```bash
hostname -I
ss -ltnp | grep -E ':(9100|9200)\b'
```

将 `config/upper_monitor.json` 中的 `viewerHost` 改为 Ubuntu 当前地址：

```json
{
  "viewerHost": "192.168.1.100",
  "viewerPort": 9200
}
```

Windows 连通性检查：

```powershell
Test-NetConnection 192.168.1.100 -Port 9200
```

`ViewerClient` 对局域网 Socket 显式使用 `NoProxy`，断开后每秒重连。TCP 连接状态与单台机器人在线状态是两个不同概念。

## 联调检查

1. 启动 Ubuntu 服务端。
2. 启动机器人 1、2、3 模拟器。
3. 启动 Windows Qt 客户端，确认三台机器人实时运动。
4. 退出机器人 2，确认仅机器人 2 隐藏，机器人 1、3 继续更新。
5. 退出服务端，确认 Qt 中全部机器人离线。
6. 立即重启服务端，确认 9100/9200 可重新绑定且 Qt 自动重连。

端口释放检查：

```bash
ss -ltnp | grep -E ':(9100|9200)\b'
```

服务端停止后该命令应无输出。

## 协议

- 机器人上行 V1/V2：[`docs/protocols.md`](docs/protocols.md)
- viewer V1 详细定义：[`docs/server_protocol.md`](docs/server_protocol.md)
- 最终架构：[`docs/architecture.md`](docs/architecture.md)

所有新协议编解码均使用显式小端序，不发送 C++ 结构体内存。校验为除末尾 checksum 外所有字节的 XOR。

## 目录

```text
telemetry_core/      纯 C++ 协议、校验与流解析
telemetry_server/    Linux 单线程 epoll 服务端
mock_client/         V2 机器人模拟器
upper_monitor/       Windows Qt/QML/Quick 3D 客户端
ros2_ws/             ROS 2 消息、网关、launch 与自动验证脚本
config/              Qt 运行配置
docs/                架构、协议、目录与简历材料
```

完整说明见 [`docs/file_overview.md`](docs/file_overview.md)。

## 常见错误

- Linux 找不到 Qt6：增加 `-DBUILD_QT_CLIENT=OFF`。
- 模拟器连接失败：确认命令显式使用 `9100`，而不是默认 `9000`。
- Qt 一直重连：核对 Ubuntu IP、`viewerHost` 和 `9200` 监听状态。
- Qt 能启动但没有机器人：确认模拟器连接 `9100`，Qt 连接 `9200`。
- 新 viewer 无法连接：服务端最多支持 8 个 viewer，检查现有连接数量和服务端日志。
- Windows 缺少 Qt DLL：把 Qt `bin` 加入 `PATH`，或使用 `windeployqt`。
- Ubuntu 重启后无法连接：重新执行 `hostname -I` 并更新 `viewerHost`。
- 修改配置未生效：从仓库根目录启动，确认使用根目录 `config/upper_monitor.json`。

## 简历描述

真实项目描述与面试要点见 [`docs/resume_project.md`](docs/resume_project.md)。
ROS 2 网关的构建、运行与验证见 [`ros2_ws/README.md`](ros2_ws/README.md)。
