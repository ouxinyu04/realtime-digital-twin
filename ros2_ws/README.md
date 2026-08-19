# ROS 2 遥测网关

该工作区在保留机器人自定义 TCP 协议和 Linux epoll 服务的前提下，
将 viewer 协议转换为 ROS 2 Topic 和 Service。

## 边界

- `RobotTelemetry` 字段保留设备协议原始值，不推断坐标、轮速和
  `timestamp_ms` 的物理语义。
- 网关不提供导航、SLAM、控制、驱动或 RTOS 功能。
- Qt 继续使用原 TCP viewer；服务端支持 Qt 与网关同时连接。

## 构建

```bash
cd ~/projects/RoboticUserInterface/ros2_ws
source /opt/ros/jazzy/setup.bash
rosdep install --from-paths src --ignore-src -r -y
colcon build --symlink-install
source install/setup.bash
```

## 启动

先启动 `telemetry_server` 和机器人模拟器，再启动网关：

```bash
ros2 launch telemetry_ros2_gateway telemetry_gateway.launch.py \
  server_host:=127.0.0.1 server_port:=9200
```

查看遥测和在线状态：

```bash
ros2 topic echo /robot/telemetry
ros2 topic echo /robot/online_status
```

查询机器人状态：

```bash
ros2 service call /robot/get_state \
  robot_telemetry_interfaces/srv/GetRobotState "{robot_id: 1}"
```

## 录制和回放

```bash
ros2 bag record -o telemetry_bag \
  --topics /robot/telemetry /robot/online_status
ros2 bag info telemetry_bag
ros2 bag play telemetry_bag
```

回放只重新发布已录制的 Topic，不会恢复 TCP 连接，也不会调用状态查询
Service。订阅节点可以使用相同 Topic 验证实时数据与回放数据。

## 自动验证

先从仓库根目录生成脚本约定的原生构建目录：

```bash
cmake -S . -B build-ros2-preflight -G Ninja \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DBUILD_QT_CLIENT=OFF \
  -DBUILD_TESTING=ON
cmake --build build-ros2-preflight -j 4
ctest --test-dir build-ros2-preflight --output-on-failure
```

完成上述原生构建和 ROS 2 工作区构建后执行：

```bash
bash scripts/validate_gateway.sh
```

脚本会启动服务端、三台机器人模拟器和网关，验证 Topic、Service、机器人
离线与重新上线、rosbag2 两个 Topic 的录制与回放，结束时停止测试进程。验证日志写入
`validation/<时间>/`，该目录不提交到 Git。
