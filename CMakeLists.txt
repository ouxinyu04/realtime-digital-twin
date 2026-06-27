cmake_minimum_required(VERSION 3.16)

project(RoboticUserInterfaceProtocol LANGUAGES CXX)

include(CTest)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(agv_mock_client
    mock_client/main.cpp
)

target_include_directories(agv_mock_client
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if(MSVC)
    target_compile_options(agv_mock_client PRIVATE /utf-8)
endif()

if(WIN32)
    target_link_libraries(agv_mock_client PRIVATE ws2_32)
endif()

add_subdirectory(upper_monitor)
