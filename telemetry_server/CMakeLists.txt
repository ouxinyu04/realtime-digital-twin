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

if(BUILD_TESTING AND UNIX)
    find_package(GTest REQUIRED)

    add_executable(telemetry_server_integration_tests
        tests/TelemetryServerIntegrationTests.cpp
    )

    target_link_libraries(telemetry_server_integration_tests
        PRIVATE
            telemetry_core
            GTest::gtest_main
    )

    target_compile_definitions(telemetry_server_integration_tests
        PRIVATE
            TELEMETRY_SERVER_PATH="$<TARGET_FILE:telemetry_server>"
    )

    add_dependencies(telemetry_server_integration_tests telemetry_server)

    if(MSVC)
        target_compile_options(telemetry_server_integration_tests
            PRIVATE /W4 /utf-8)
    else()
        target_compile_options(telemetry_server_integration_tests
            PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    include(GoogleTest)
    gtest_discover_tests(telemetry_server_integration_tests)
endif()
