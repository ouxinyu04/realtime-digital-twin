cmake_minimum_required(VERSION 3.8)
project(telemetry_ros2_gateway)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(robot_telemetry_interfaces REQUIRED)

set(TELEMETRY_GATEWAY_BUILD_TESTING ${BUILD_TESTING})
set(BUILD_TESTING OFF)
add_subdirectory(
  ${CMAKE_CURRENT_SOURCE_DIR}/../../../telemetry_core
  ${CMAKE_CURRENT_BINARY_DIR}/telemetry_core
  EXCLUDE_FROM_ALL
)
set(BUILD_TESTING ${TELEMETRY_GATEWAY_BUILD_TESTING})

add_executable(telemetry_gateway_node
  src/main.cpp
  src/telemetry_gateway_node.cpp
)
target_include_directories(telemetry_gateway_node PRIVATE include)
target_link_libraries(telemetry_gateway_node telemetry_core)
ament_target_dependencies(telemetry_gateway_node
  rclcpp
  robot_telemetry_interfaces
)
target_compile_options(telemetry_gateway_node PRIVATE -Wall -Wextra -Wpedantic)

install(TARGETS telemetry_gateway_node
  DESTINATION lib/${PROJECT_NAME}
)
install(DIRECTORY launch
  DESTINATION share/${PROJECT_NAME}
  PATTERN "__pycache__" EXCLUDE
  PATTERN "*.pyc" EXCLUDE
)

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(telemetry_mapper_tests test/telemetry_mapper_tests.cpp)
  if(TARGET telemetry_mapper_tests)
    target_include_directories(telemetry_mapper_tests PRIVATE include)
    target_link_libraries(telemetry_mapper_tests telemetry_core)
    ament_target_dependencies(telemetry_mapper_tests robot_telemetry_interfaces)
  endif()
endif()

ament_package()
