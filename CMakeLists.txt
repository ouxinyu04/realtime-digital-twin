cmake_minimum_required(VERSION 3.16)

project(RoboticUserInterfaceProtocol LANGUAGES CXX)

include(CTest)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_QT_CLIENT "Build the Qt digital twin client" ON)

add_subdirectory(telemetry_core)

if(UNIX AND NOT APPLE)
    add_subdirectory(telemetry_server)
endif()

add_executable(robot_simulator
    mock_client/main.cpp
)

target_include_directories(robot_simulator
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(robot_simulator
    PRIVATE
        telemetry_core
)

if(MSVC)
    target_compile_options(robot_simulator PRIVATE /utf-8)
endif()

if(WIN32)
    target_link_libraries(robot_simulator PRIVATE ws2_32)
endif()

if(BUILD_QT_CLIENT)
    add_subdirectory(upper_monitor)
endif()
