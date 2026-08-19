cmake_minimum_required(VERSION 3.8)
project(robot_telemetry_interfaces)

find_package(ament_cmake REQUIRED)
find_package(rosidl_default_generators REQUIRED)

rosidl_generate_interfaces(${PROJECT_NAME}
  "msg/RobotOnlineStatus.msg"
  "msg/RobotTelemetry.msg"
  "srv/GetRobotState.srv"
)

ament_export_dependencies(rosidl_default_runtime)
ament_package()
