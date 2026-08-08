add_executable(telemetry_server
    src/main.cpp
    src/telemetry_server.cpp
)

target_include_directories(telemetry_server
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(telemetry_server
    PRIVATE
        telemetry_core
)