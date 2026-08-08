cmake_minimum_required(VERSION 3.16)

project(RoboticUserInterfaceProtocol LANGUAGES CXX)

include(CTest)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_QT_CLIENT "Build the Qt digital twin client" ON)

add_subdirectory(telemetry_core)

add_executable(agv_mock_client
    mock_client/main.cpp
)

target_include_directories(agv_mock_client
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(agv_mock_client
    PRIVATE
        telemetry_core
)

if(MSVC)
    target_compile_options(agv_mock_client PRIVATE /utf-8)
endif()

if(WIN32)
    target_link_libraries(agv_mock_client PRIVATE ws2_32)
endif()

if(BUILD_QT_CLIENT)
    add_subdirectory(upper_monitor)
endif()
